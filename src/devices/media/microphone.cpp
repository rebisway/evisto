// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/microphone.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <initguid.h>
#include <audioclient.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmdeviceapi.h>
// after the declaration of the property keys
#include <functiondiscoverykeys_devpkey.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include "common/logger.h"

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace media
{
	using Clock = std::chrono::steady_clock;
	static constexpr int rate = 44100;
	static constexpr int bytes_per_second = 12000;			// of the AAC stream: 96 kbit/s, mono
	static constexpr int64_t late = rate / 5;				// samples missing before silence replaces them
	static std::atomic<bool> g_test{ false };

	namespace
	{
		template <typename T> struct Com
		{
			T* p = nullptr;
			Com() = default;
			Com(const Com&) = delete;
			Com& operator=(const Com&) = delete;
			~Com() { if (p) p->Release(); }
			T* operator->() const { return p; }
		};

		std::wstring wide(const std::string& utf8)
		{
			std::wstring w(MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), w.data(), (int)w.size());
			return w;
		}

		std::string narrow(const wchar_t* w)
		{
			std::string s(WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr), '\0');
			WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), (int)s.size(), nullptr, nullptr);
			s.resize(s.empty() ? 0 : s.size() - 1);
			return s;
		}

		HRESULT audio_type(const GUID& subtype, IMFMediaType** type)
		{
			HRESULT hr = MFCreateMediaType(type);
			if (FAILED(hr))
				return hr;
			(*type)->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
			(*type)->SetGUID(MF_MT_SUBTYPE, subtype);
			(*type)->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
			(*type)->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
			return (*type)->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 1);
		}

		// The AAC file, written as the samples come
		class File
		{
		public:
			HRESULT open(const std::string& path)
			{
				Com<IMFMediaType> out, in;
				HRESULT hr = MFCreateSinkWriterFromURL(wide(path).c_str(), nullptr, nullptr, &_writer.p);
				if (SUCCEEDED(hr) && SUCCEEDED(hr = audio_type(MFAudioFormat_AAC, &out.p)))
				{
					out->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytes_per_second);
					hr = _writer->AddStream(out.p, &_stream);
				}
				if (SUCCEEDED(hr) && SUCCEEDED(hr = audio_type(MFAudioFormat_PCM, &in.p)))
				{
					in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 2);
					in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * 2);
					hr = _writer->SetInputMediaType(_stream, in.p, nullptr);
				}
				return SUCCEEDED(hr) ? _writer->BeginWriting() : hr;
			}

			// `data` null: silence
			HRESULT write(const int16_t* data, int64_t count)
			{
				while (count > 0)
				{
					const DWORD n = (DWORD)std::min<int64_t>(count, rate);
					Com<IMFMediaBuffer> buffer;
					Com<IMFSample> sample;
					BYTE* bytes = nullptr;
					HRESULT hr = MFCreateMemoryBuffer(n * 2, &buffer.p);
					if (FAILED(hr) || FAILED(hr = buffer->Lock(&bytes, nullptr, nullptr)))
						return hr;
					if (data)
						std::copy(data, data + n, (int16_t*)bytes);
					else
						std::fill((int16_t*)bytes, (int16_t*)bytes + n, (int16_t)0);
					buffer->Unlock();
					buffer->SetCurrentLength(n * 2);
					if (FAILED(hr = MFCreateSample(&sample.p)))
						return hr;
					sample->AddBuffer(buffer.p);
					sample->SetSampleTime(written * 10000000 / rate);
					sample->SetSampleDuration((int64_t)n * 10000000 / rate);
					if (FAILED(hr = _writer->WriteSample(_stream, sample.p)))
						return hr;
					written += n, count -= n;
					if (data)
						data += n;
				}
				return S_OK;
			}

			HRESULT close() { return _writer.p ? _writer->Finalize() : E_FAIL; }

			int64_t written = 0;							// samples

		private:
			Com<IMFSinkWriter> _writer;
			DWORD _stream = 0;
		};
	}

	bool Microphone::available()
	{
		return true;
	}

	void Microphone::use_test_signal()
	{
		g_test = true;
	}

	std::vector<MicrophoneInfo> Microphone::list()
	{
		std::vector<MicrophoneInfo> found;
		if (g_test)
			return { { "test", "Test signal" } };
		CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		Com<IMMDeviceEnumerator> devices;
		Com<IMMDeviceCollection> all;
		UINT count = 0;
		if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices.p)))
			|| FAILED(devices->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &all.p)) || FAILED(all->GetCount(&count)))
			return found;
		for (UINT i = 0; i < count; i++)
		{
			Com<IMMDevice> device;
			Com<IPropertyStore> properties;
			LPWSTR id = nullptr;
			PROPVARIANT name;
			PropVariantInit(&name);
			if (FAILED(all->Item(i, &device.p)) || FAILED(device->GetId(&id)))
				continue;
			if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties.p)) && SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &name))
				&& name.vt == VT_LPWSTR)
				found.push_back({ narrow(id), narrow(name.pwszVal) });
			PropVariantClear(&name);
			CoTaskMemFree(id);
		}
		return found;
	}

	std::string Microphone::error() const
	{
		const std::lock_guard<std::mutex> lock(_mutex);
		return _error;
	}

	void Microphone::fail(const char* key, long code)
	{
		char text[16];
		std::snprintf(text, sizeof(text), "%08lX", (unsigned long)code);
		Logger::error(std::string("Microphone: ") + key + " (" + text + ")");
		const std::lock_guard<std::mutex> lock(_mutex);
		_error = key;
	}

	void Microphone::start(const std::string& device, const std::string& path)
	{
		stop();
		_quit = _paused = false;
		_level = 0.0f;
		_length = 0.0;
		_error.clear();
		_thread = std::thread(&Microphone::run, this, device, path);
	}

	double Microphone::stop()
	{
		if (!_thread.joinable())
			return 0.0;
		_quit = true;
		_thread.join();
		_level = 0.0f;
		return _length;
	}

	void Microphone::run(std::string device, std::string path)
	{
		const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
		const bool mf = SUCCEEDED(MFStartup(MF_VERSION));
		{
			const bool test = g_test;
			auto last = Clock::now();
			double active = 0.0;							// seconds elapsed, pauses excluded
			File file;
			bool writing = !path.empty();
			HRESULT hr = writing ? file.open(path) : S_OK;
			if (FAILED(hr))
				fail("MIC_FILE", hr), writing = false;

			Com<IMMDeviceEnumerator> devices;
			Com<IMMDevice> microphone;
			Com<IAudioClient> client;
			Com<IAudioCaptureClient> capture;
			bool listening = test;
			if (!test && SUCCEEDED(hr))
			{
				WAVEFORMATEX f{};
				f.wFormatTag = WAVE_FORMAT_PCM;
				f.nChannels = 1;
				f.nSamplesPerSec = rate;
				f.wBitsPerSample = 16;
				f.nBlockAlign = 2;
				f.nAvgBytesPerSec = rate * 2;
				hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices.p));
				// a device unplugged since it was chosen gives way to the one of the system
				if (SUCCEEDED(hr) && (device.empty() || FAILED(devices->GetDevice(wide(device).c_str(), &microphone.p))))
					hr = devices->GetDefaultAudioEndpoint(eCapture, eConsole, &microphone.p);
				DWORD state = 0;
				if (SUCCEEDED(hr) && !device.empty() && SUCCEEDED(microphone->GetState(&state)) && state != DEVICE_STATE_ACTIVE)
				{
					microphone->Release();
					microphone.p = nullptr;
					hr = devices->GetDefaultAudioEndpoint(eCapture, eConsole, &microphone.p);
				}
				if (SUCCEEDED(hr))
					hr = microphone->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&client.p);
				if (SUCCEEDED(hr))									// Windows converts from the format of the device; 0.5 s of buffer
					hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 5000000, 0, &f, nullptr);
				if (SUCCEEDED(hr))
					hr = client->GetService(IID_PPV_ARGS(&capture.p));
				if (SUCCEEDED(hr))
					hr = client->Start();
				listening = SUCCEEDED(hr);
				if (!listening)
					fail(hr == E_ACCESSDENIED ? "MIC_DENIED" : "MIC_NONE", hr);
			}

			bool heard = false;
			int64_t generated = 0;
			std::vector<int16_t> samples;
			while (!_quit)
			{
				Sleep(10);
				const auto now = Clock::now();
				const double elapsed = std::chrono::duration<double>(now - last).count();
				last = now;
				const bool paused = _paused;
				if (!paused)
					active += elapsed;
				samples.clear();
				if (listening && test)
				{
					for (; !paused && generated < (int64_t)(active * rate); generated++)
					{
						const double second = (double)(generated / rate), in = (double)(generated % rate) / rate;
						samples.push_back(in < 0.1 ? (int16_t)(12000.0 * std::sin(6.283185307179586 * (400.0 + 100.0 * std::fmod(second, 20.0)) * in)) : (int16_t)0);
					}
				}
				else if (listening)
				{
					UINT32 frames = 0;
					while (SUCCEEDED(hr = capture->GetNextPacketSize(&frames)) && frames > 0)
					{
						BYTE* data = nullptr;
						DWORD flags = 0;
						if (FAILED(hr = capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr)))
							break;
						const int16_t* s = (const int16_t*)data;
						if (flags & AUDCLNT_BUFFERFLAGS_SILENT)
							samples.insert(samples.end(), frames, 0);
						else
							samples.insert(samples.end(), s, s + frames);
						capture->ReleaseBuffer(frames);
					}
					if (FAILED(hr))
						fail("MIC_LOST", hr), listening = false;		// unplugged: what was said is kept
				}
				int peak = 0;
				for (const int16_t s : samples)
					peak = std::max(peak, std::abs((int)s));
				_level = std::max(peak / 32768.0f, _level - (float)elapsed);
				if (!writing || paused || samples.empty())
					continue;
				heard = true;
				// the device takes time to start, and may skip
				const int64_t missing = (int64_t)(active * rate) - file.written - (int64_t)samples.size();
				if (missing > late)
					hr = file.write(nullptr, missing);
				if (FAILED(hr) || FAILED(hr = file.write(samples.data(), (int64_t)samples.size())))
					fail("MIC_FILE", hr), writing = false;
			}
			if (client.p)
				client->Stop();
			if (heard)
			{
				hr = file.close();
				if (SUCCEEDED(hr))
					_length = (double)file.written / rate;
				else
					fail("MIC_FILE", hr);
			}
		}
		if (mf)
			MFShutdown();
		if (com)
			CoUninitialize();
	}
}

