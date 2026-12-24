// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/encoder.h"

namespace media
{
	static constexpr size_t max_waiting = 4;				// pictures drawn in advance
}

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <codecapi.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace media
{
	static constexpr UINT32 sharpness = 85;					// of 100
	static constexpr double bits_per_pixel = 0.12;			// for an encoder that only knows a rate
	static constexpr int sound_bytes_per_second = 20000;	// 160 kbit/s

	namespace
	{
		template <typename T> struct Com
		{
			T* p = nullptr;
			Com() = default;
			Com(const Com&) = delete;
			Com& operator=(const Com&) = delete;
			~Com() { reset(); }
			void reset() { if (p) p->Release(), p = nullptr; }
			T* operator->() const { return p; }
		};

		// Picture in BT.709, reduced range, as players expect a HD video. `rgba` has its rows from the top.
		void to_nv12(const uint8_t* rgba, int width, int height, uint8_t* out)
		{
			const size_t row = (size_t)width * 4;
			uint8_t* luma = out;
			for (int y = 0; y < height; y++)
			{
				const uint8_t* p = rgba + row * y;
				for (int x = 0; x < width; x++, p += 4)
					*luma++ = (uint8_t)((p[0] * 11966 + p[1] * 40254 + p[2] * 4064 + (16 << 16) + 32768) >> 16);
			}
			uint8_t* chroma = out + (size_t)width * height;
			for (int y = 0; y < height; y += 2)
			{
				const uint8_t* a = rgba + row * y;
				const uint8_t* b = a + row;
				for (int x = 0; x < width; x += 2, a += 8, b += 8)
				{
					const int r = a[0] + a[4] + b[0] + b[4], g = a[1] + a[5] + b[1] + b[5], v = a[2] + a[6] + b[2] + b[6];
					*chroma++ = (uint8_t)((r * -6596 + g * -22189 + v * 28784 + (128 << 18) + 131072) >> 18);
					*chroma++ = (uint8_t)((r * 28784 + g * -26145 + v * -2639 + (128 << 18) + 131072) >> 18);
				}
			}
		}

		class Writer
		{
		public:
			HRESULT open(const std::string& path, int width, int height, int fps, bool hardware)
			{
				std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0), L'\0');
				MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), (int)wide.size());
				Com<IMFAttributes> options;
				HRESULT hr = MFCreateAttributes(&options.p, 2);
				if (FAILED(hr))
					return hr;
				options->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
				options->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, hardware);
				_writer.reset();
				if (FAILED(hr = MFCreateSinkWriterFromURL(wide.c_str(), nullptr, options.p, &_writer.p)))
					return hr;

				auto video = [&](const GUID& subtype, IMFMediaType** type) {
					MFCreateMediaType(type);
					(*type)->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
					(*type)->SetGUID(MF_MT_SUBTYPE, subtype);
					(*type)->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
					(*type)->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
					(*type)->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
					(*type)->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
					(*type)->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
					MFSetAttributeSize(*type, MF_MT_FRAME_SIZE, width, height);
					MFSetAttributeRatio(*type, MF_MT_FRAME_RATE, fps, 1);
					MFSetAttributeRatio(*type, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
				};
				Com<IMFMediaType> encoded, picture;
				video(MFVideoFormat_H264, &encoded.p);
				encoded->SetUINT32(MF_MT_AVG_BITRATE, (UINT32)std::min(bits_per_pixel * width * height * fps, 80e6));
				encoded->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
				encoded->SetUINT32(MF_MT_MAX_KEYFRAME_SPACING, fps * 2);	// a player jumps anywhere at once
				if (FAILED(hr = _writer->AddStream(encoded.p, &_video)))
					return hr;
				video(MFVideoFormat_NV12, &picture.p);
				picture->SetUINT32(MF_MT_DEFAULT_STRIDE, width);
				// the same sharpness everywhere: hardly any bit for a still slide, many for a move
				Com<IMFAttributes> quality;
				MFCreateAttributes(&quality.p, 2);
				quality->SetUINT32(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_Quality);
				quality->SetUINT32(CODECAPI_AVEncCommonQuality, sharpness);
				if (FAILED(_writer->SetInputMediaType(_video, picture.p, quality.p)) && FAILED(hr = _writer->SetInputMediaType(_video, picture.p, nullptr)))
					return hr;

				auto sound = [&](const GUID& subtype, IMFMediaType** type) {
					MFCreateMediaType(type);
					(*type)->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
					(*type)->SetGUID(MF_MT_SUBTYPE, subtype);
					(*type)->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
					(*type)->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sound_rate);
					(*type)->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, sound_channels);
				};
				Com<IMFMediaType> aac, pcm;
				sound(MFAudioFormat_AAC, &aac.p);
				aac->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, sound_bytes_per_second);
				if (FAILED(hr = _writer->AddStream(aac.p, &_sound)))
					return hr;
				sound(MFAudioFormat_PCM, &pcm.p);
				pcm->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, sound_channels * 2);
				pcm->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, sound_rate * sound_channels * 2);
				if (FAILED(hr = _writer->SetInputMediaType(_sound, pcm.p, nullptr)))
					return hr;
				return _writer->BeginWriting();
			}

			HRESULT write(const std::vector<uint8_t>& rgba, const std::vector<float>& sound, int width, int height, int fps)
			{
				HRESULT hr = sample(_video, (DWORD)((size_t)width * height * 3 / 2), _frames * 10000000 / fps, 10000000 / fps,
					[&](BYTE* to) { to_nv12(rgba.data(), width, height, to); });
				_frames++;
				if (FAILED(hr) || sound.empty())
					return hr;
				const int64_t count = (int64_t)sound.size() / sound_channels;
				hr = sample(_sound, (DWORD)(sound.size() * 2), _samples * 10000000 / sound_rate, count * 10000000 / sound_rate, [&](BYTE* to) {
					int16_t* s = (int16_t*)to;
					for (const float v : sound)
						*s++ = (int16_t)(std::clamp(v, -1.0f, 1.0f) * 32767.0f);
				});
				_samples += count;
				return hr;
			}

			HRESULT close() { return _writer->Finalize(); }

		private:
			Com<IMFSinkWriter> _writer;
			DWORD _video = 0, _sound = 0;
			int64_t _frames = 0, _samples = 0;

			template <typename F> HRESULT sample(DWORD stream, DWORD size, int64_t time, int64_t duration, F&& fill)
			{
				Com<IMFMediaBuffer> buffer;
				Com<IMFSample> s;
				BYTE* data = nullptr;
				HRESULT hr = MFCreateMemoryBuffer(size, &buffer.p);
				if (FAILED(hr) || FAILED(hr = buffer->Lock(&data, nullptr, nullptr)))
					return hr;
				fill(data);
				buffer->Unlock();
				buffer->SetCurrentLength(size);
				if (FAILED(hr = MFCreateSample(&s.p)))
					return hr;
				s->AddBuffer(buffer.p);
				s->SetSampleTime(time);
				s->SetSampleDuration(duration);
				return _writer->WriteSample(stream, s.p);
			}
		};
	}

	bool Encoder::available()
	{
		return true;
	}

	void Encoder::open(const std::string& path, int width, int height, int fps)
	{
		close();
		_failed = _ended = false;
		_error.clear();
		_thread = std::thread(&Encoder::run, this, path, width, height, fps);
	}

	void Encoder::add(std::vector<uint8_t>&& rgba, std::vector<float>&& sound)
	{
		std::unique_lock<std::mutex> lock(_mutex);
		_changed.wait(lock, [&] { return _frames.size() < max_waiting || _failed; });
		if (_failed)
			return;
		_frames.push_back({ std::move(rgba), std::move(sound) });
		_changed.notify_all();
	}

	bool Encoder::close()
	{
		if (!_thread.joinable())
			return false;
		{
			const std::lock_guard<std::mutex> lock(_mutex);
			_ended = true;
		}
		_changed.notify_all();
		_thread.join();
		_frames.clear();
		return !_failed;
	}

	std::string Encoder::error() const
	{
		const std::lock_guard<std::mutex> lock(_mutex);
		return _error;
	}

	void Encoder::fail(const char* what, long code)
	{
		char text[96];
		std::snprintf(text, sizeof(text), "%s (%08lX)", what, (unsigned long)code);
		{
			const std::lock_guard<std::mutex> lock(_mutex);
			_error = text;
			_failed = true;
		}
		_changed.notify_all();
	}

	void Encoder::run(std::string path, int width, int height, int fps)
	{
		const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
		const bool mf = SUCCEEDED(MFStartup(MF_VERSION));
		{
			Writer writer;
			// the encoder of Windows gives the same file everywhere; that of the graphics card takes the sizes it refuses
			HRESULT hr = writer.open(path, width, height, fps, false);
			if (FAILED(hr))
				hr = writer.open(path, width, height, fps, true);
			if (FAILED(hr))
				fail("cannot start the encoder", hr);
			while (!_failed)
			{
				Frame frame;
				{
					std::unique_lock<std::mutex> lock(_mutex);
					_changed.wait(lock, [&] { return !_frames.empty() || _ended; });
					if (_frames.empty())
						break;
					frame = std::move(_frames.front());
					_frames.pop_front();
				}
				_changed.notify_all();
				if (FAILED(hr = writer.write(frame.rgba, frame.sound, width, height, fps)))
					fail("cannot encode", hr);
			}
			if (!_failed && FAILED(hr = writer.close()))
				fail("cannot end the file", hr);
		}
		if (mf)
			MFShutdown();
		if (com)
			CoUninitialize();
	}
}

