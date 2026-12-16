// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "media/offline.h"
#include "media/encoder.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#include <GL/gl.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

// Constants above OpenGL 1.1 (the headers of Windows stop there)
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_TEXTURE_SWIZZLE_A
#define GL_TEXTURE_SWIZZLE_A 0x8E45
#endif

namespace media::offline
{
	namespace
	{
		constexpr double second = 1e7;						// units of time of Media Foundation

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

		class OfflinePlayer;
		bool g_active = false;
		std::vector<OfflinePlayer*> g_players;

		// The sound and the pictures are read apart: each one at its own pace
		class OfflinePlayer : public Player
		{
		public:
			OfflinePlayer() { g_players.push_back(this); }
			~OfflinePlayer() override
			{
				g_players.erase(std::remove(g_players.begin(), g_players.end(), this), g_players.end());
				if (_texture)
					glDeleteTextures(1, &_texture);
			}

			bool load(const std::string& path, std::string& error)
			{
				std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0), L'\0');
				MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), (int)wide.size());
				open_sound(wide);
				open_video(wide);
				if (!_sound.p && !_video.p)
				{
					error = "cannot open " + path;
					return false;
				}
				PROPVARIANT length;
				PropVariantInit(&length);
				IMFSourceReader* reader = _video.p ? _video.p : _sound.p;
				if (SUCCEEDED(reader->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &length)))
					_duration = (double)length.uhVal.QuadPart / second;
				PropVariantClear(&length);
				return true;
			}

			void play() override
			{
				if (_ended)
					seek(0.0);
				_playing = true;
			}
			void pause() override { _playing = false; }
			bool playing() const override { return _playing && !_ended; }
			bool ended() const override { return _ended; }
			double time() const override { return _time; }
			double duration() const override { return _duration; }
			void set_volume(double volume) override { _volume = (float)std::clamp(volume, 0.0, 1.0); }
			void set_loop(bool loop) override { _loop = loop; }
			std::string error() const override { return ""; }
			bool has_video() const override { return _width > 0; }
			int width() const override { return _width; }
			int height() const override { return _height; }
			unsigned texture() const override { return _shown ? _texture : 0; }

			void seek(double seconds) override
			{
				_time = std::max(seconds, 0.0);
				_ended = false;
				go(_sound.p), go(_video.p);
				_samples.clear();
				_sample_next = 0;
				_sound_end = _video_end = _placed = false;
				_next.clear();
				_next_time = -1.0;
			}

			// The picture at the current time
			void update() override
			{
				if (!_video.p)
					return;
				while (!_video_end && (_next_time <= _time || _next.empty()))
				{
					if (!_next.empty())
						show(_next);
					if (!read_picture())
						break;
					if (!_shown && !_next.empty())			// the first one, until the next is due
						show(_next);
				}
				if (_video_end && !_next.empty() && _next_time <= _time)
					show(_next), _next.clear();
			}

			void advance(float* mix, int frames)
			{
				if (!playing())
					return;
				for (int done = 0; done < frames && !_sound_end && _sound.p;)
				{
					if (_sample_next >= _samples.size())
					{
						if (!read_sound())
							break;
						continue;
					}
					const int n = std::min(frames - done, (int)((_samples.size() - _sample_next) / sound_channels));
					for (int i = 0; i < n * sound_channels; i++)
						mix[done * sound_channels + i] += _samples[_sample_next + i] / 32768.0f * _volume;
					_sample_next += (size_t)n * sound_channels;
					done += n;
				}
				_time += (double)frames / sound_rate;
				if (_duration > 0.0 ? _time < _duration : !(_sound_end || !_sound.p))
					return;
				if (_loop)
					seek(0.0);
				else
					_ended = true, _time = _duration;
			}

		private:
			static constexpr DWORD sound_stream = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
			static constexpr DWORD video_stream = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
			Com<IMFSourceReader> _sound, _video;
			std::vector<int16_t> _samples;					// decoded, from _sample_next on
			size_t _sample_next = 0;
			bool _placed = false;							// the samples before the place asked were dropped
			bool _sound_end = false, _video_end = false;
			std::vector<uint8_t> _next;						// decoded picture not yet due, BGRA from the top
			double _next_time = -1.0;
			int _width = 0, _height = 0, _left = 0, _top = 0;
			GLuint _texture = 0;
			bool _shown = false, _playing = false, _ended = false, _loop = false;
			float _volume = 1.0f;
			double _time = 0.0, _duration = 0.0;

			void go(IMFSourceReader* reader) const
			{
				PROPVARIANT place;
				if (!reader || FAILED(InitPropVariantFromInt64((LONGLONG)(_time * second), &place)))
					return;
				reader->SetCurrentPosition(GUID_NULL, place);
				PropVariantClear(&place);
			}

			void open_sound(const std::wstring& path)
			{
				Com<IMFMediaType> type;
				HRESULT hr = MFCreateSourceReaderFromURL(path.c_str(), nullptr, &_sound.p);
				if (SUCCEEDED(hr) && SUCCEEDED(hr = MFCreateMediaType(&type.p)))
				{
					_sound->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
					hr = _sound->SetStreamSelection(sound_stream, TRUE);
					type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
					type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
					type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
					type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sound_rate);
					type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, sound_channels);
					if (SUCCEEDED(hr))
						hr = _sound->SetCurrentMediaType(sound_stream, nullptr, type.p);
				}
				if (FAILED(hr))
					_sound.reset();
			}

			void open_video(const std::wstring& path)
			{
				Com<IMFAttributes> options;
				Com<IMFMediaType> type;
				MFCreateAttributes(&options.p, 1);
				options->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
				HRESULT hr = MFCreateSourceReaderFromURL(path.c_str(), options.p, &_video.p);
				if (SUCCEEDED(hr) && SUCCEEDED(hr = MFCreateMediaType(&type.p)))
				{
					_video->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
					hr = _video->SetStreamSelection(video_stream, TRUE);
					type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
					type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
					if (SUCCEEDED(hr))
						hr = _video->SetCurrentMediaType(video_stream, nullptr, type.p);
				}
				if (FAILED(hr) || !read_size())
					_video.reset();
			}

			// Size of the picture: the part to show, when the encoded one is larger
			bool read_size()
			{
				Com<IMFMediaType> type;
				UINT32 w = 0, h = 0;
				if (FAILED(_video->GetCurrentMediaType(video_stream, &type.p)) || FAILED(MFGetAttributeSize(type.p, MF_MT_FRAME_SIZE, &w, &h)) || !w || !h)
					return false;
				MFVideoArea area{};
				_left = _top = 0;
				if (SUCCEEDED(type->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, (UINT8*)&area, sizeof(area), nullptr))
					&& area.Area.cx > 0 && area.Area.cy > 0 && area.OffsetX.value + area.Area.cx <= (int)w && area.OffsetY.value + area.Area.cy <= (int)h)
					_left = area.OffsetX.value, _top = area.OffsetY.value, w = area.Area.cx, h = area.Area.cy;
				if (_texture && ((int)w != _width || (int)h != _height))
					glDeleteTextures(1, &_texture), _texture = 0;
				_width = (int)w, _height = (int)h;
				return true;
			}

			bool read_sound()
			{
				DWORD flags = 0;
				LONGLONG time = 0;
				Com<IMFSample> sample;
				_samples.clear();
				_sample_next = 0;
				if (FAILED(_sound->ReadSample(sound_stream, 0, nullptr, &flags, &time, &sample.p)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM))
					return _sound_end = true, false;
				Com<IMFMediaBuffer> buffer;
				BYTE* data = nullptr;
				DWORD size = 0;
				if (!sample.p || FAILED(sample->ConvertToContiguousBuffer(&buffer.p)) || FAILED(buffer->Lock(&data, nullptr, &size)))
					return true;
				_samples.assign((const int16_t*)data, (const int16_t*)data + size / sizeof(int16_t));
				buffer->Unlock();
				if (!_placed)								// the file is only found again at the start of a block
				{
					const double before = (_time - (double)time / second) * sound_rate;
					if (before >= (double)(_samples.size() / sound_channels))
						_sample_next = _samples.size();
					else
						_placed = true, _sample_next = (size_t)std::max(before, 0.0) * sound_channels;
				}
				return true;
			}

			// Decodes one more picture into _next
			bool read_picture()
			{
				DWORD flags = 0;
				LONGLONG time = 0;
				Com<IMFSample> sample;
				if (FAILED(_video->ReadSample(video_stream, 0, nullptr, &flags, &time, &sample.p)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM))
				{
					_next.clear();
					return _video_end = true, false;
				}
				if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)
					read_size();
				if (!sample.p)
					return true;
				_next_time = (double)time / second;
				Com<IMFMediaBuffer> buffer;
				Com<IMF2DBuffer> plane;
				if (FAILED(sample->ConvertToContiguousBuffer(&buffer.p)))
					return true;
				BYTE* data = nullptr;
				LONG pitch = 0;
				_next.resize((size_t)_width * _height * 4);
				const size_t row = (size_t)_width * 4;
				auto copy = [&] {
					for (int y = 0; y < _height; y++)
						std::memcpy(_next.data() + row * y, data + (ptrdiff_t)pitch * (y + _top) + _left * 4, row);
				};
				if (SUCCEEDED(buffer->QueryInterface(IID_PPV_ARGS(&plane.p))) && SUCCEEDED(plane->Lock2D(&data, &pitch)))
				{
					copy();
					plane->Unlock2D();
				}
				else
				{
					Com<IMFMediaType> type;
					UINT32 stride = 0, w = 0, h = 0;
					DWORD size = 0;
					_video->GetCurrentMediaType(video_stream, &type.p);
					MFGetAttributeSize(type.p, MF_MT_FRAME_SIZE, &w, &h);
					if (FAILED(type->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride)))
						stride = w * 4;
					pitch = (LONG)stride;
					if (FAILED(buffer->Lock(&data, nullptr, &size)))
						return true;
					BYTE* start = data;
					if (size >= (size_t)std::abs(pitch) * h)
					{
						if (pitch < 0)						// rows from the bottom
							data = start + (size_t)-pitch * (h - 1);
						copy();
					}
					buffer->Unlock();
				}
				return true;
			}

			void show(const std::vector<uint8_t>& picture)
			{
				if (!_texture)
				{
					glGenTextures(1, &_texture);
					glBindTexture(GL_TEXTURE_2D, _texture);
					glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
					glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
					glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
					glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
					glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);	// the alpha of the pictures is not meaningful
					glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, _width, _height, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
				}
				glBindTexture(GL_TEXTURE_2D, _texture);
				glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
				glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
				glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, GL_BGRA, GL_UNSIGNED_BYTE, picture.data());
				_shown = true;
			}
		};
	}

	void start() { g_active = true; }
	void stop() { g_active = false; }
	bool active() { return g_active; }

	std::unique_ptr<Player> open(const std::string& path, std::string& error)
	{
		auto player = std::make_unique<OfflinePlayer>();
		if (!player->load(path, error))
			return nullptr;
		return player;
	}

	void advance(float* mix, int frames)
	{
		for (OfflinePlayer* p : g_players)
			p->advance(mix, frames);
	}
}

#else

namespace media::offline
{
	void start() {}
	void stop() {}
	bool active() { return false; }
	std::unique_ptr<Player> open(const std::string&, std::string& error) { error = "not available on this system yet"; return nullptr; }
	void advance(float*, int) {}
}

#endif