#else

#include "devices/media/gst_media.h"
#include "devices/media/audio_io.h"
#include "miniaudio.h"
#include "common/logger.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace media
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr int rate = 44100;
		std::atomic<bool> test_signal{ false };
		void capture_callback(ma_device* device, void*, const void* input, ma_uint32 frames)
		{
			if (input) static_cast<audio::SampleQueue*>(device->pUserData)->push(static_cast<const float*>(input), (int)frames);
		}
	}
	bool Microphone::available() { return gst::Writer::supported(false); }
	std::vector<MicrophoneInfo> Microphone::list()
	{
		std::vector<MicrophoneInfo> found;
		for (const auto& device : audio_io::input_devices()) found.push_back({device, device});
		return found;
	}
	void Microphone::use_test_signal() { test_signal = true; }
	std::string Microphone::error() const
	{
		const std::lock_guard<std::mutex> lock(_mutex);
		return _error;
	}

	void Microphone::fail(const char* key, long code)
	{
		char text[16];
		std::snprintf(text, sizeof(text), "%08lX", (unsigned long)code);
		Logger::error(std::string("Microphone: ") + key + " (" + text + ")");
		const std::lock_guard<std::mutex> lock(_mutex);
		_error = key;
	}

	void Microphone::start(const std::string& device, const std::string& path)
	{
		stop();
		_quit = _paused = false;
		_level = 0.0f;
		_length = 0.0;
		_error.clear();
		_thread = std::thread(&Microphone::run, this, device, path);
	}

	double Microphone::stop()
	{
		if (!_thread.joinable())
			return 0.0;
		_quit = true;
		_thread.join();
		_level = 0.0f;
		return _length;
	}


	void Microphone::run(std::string name, std::string path)
	{
		const bool test = test_signal;
		gst::Writer writer;
		const bool writing = !path.empty();
		if (writing && !writer.open(path, rate, 1)) { fail("MIC_FILE", 0); return; }
		audio::SampleQueue samples;
		ma_context context{};
		ma_device device{};
		bool context_open = false, device_open = false;
		if (!test)
		{
			if (!std::getenv("EVISTO_NO_AUDIO"))
				context_open = ma_context_init(nullptr, 0, nullptr, &context) == MA_SUCCESS;
			if (context_open && context.backend != ma_backend_null)
			{
				auto config = ma_device_config_init(ma_device_type_capture);
				ma_device_id selected{};
				if (!name.empty())
				{
					ma_device_info* list = nullptr; ma_uint32 count = 0;
					if (ma_context_get_devices(&context, nullptr, nullptr, &list, &count) == MA_SUCCESS)
						for (ma_uint32 i = 0; i < count; i++)
							if (name == list[i].name) { selected = list[i].id; config.capture.pDeviceID = &selected; break; }
				}
				config.capture.format = ma_format_f32;
				config.capture.channels = 2;
				config.sampleRate = rate;
				config.dataCallback = capture_callback;
				config.pUserData = &samples;
				device_open = ma_device_init(&context, &config, &device) == MA_SUCCESS;
				if (device_open && ma_device_start(&device) != MA_SUCCESS) ma_device_uninit(&device), device_open = false;
			}
			if (!device_open)
			{
				if (context_open) ma_context_uninit(&context);
				fail("MIC_NONE", 0);
				return;
			}
		}

		uint64_t written = 0;
		double elapsed = 0.0;
		auto last = Clock::now();
		std::array<float, 4096 * 2> stereo;
		std::array<float, 4096> mono;
		bool ok = true;
		while (!_quit && ok)
		{
			const auto now = Clock::now();
			const double delta = std::chrono::duration<double>(now - last).count();
			last = now;
			if (_paused)
			{
				samples.clear();
				_level = 0.0f;
			}
			else
			{
				elapsed += delta;
				const uint64_t target = (uint64_t)(elapsed * rate);
				float peak = 0.0f;
				while (written < target && !_quit)
				{
					const int count = (int)std::min<uint64_t>(target - written, mono.size());
					if (!test) samples.read(stereo.data(), count);
					for (int i = 0; i < count; i++)
					{
						const double t = (double)(written + i) / rate;
						mono[i] = test ? (t - std::floor(t) < 0.15 ? (float)(0.3 * std::sin(6.28318530718 * (440 + 50 * std::floor(t)) * t)) : 0.0f)
							: (stereo[i * 2] + stereo[i * 2 + 1]) * 0.5f;
						peak = std::max(peak, std::fabs(mono[i]));
					}
					if (writing && !writer.push_audio(mono.data(), count, written, rate, 1))
					{
						fail("MIC_FILE", 0); ok = false; break;
					}
					written += count;
				}
				_level = peak;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		if (device_open) ma_device_uninit(&device);
		if (context_open) ma_context_uninit(&context);
		if (writing && ok && writer.finish()) _length = (double)written / rate;
		else if (writing && ok) fail("MIC_FILE", 0);
	}
}
#endif
