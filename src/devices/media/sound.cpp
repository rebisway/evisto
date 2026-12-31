// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/soundfont.h"
#include "devices/media/sound.h"
#include "common/portable.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#else
#include "devices/media/gst_media.h"
#include <gst/app/gstappsink.h>
#endif
#include "miniaudio.h"
#include <filesystem>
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

#ifdef _WIN32
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#endif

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
		float volume = 1.0f, pan = 0.0f, pitch = 1.0f;
		PcmPtr pcm;									// read by the voice while it plays
		std::shared_future<PcmPtr> decoding;		// not started while valid
		std::unique_ptr<ma_audio_buffer> buffer;
		std::unique_ptr<ma_sound> voice;
		double next = 0.0;							// out of real time: frame to mix
	};

	static ma_engine g_engine{};
	static bool g_engine_open = false;
	static std::vector<Voice> g_voices;
	static std::map<std::string, std::shared_future<PcmPtr>> g_files;
	static std::map<uintptr_t, std::pair<std::string, std::shared_future<media::soundfont::Font>>> g_fonts;
	static std::map<const void*, Clock::time_point> g_kept;

	static bool g_offline = false;
	static Clock::time_point g_offline_now;

	static Clock::time_point now()
	{
		return g_offline ? g_offline_now : Clock::now();
	}

	// Without an audio device the sounds are dropped; asked again at each sound, in case one is plugged
	static bool start()
	{
		if (g_engine_open || g_offline) return true;
		if (std::getenv("EVISTO_NO_AUDIO")) return false;
		auto config = ma_engine_config_init();
		config.sampleRate = rate;
		config.channels = channels;
		if (ma_engine_init(&config, &g_engine) == MA_SUCCESS)
		{
			g_engine_open = true;
			return true;
		}
		static bool reported = false;
		if (!reported)
			Logger::warning("Sound: no audio device");
		reported = true;
		return false;
	}

#ifdef _WIN32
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