#else

#include "devices/media/gst_media.h"
#include <cstdio>

namespace media
{
	bool Encoder::available() { return gst::Writer::supported(true); }
	void Encoder::open(const std::string& path, int width, int height, int fps)
	{
		close();
		_failed = _ended = false;
		_error.clear();
		_thread = std::thread(&Encoder::run, this, path, width, height, fps);
	}

	void Encoder::add(std::vector<uint8_t>&& rgba, std::vector<float>&& sound)
	{
		std::unique_lock<std::mutex> lock(_mutex);
		_changed.wait(lock, [&] { return _frames.size() < max_waiting || _failed; });
		if (_failed)
			return;
		_frames.push_back({ std::move(rgba), std::move(sound) });
		_changed.notify_all();
	}

	bool Encoder::close()
	{
		if (!_thread.joinable())
			return false;
		{
			const std::lock_guard<std::mutex> lock(_mutex);
			_ended = true;
		}
		_changed.notify_all();
		_thread.join();
		_frames.clear();
		return !_failed;
	}

	std::string Encoder::error() const
	{
		const std::lock_guard<std::mutex> lock(_mutex);
		return _error;
	}

	void Encoder::fail(const char* what, long code)
	{
		char text[96];
		std::snprintf(text, sizeof(text), "%s (%08lX)", what, (unsigned long)code);
		{
			const std::lock_guard<std::mutex> lock(_mutex);
			_error = text;
			_failed = true;
		}
		_changed.notify_all();
	}


	void Encoder::run(std::string path, int width, int height, int fps)
	{
		gst::Writer writer;
		if (!writer.open(path, sound_rate, sound_channels, width, height, fps))
		{
			fail(writer.error.c_str(), 0);
			return;
		}
		uint64_t picture = 0, sample = 0;
		while (!_failed)
		{
			Frame frame;
			{
				std::unique_lock<std::mutex> lock(_mutex);
				_changed.wait(lock, [&] { return !_frames.empty() || _ended; });
				if (_frames.empty()) break;
				frame = std::move(_frames.front());
				_frames.pop_front();
			}
			_changed.notify_all();
			if (!writer.push_video(frame.rgba.data(), frame.rgba.size(), picture++, fps) ||
				!writer.push_audio(frame.sound.data(), frame.sound.size(), sample, sound_rate, sound_channels))
			{
				fail(writer.error.c_str(), 0);
				break;
			}
			sample += frame.sound.size() / sound_channels;
		}
		if (!_failed && !writer.finish()) fail(writer.error.c_str(), 0);
	}
}
#endif
