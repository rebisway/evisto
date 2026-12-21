// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "media/sound.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <xaudio2.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <atomic>
#include <thread>
#include <cstdlib>
#include "common/logger.h"

#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace media::sound
{
	using Clock = std::chrono::steady_clock;
	static constexpr int rate = 44100, channels = 2;
	static constexpr size_t max_voices = 32;
	static constexpr size_t max_samples = (size_t)rate * channels * 60 * 15;	// of one file: a quarter of an hour
	static constexpr std::chrono::milliseconds loop_grace(300);

	struct Pcm
	{
		std::vector<int16_t> samples;				// interleaved stereo
		std::string error;
	};
	using PcmPtr = std::shared_ptr<const Pcm>;

	struct Voice
	{
		const void* owner = nullptr;
		std::string key;							// of a loop
		bool loop = false;
		float volume = 1.0f;
		PcmPtr pcm;									// read by the voice while it plays
		std::shared_future<PcmPtr> decoding;		// not started while valid
		IXAudio2SourceVoice* voice = nullptr;
		size_t next = 0;							// out of real time: sample to mix
	};

	static IXAudio2* g_engine = nullptr;
	static IXAudio2MasteringVoice* g_master = nullptr;
	static std::vector<Voice> g_voices;
	static std::map<std::string, std::shared_future<PcmPtr>> g_files;
	static std::map<const void*, Clock::time_point> g_kept;

	static audio::Graph g_graph;
	static std::thread g_stream_thread;
	static std::atomic<bool> g_stream_stop = false;
	static IXAudio2SourceVoice* g_stream = nullptr;
	static std::array<std::array<float, audio::block_size * 2>, 5> g_stream_buffers{};
	static bool g_offline = false;
	static Clock::time_point g_offline_now;

	static Clock::time_point now()
	{
		return g_offline ? g_offline_now : Clock::now();
	}

	// Without an audio device the sounds are dropped; asked again at each sound, in case one is plugged
	static bool start()
	{
		if (g_master || g_offline)
			return true;
		CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		if (!g_engine && FAILED(XAudio2Create(&g_engine)))
			g_engine = nullptr;
		if (g_engine && SUCCEEDED(g_engine->CreateMasteringVoice(&g_master)))
			return true;
		g_master = nullptr;
		static bool reported = false;
		if (!reported)
			Logger::warning("Sound: no audio device");
		reported = true;
		return false;
	}

	template <typename T> struct Com
	{
		T* p = nullptr;
		~Com() { if (p) p->Release(); }
		T* operator->() const { return p; }
	};

	// Decodes a sound file with Media Foundation into 16-bit samples at the rate of the engine
	static void read_samples(const std::string& path, std::vector<int16_t>& out, HRESULT& hr)
	{
		std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), (int)wide.size());
		Com<IMFSourceReader> reader;
		Com<IMFMediaType> type;
		const DWORD stream = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
		if (FAILED(hr = MFCreateSourceReaderFromURL(wide.c_str(), nullptr, &reader.p)) || FAILED(hr = MFCreateMediaType(&type.p)))
			return;
		type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
		type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
		type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
		type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
		type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
		if (FAILED(hr = reader->SetCurrentMediaType(stream, nullptr, type.p)))
			return;
		while (out.size() < max_samples)
		{
			DWORD flags = 0;
			Com<IMFSample> sample;
			if (FAILED(hr = reader->ReadSample(stream, 0, nullptr, &flags, nullptr, &sample.p)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM))
				return;
			Com<IMFMediaBuffer> buffer;
			BYTE* data = nullptr;
			DWORD size = 0;
			if (!sample.p || FAILED(sample->ConvertToContiguousBuffer(&buffer.p)) || FAILED(buffer->Lock(&data, nullptr, &size)))
				continue;
			const int16_t* s = (const int16_t*)data;
			out.insert(out.end(), s, s + size / sizeof(int16_t));
			buffer->Unlock();
		}
	}

	// Samples of a sound file; empty, with a line in the log, when it cannot be read
	static PcmPtr decode(const std::string& path)
	{
		auto pcm = std::make_shared<Pcm>();
		const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
		HRESULT hr = MFStartup(MF_VERSION);
		if (SUCCEEDED(hr))
		{
			read_samples(path, pcm->samples, hr);
			MFShutdown();
		}
		if (com)
			CoUninitialize();
		if (pcm->samples.empty())
		{
			char code[16];
			std::snprintf(code, sizeof(code), "%08lX", (unsigned long)hr);
			pcm->error = std::string("cannot be decoded (") + code + ")";
		}
		return pcm;
	}

	// Creates the voice and starts it from its first sample
	static bool begin(Voice& v)
	{
		if (g_offline)
			return v.next = 0, !v.pcm->samples.empty();
		WAVEFORMATEX f{};
		f.wFormatTag = WAVE_FORMAT_PCM;
		f.nChannels = channels;
		f.nSamplesPerSec = rate;
		f.wBitsPerSample = 16;
		f.nBlockAlign = channels * 2;
		f.nAvgBytesPerSec = rate * f.nBlockAlign;
		if (v.pcm->samples.empty() || FAILED(g_engine->CreateSourceVoice(&v.voice, &f)))
			return v.voice = nullptr, false;
		XAUDIO2_BUFFER b{};
		b.Flags = XAUDIO2_END_OF_STREAM;
		b.AudioBytes = (UINT32)(v.pcm->samples.size() * sizeof(int16_t));
		b.pAudioData = (const BYTE*)v.pcm->samples.data();
		b.LoopCount = v.loop ? XAUDIO2_LOOP_INFINITE : 0;
		v.voice->SetVolume(v.volume);
		if (SUCCEEDED(v.voice->SubmitSourceBuffer(&b)) && SUCCEEDED(v.voice->Start()))
			return true;
		v.voice->DestroyVoice();
		return v.voice = nullptr, false;
	}

	// Stops and removes the voices for which `gone` is true
	template <typename F> static void drop(F&& gone)
	{
		for (size_t i = g_voices.size(); i-- > 0;)
			if (gone(g_voices[i]))
			{
				if (g_voices[i].voice)
					g_voices[i].voice->DestroyVoice();	// waits for the voice to leave its samples
				g_voices.erase(g_voices.begin() + i);
			}
	}

	// True when the sound is to be added
	static bool wanted(const void* owner, const std::string& key, float volume, bool loop)
	{
		if (loop)
		{
			g_kept[owner] = now();
			for (Voice& v : g_voices)
				if (v.loop && v.owner == owner && v.key == key)
				{
					v.volume = volume;
					if (v.voice)
						v.voice->SetVolume(volume);
					return false;
				}
		}
		return g_voices.size() < max_voices && start();
	}

	void play_file(const void* owner, const std::string& path, float volume, bool loop)
	{
		if (!wanted(owner, path, volume, loop))
			return;
		auto it = g_files.find(path);
		if (it == g_files.end())
			it = g_files.emplace(path, std::async(std::launch::async, decode, path).share()).first;
		Voice v;
		v.owner = owner, v.key = path, v.loop = loop, v.volume = volume, v.decoding = it->second;
		g_voices.push_back(std::move(v));
	}

	// Synthesizes the notes into samples, then plays them. A looping tune called at every frame is only started once
	void play_notes(const void* owner, const std::vector<Note>& notes, Wave wave, float volume, bool loop)
	{
		std::string key = "notes " + std::to_string((int)wave);
		if (loop)
			for (const Note& n : notes)
				key += " " + std::to_string(n.frequency) + ":" + std::to_string(n.duration);
		if (!wanted(owner, key, volume, loop))
			return;
		auto pcm = std::make_shared<Pcm>();
		uint32_t noise = 0x12345678;
		for (const Note& n : notes)
		{
			const size_t count = (size_t)(n.duration * rate);
			if (pcm->samples.size() + count * channels > max_samples)
				break;
			const double edge = std::min(0.005 * rate, count * 0.25);	// soft ends: no click
			for (size_t i = 0; i < count; i++)
			{
				double s = 0.0;
				const double phase = std::fmod(n.frequency * (double)i / rate, 1.0);
				if (n.frequency > 0.0)
					switch (wave)
					{
					case Wave::Sine: s = std::sin(phase * 6.283185307179586); break;
					case Wave::Square: s = phase < 0.5 ? 0.6 : -0.6; break;
					case Wave::Triangle: s = 1.0 - 4.0 * std::fabs(phase - 0.5); break;
					case Wave::Noise:
						noise ^= noise << 13, noise ^= noise >> 17, noise ^= noise << 5;
						s = noise / 2147483648.0 - 1.0;
						break;
					}
				const double fade = 1.0 - 0.6 * (double)i / (double)count;
				const double soft = std::min(1.0, std::min((double)i, (double)(count - i)) / std::max(edge, 1.0));
				const int16_t q = (int16_t)(s * fade * soft * 30000.0);
				for (int c = 0; c < channels; c++)
					pcm->samples.push_back(q);
			}
		}
		Voice v;
		v.owner = owner, v.key = key, v.loop = loop, v.volume = volume, v.pcm = pcm;
		if (begin(v))
			g_voices.push_back(std::move(v));
	}

	// A sustained oscillator uses an integral number of periods, without the envelope of a short note.
	void play_tone(const void* owner, double frequency, Wave wave, float volume)
	{
		if (!std::isfinite(frequency) || frequency <= 0.0) return;
		frequency = std::clamp(frequency, 8.0, 20000.0);
		const std::string key = "tone " + std::to_string(frequency) + ":" + std::to_string((int)wave);
		if (!wanted(owner, key, volume, true)) return;
		auto pcm = std::make_shared<Pcm>();
		const int periods = std::max(1, (int)std::round(frequency * 0.1));
		const int count = std::max(2, (int)std::round(periods * rate / frequency));
		uint32_t noise = 0x12345678;
		for (int i = 0; i < count; i++)
		{
			const double phase = std::fmod((double)i * periods / count, 1.0);
			double sample = 0.0;
			switch (wave)
			{
			case Wave::Sine: sample = std::sin(phase * 6.283185307179586); break;
			case Wave::Square: sample = phase < 0.5 ? 0.6 : -0.6; break;
			case Wave::Triangle: sample = 1.0 - 4.0 * std::fabs(phase - 0.5); break;
			case Wave::Noise:
				noise ^= noise << 13, noise ^= noise >> 17, noise ^= noise << 5;
				sample = noise / 2147483648.0 - 1.0;
				break;
			}
			const int16_t q = (int16_t)(sample * 30000.0);
			for (int c = 0; c < channels; c++) pcm->samples.push_back(q);
		}
		Voice v;
		v.owner = owner, v.key = key, v.loop = true, v.volume = volume, v.pcm = pcm;
		if (begin(v)) g_voices.push_back(std::move(v));
	}

	void set_volume(const void* owner, float volume)
	{
		for (auto& v : g_voices)
			if (v.owner == owner)
			{
				v.volume = volume;
				if (v.voice) v.voice->SetVolume(volume);
			}
	}

	bool playing(const void* owner)
	{
		return std::any_of(g_voices.begin(), g_voices.end(), [&](const Voice& v) { return v.owner == owner; });
	}

	void stop(const void* owner)
	{
		drop([&](const Voice& v) { return v.owner == owner; });
	}

	static void stop_stream()
	{
		g_stream_stop = true;
		if (g_stream_thread.joinable()) g_stream_thread.join();
		if (g_stream) g_stream->DestroyVoice(), g_stream = nullptr;
	}

	static void start_stream()
	{
		if (g_stream || g_offline || std::getenv("EVISTO_NO_AUDIO") || !start()) return;
		WAVEFORMATEX f{};
		f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
		f.nChannels = channels;
		f.nSamplesPerSec = rate;
		f.wBitsPerSample = 32;
		f.nBlockAlign = channels * 4;
		f.nAvgBytesPerSec = rate * f.nBlockAlign;
		if (FAILED(g_engine->CreateSourceVoice(&g_stream, &f))) { g_stream = nullptr; return; }
		if (FAILED(g_stream->Start())) { stop_stream(); return; }
		g_stream_stop = false;
		g_stream_thread = std::thread([] {
			auto& buffers = g_stream_buffers;
			int next = 0;
			while (!g_stream_stop)
			{
				XAUDIO2_VOICE_STATE state{};
				g_stream->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
				if (state.BuffersQueued < 4)
				{
					auto& buffer = buffers[next]; buffer.fill(0);
					g_graph.mix(buffer.data(), audio::block_size);
					for (float& sample : buffer) sample = std::clamp(sample, -1.0f, 1.0f);
					XAUDIO2_BUFFER b{}; b.AudioBytes = sizeof(buffer); b.pAudioData = reinterpret_cast<const BYTE*>(buffer.data());
					if (FAILED(g_stream->SubmitSourceBuffer(&b))) break;
					next = (next + 1) % (int)buffers.size();
				}
				else std::this_thread::sleep_for(std::chrono::milliseconds(2));
			}
			// The consumer owns these buffers until XAudio2 has stopped using them.
			g_stream->Stop(); g_stream->FlushSourceBuffers();
		});
	}

	void route(std::vector<audio::Node> nodes, std::vector<audio::MidiEvent> events)
	{
		const bool sink = std::any_of(nodes.begin(), nodes.end(), [](const audio::Node& n) { return n.kind == audio::Kind::Recorder || (n.kind == audio::Kind::Speaker && !n.inputs.empty() && !n.inputs[0].bus.empty()); });
		if (!sink)
		{
			stop_stream();
			g_graph.reset();
			return;
		}
		for (auto& n : nodes)
			if (n.kind == audio::Kind::Player && !n.file.empty())
			{
				auto it = g_files.find(n.file);
				if (it == g_files.end()) it = g_files.emplace(n.file, std::async(std::launch::async, decode, n.file).share()).first;
				if (g_offline || it->second.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
				{
					auto pcm = it->second.get();
					n.pcm = std::shared_ptr<const std::vector<int16_t>>(pcm, &pcm->samples);
				}
			}
		g_graph.submit(std::move(nodes), std::move(events));
		start_stream();
	}

	float audio_level(const std::string& bus) { return g_graph.level(bus); }
	audio::RecordingInfo recording(const void* owner) { return g_graph.recording(reinterpret_cast<uintptr_t>(owner)); }
	bool select_wav(const void* owner, const std::string& path) { return g_graph.select_wav(reinterpret_cast<uintptr_t>(owner), path); }

	void stop_all()
	{
		stop_stream(); g_graph.reset();
		drop([](const Voice&) { return true; });
		g_files.clear();
		g_kept.clear();
	}

	void keep(const void* owner)
	{
		const auto it = g_kept.find(owner);
		if (it != g_kept.end())
			it->second = now();
	}

	void update()
	{
		if (g_voices.empty())
			return;
		const auto time = now();
		drop([&](Voice& v) {
			if (v.loop && time - g_kept[v.owner] > loop_grace)
				return true;
			if (v.decoding.valid())
			{
				if (!g_offline && v.decoding.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
					return false;
				v.pcm = v.decoding.get();
				v.decoding = {};
				if (!v.pcm->error.empty())
					Logger::error("Sound " + v.key + ": " + v.pcm->error);
				return !begin(v);
			}
			if (g_offline)
				return !v.loop && v.next >= v.pcm->samples.size();
			XAUDIO2_VOICE_STATE state;
			v.voice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
			return state.BuffersQueued == 0;
		});
	}

	void set_offline(bool offline)
	{
		stop_all();
		g_offline = offline;
		g_offline_now = Clock::now();
	}

	void mix(float* out, int frames)
	{
		if (g_offline) g_graph.mix(out, frames);
		for (Voice& v : g_voices)
		{
			if (!v.pcm || v.pcm->samples.empty())
				continue;
			const std::vector<int16_t>& s = v.pcm->samples;
			for (int i = 0; i < frames * channels; i++, v.next++)
			{
				if (v.next >= s.size())
				{
					if (!v.loop)
						break;
					v.next = 0;
				}
				out[i] += s[v.next] / 32768.0f * v.volume;
			}
		}
		g_offline_now += std::chrono::microseconds((int64_t)frames * 1000000 / rate);
	}

	void close()
	{
		stop_all();
		if (g_master)
			g_master->DestroyVoice();
		if (g_engine)
			g_engine->Release();
		g_master = nullptr;
		g_engine = nullptr;
	}
}
#else
namespace media::sound
{
	void play_file(const void*, const std::string&, float, bool) {}
	void play_notes(const void*, const std::vector<Note>&, Wave, float, bool) {}
	void play_tone(const void*, double, Wave, float) {}
	void set_volume(const void*, float) {}
	bool playing(const void*) { return false; }
	void stop(const void*) {}
	void stop_all() {}
	void keep(const void*) {}
	void update() {}
	void set_offline(bool) {}
	void mix(float*, int) {}
	void route(std::vector<audio::Node>, std::vector<audio::MidiEvent>) {}
	float audio_level(const std::string&) { return 0.0f; }
	audio::RecordingInfo recording(const void*) { return {}; }
	bool select_wav(const void*, const std::string&) { return false; }
	void close() {}
}
#endif