#else
	// GStreamer supplies codecs which miniaudio does not decode (AAC, M4A, WMA).
	static void read_samples(const std::string& path, std::vector<int16_t>& out)
	{
		if (!gst::available()) return;
		GstElement* pipe = gst_element_factory_make("playbin", nullptr);
		GstElement* sink = gst_element_factory_make("appsink", nullptr);
		if (pipe) gst_object_ref_sink(pipe);
		if (sink) gst_object_ref_sink(sink);
		gchar* uri = gst_filename_to_uri(path.c_str(), nullptr);
		if (pipe && sink && uri)
		{
			GstCaps* caps = gst_caps_new_simple("audio/x-raw", "format", G_TYPE_STRING, "S16LE", "layout", G_TYPE_STRING, "interleaved",
				"rate", G_TYPE_INT, rate, "channels", G_TYPE_INT, channels, nullptr);
			g_object_set(sink, "caps", caps, "sync", FALSE, "max-buffers", 4u, "wait-on-eos", FALSE, nullptr);
			gst_caps_unref(caps);
			g_object_set(pipe, "uri", uri, "audio-sink", sink, "flags", 2u, nullptr);
			g_signal_connect(pipe, "source-setup", G_CALLBACK(gst::local_source), nullptr);
			if (gst_element_set_state(pipe, GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE)
				while (out.size() < max_samples)
				{
					GstSample* sample = gst_app_sink_try_pull_sample(GST_APP_SINK(sink), 3 * GST_SECOND);
					if (!sample) break;
					GstBuffer* buffer = gst_sample_get_buffer(sample);
					GstMapInfo map{};
					if (gst_buffer_map(buffer, &map, GST_MAP_READ))
					{
						const auto* data = reinterpret_cast<const int16_t*>(map.data);
						const size_t count = std::min(max_samples - out.size(), map.size / sizeof(int16_t));
						out.insert(out.end(), data, data + count);
						gst_buffer_unmap(buffer, &map);
					}
					gst_sample_unref(sample);
				}
		}
		if (uri) g_free(uri);
		if (pipe) gst_element_set_state(pipe, GST_STATE_NULL), gst_object_unref(pipe);
		if (sink) gst_object_unref(sink);
	}
#endif

	// Samples of a sound file; empty, with a line in the log, when it cannot be read
	static PcmPtr decode(const std::string& path)
	{
		auto pcm = std::make_shared<Pcm>();
		ma_decoder decoder{};
		const auto config = ma_decoder_config_init(ma_format_s16, channels, rate);
#ifdef _WIN32
		const auto filename = portable::utf8_path(path).wstring();
		const ma_result result = ma_decoder_init_file_w(filename.c_str(), &config, &decoder);
#else
		const ma_result result = ma_decoder_init_file(path.c_str(), &config, &decoder);
#endif
		if (result == MA_SUCCESS)
		{
			std::array<int16_t, 4096 * channels> samples;
			while (pcm->samples.size() < max_samples)
			{
				ma_uint64 frames = 0;
				const auto read = ma_decoder_read_pcm_frames(&decoder, samples.data(), 4096, &frames);
				pcm->samples.insert(pcm->samples.end(), samples.begin(), samples.begin() + frames * channels);
				if (read != MA_SUCCESS || !frames) break;
			}
			ma_decoder_uninit(&decoder);
		}
#ifdef _WIN32
		if (pcm->samples.empty())
		{
			const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			HRESULT hr = MFStartup(MF_VERSION);
			if (SUCCEEDED(hr))
			{
				read_samples(path, pcm->samples, hr);
				MFShutdown();
			}
			if (com) CoUninitialize();
		}
#else
		if (pcm->samples.empty()) read_samples(path, pcm->samples);
#endif
		if (pcm->samples.empty()) pcm->error = "cannot be decoded";
		return pcm;
	}

	// Creates the voice and starts it from its first sample
	static bool begin(Voice& v)
	{
		if (g_offline)
			return v.next = 0.0, !v.pcm->samples.empty();
		if (v.pcm->samples.empty()) return false;
		auto buffer = std::make_unique<ma_audio_buffer>();
		auto config = ma_audio_buffer_config_init(ma_format_s16, channels, v.pcm->samples.size() / channels, v.pcm->samples.data(), nullptr);
		config.sampleRate = rate;
		if (ma_audio_buffer_init(&config, buffer.get()) != MA_SUCCESS) return false;
		auto voice = std::make_unique<ma_sound>();
		if (ma_sound_init_from_data_source(&g_engine, buffer.get(), MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, voice.get()) != MA_SUCCESS)
		{
			ma_audio_buffer_uninit(buffer.get());
			return false;
		}
		ma_sound_set_looping(voice.get(), v.loop);
		ma_sound_set_volume(voice.get(), v.volume);
		ma_sound_set_pan(voice.get(), v.pan);
		ma_sound_set_pitch(voice.get(), v.pitch);
		if (ma_sound_start(voice.get()) != MA_SUCCESS)
		{
			ma_sound_uninit(voice.get());
			ma_audio_buffer_uninit(buffer.get());
			return false;
		}
		v.buffer = std::move(buffer); v.voice = std::move(voice);
		return true;
	}

	// Stops and removes the voices for which `gone` is true
	template <typename F> static void drop(F&& gone)
	{
		for (size_t i = g_voices.size(); i-- > 0;)
			if (gone(g_voices[i]))
			{
				if (g_voices[i].voice)
					ma_sound_uninit(g_voices[i].voice.get());
				if (g_voices[i].buffer) ma_audio_buffer_uninit(g_voices[i].buffer.get());
				g_voices.erase(g_voices.begin() + i);
			}
	}

	// True when the sound is to be added
	static bool wanted(const void* owner, const std::string& key, float volume, bool loop, float pan = 0.0f, float pitch = 1.0f)
	{
		if (loop)
		{
			g_kept[owner] = now();
			for (Voice& v : g_voices)
				if (v.loop && v.owner == owner && v.key == key)
				{
					v.volume = volume, v.pan = pan, v.pitch = pitch;
					if (v.voice)
					{
						ma_sound_set_volume(v.voice.get(), volume);
						ma_sound_set_pan(v.voice.get(), pan);
						ma_sound_set_pitch(v.voice.get(), pitch);
					}
					return false;
				}
		}
		return g_voices.size() < max_voices && start();
	}

	void play_file(const void* owner, const std::string& path, float volume, bool loop, float pan, float pitch)
	{
		if (!wanted(owner, path, volume, loop, pan, pitch))
			return;
		auto it = g_files.find(path);
		if (it == g_files.end())
			it = g_files.emplace(path, std::async(std::launch::async, decode, path).share()).first;
		Voice v;
		v.owner = owner, v.key = path, v.loop = loop, v.volume = volume, v.pan = pan, v.pitch = pitch, v.decoding = it->second;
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
				if (v.voice) ma_sound_set_volume(v.voice.get(), volume);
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

	void stop_file(const void* owner, const std::string& path)
	{
		drop([&](const Voice& v) { return v.owner == owner && v.key == path; });
	}

	void route(std::vector<audio::Node> nodes, std::vector<audio::MidiEvent> events)
	{
		const bool sink = std::any_of(nodes.begin(), nodes.end(), [](const audio::Node& n) {
			return n.kind == audio::Kind::Recorder || n.is_speaker()
				|| (n.kind == audio::Kind::AudioInput && n.gate && !n.output.empty());
		});
		if (sink) for (auto& n : nodes)
			if ((n.kind == audio::Kind::Player || n.kind == audio::Kind::Convolution || n.kind == audio::Kind::Sampler) && !n.file.empty())
			{
				auto it = g_files.find(n.file);
				if (it == g_files.end()) it = g_files.emplace(n.file, std::async(std::launch::async, decode, n.file).share()).first;
				if (g_offline || it->second.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
				{
					auto pcm = it->second.get();
					n.pcm = std::shared_ptr<const std::vector<int16_t>>(pcm, &pcm->samples);
				}
			}
		// a bank is large: read aside, one for each widget
		if (sink) for (auto& n : nodes)
			if (n.kind == audio::Kind::SoundFont && !n.file.empty())
			{
				auto& [path, loading] = g_fonts[n.id];
				if (path != n.file)
					path = n.file, loading = std::async(std::launch::async, media::soundfont::load, n.file, audio::rate).share();
				if (g_offline || loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
					n.font = loading.get();
			}
		audio_io::route(std::move(nodes), std::move(events));
	}

	void stop_all()
	{
		audio_io::reset();
		drop([](const Voice&) { return true; });
		g_files.clear();
		g_fonts.clear();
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
				return !v.loop && v.next >= (double)(v.pcm->samples.size() / channels);
			return !v.voice || ma_sound_at_end(v.voice.get());
		});
	}

	void set_offline(bool offline)
	{
		stop_all();
		g_offline = offline;
		audio_io::offline(offline);
		g_offline_now = Clock::now();
	}

	void mix(float* out, int frames)
	{
		audio_io::mix(out, frames);
		if (!g_offline) return;
		for (Voice& v : g_voices)
		{
			if (!v.pcm || v.pcm->samples.empty())
				continue;
			const std::vector<int16_t>& s = v.pcm->samples;
			const size_t count = s.size() / channels;
			// the same balance as miniaudio: the side away from the sound goes down, the other one stays
			const float sides[channels] = { v.volume * std::min(1.0f, 1.0f - v.pan), v.volume * std::min(1.0f, 1.0f + v.pan) };
			for (int i = 0; i < frames; i++, v.next += v.pitch)
			{
				if (v.next >= (double)count)
				{
					if (!v.loop)
						break;
					v.next = std::fmod(v.next, (double)count);
				}
				const size_t at = (size_t)v.next, after = at + 1 < count ? at + 1 : v.loop ? 0 : at;
				const float part = (float)(v.next - (double)at);
				for (int c = 0; c < channels; c++)
					out[i * channels + c] += (s[at * channels + c] * (1.0f - part) + s[after * channels + c] * part) / 32768.0f * sides[c];
			}
		}
		g_offline_now += std::chrono::microseconds((int64_t)frames * 1000000 / rate);
	}

	void close()
	{
		stop_all();
		if (g_engine_open) ma_engine_uninit(&g_engine), g_engine_open = false;
	}
}

namespace media::sound
{
	float audio_level(const std::string& bus) { return audio_io::level(bus); }
	float speaker_level(const void* owner) { return audio_io::speaker_level(owner); }
	std::vector<std::string> output_devices() { return audio_io::output_devices(); }
	bool output_error(const std::string& device) { return audio_io::output_error(device); }
	audio::RecordingInfo recording(const void* owner) { return audio_io::recording(owner); }
	bool waveform(const void* owner, std::vector<float>& peaks, float& position)
	{
		std::shared_ptr<const std::vector<int16_t>> pcm;
		if (!audio_io::player(owner, pcm, position))
			return false;
		// computed once per file
		static std::map<const void*, std::pair<std::weak_ptr<const std::vector<int16_t>>, std::vector<float>>> cache;
		auto& [kept, values] = cache[pcm->data()];
		if (kept.expired() || values.empty())
		{
			kept = pcm;
			values.assign(96, 0.0f);
			for (size_t i = 0; i < pcm->size(); i++)
			{
				float& peak = values[i * values.size() / pcm->size()];
				peak = std::max(peak, std::fabs((*pcm)[i] / 32768.0f));
			}
		}
		peaks = values;
		return true;
	}
	bool select_wav(const void* owner, const std::string& path) { return audio_io::select_wav(owner, path); }
	std::vector<std::string> input_devices() { return audio_io::input_devices(); }
	InputInfo input_info(const void* owner) { return audio_io::input_info(owner); }
	void allow_input(const void* owner, bool allow) { audio_io::allow_input(owner, allow); }
}
