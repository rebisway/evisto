// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/offline.h"
#include "devices/media/encoder.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#include "imgui_app_render.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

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
					imgui_app::render::destroy_texture(_texture);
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
			uint64_t texture() const override { return _shown ? (uint64_t)_texture : 0; }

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
			ImTextureID _texture = 0;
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
					imgui_app::render::destroy_texture(_texture), _texture = 0;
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
					// the alpha of the pictures is not meaningful
					_texture = imgui_app::render::create_texture(_width, _height, imgui_app::render::Format::BGRA, false, true);
				}
				if (!_texture)
					return;
				imgui_app::render::update_texture(_texture, _width, _height, imgui_app::render::Format::BGRA, picture.data());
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

#include "devices/media/gst_media.h"
#include "devices/media/encoder.h"
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>
#include "imgui_app_render.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace media::offline
{
	namespace
	{
		bool g_active = false;
		class OfflinePlayer;
		std::vector<OfflinePlayer*> players;

		struct Track
		{
			GstElement* pipe = nullptr;
			GstElement* sink = nullptr;
			GstSample* next = nullptr;
			bool end = false;
			std::string error;
			~Track() { close(); }
			void discard()
			{
				if (next) gst_sample_unref(next), next = nullptr;
			}
			void close()
			{
				discard();
				if (pipe) gst_element_set_state(pipe, GST_STATE_NULL);
				if (sink) gst_object_unref(sink), sink = nullptr;
				if (pipe) gst_object_unref(pipe), pipe = nullptr;
			}
			bool open(const std::string& path, bool video)
			{
				pipe = gst_element_factory_make("playbin", nullptr);
				sink = gst_element_factory_make("appsink", nullptr);
				if (pipe) gst_object_ref_sink(pipe);
				if (sink) gst_object_ref_sink(sink);
				if (!pipe || !sink) { close(); return false; }
				GstCaps* caps = video ? gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "RGBA", nullptr)
					: gst_caps_new_simple("audio/x-raw", "format", G_TYPE_STRING, "F32LE", "layout", G_TYPE_STRING, "interleaved",
						"rate", G_TYPE_INT, sound_rate, "channels", G_TYPE_INT, sound_channels, nullptr);
				g_object_set(sink, "caps", caps, "sync", FALSE, "max-buffers", 4u, "wait-on-eos", FALSE, nullptr);
				gst_caps_unref(caps);
				gchar* uri = gst_filename_to_uri(path.c_str(), nullptr);
				if (!uri) { close(); return false; }
				g_object_set(pipe, "uri", uri, video ? "video-sink" : "audio-sink", sink, "flags", video ? 1u : 2u, nullptr);
				g_free(uri);
				g_signal_connect(pipe, "source-setup", G_CALLBACK(gst::local_source), nullptr);
				gst_element_set_state(pipe, GST_STATE_PAUSED);
				const auto state = gst_element_get_state(pipe, nullptr, nullptr, 5 * GST_SECOND);
				int streams = 0;
				g_object_get(pipe, video ? "n-video" : "n-audio", &streams, nullptr);
				if (state == GST_STATE_CHANGE_FAILURE || !streams) { close(); return false; }
				return true;
			}
			void play(bool on) { if (pipe) gst_element_set_state(pipe, on ? GST_STATE_PLAYING : GST_STATE_PAUSED); }
			void seek(double seconds)
			{
				discard(); end = false;
				if (pipe) gst_element_seek_simple(pipe, GST_FORMAT_TIME, (GstSeekFlags)(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
					(gint64)(seconds * GST_SECOND));
			}
			double duration() const
			{
				gint64 value = 0;
				return pipe && gst_element_query_duration(pipe, GST_FORMAT_TIME, &value) && value > 0 ? (double)value / GST_SECOND : 0.0;
			}
			bool pull(bool playing)
			{
				if (!pipe || end) return false;
				GstBus* bus = gst_element_get_bus(pipe);
				if (GstMessage* msg = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR))
				{
					error = gst::message_error(msg);
					gst_message_unref(msg);
					end = true;
				}
				gst_object_unref(bus);
				if (end) return false;
				if (next) return true;
				next = playing ? gst_app_sink_try_pull_sample(GST_APP_SINK(sink), 2 * GST_SECOND)
					: gst_app_sink_try_pull_preroll(GST_APP_SINK(sink), 0);
				if (!next) end = gst_app_sink_is_eos(GST_APP_SINK(sink));
				return next != nullptr;
			}
			double timestamp(double fallback) const
			{
				const GstBuffer* buffer = gst_sample_get_buffer(next);
				const auto pts = GST_BUFFER_PTS(buffer);
				if (!GST_CLOCK_TIME_IS_VALID(pts)) return fallback;
				const GstSegment* segment = gst_sample_get_segment(next);
				const auto time = segment ? gst_segment_to_stream_time(segment, GST_FORMAT_TIME, pts) : pts;
				return GST_CLOCK_TIME_IS_VALID(time) ? (double)time / GST_SECOND : fallback;
			}
		};

		class OfflinePlayer : public Player
		{
		public:
			~OfflinePlayer() override
			{
				std::erase(players, this);
				if (_texture) imgui_app::render::destroy_texture(_texture);
			}
			bool load(const std::string& path, std::string& error)
			{
				if (!gst::available(&error)) return false;
				const bool video = _video.open(path, true), sound = _audio.open(path, false);
				if (!video && !sound) { error = "Cannot decode media for export"; return false; }
				_duration = std::max(_video.duration(), _audio.duration());
				players.push_back(this);
				return true;
			}
			void play() override
			{
				if (_ended) seek(0);
				_playing = true; _video.play(true); _audio.play(true);
			}
			void pause() override { _playing = false; _video.play(false); _audio.play(false); }
			bool playing() const override { return _playing && !_ended; }
			bool ended() const override { return _ended; }
			void seek(double seconds) override
			{
				_time = std::max(0.0, std::isfinite(seconds) ? seconds : 0.0);
				_audio_time = _video_time = _time;
				_ended = false; _video.seek(_time); _audio.seek(_time);
			}
			double time() const override { return _time; }
			double duration() const override { return _duration; }
			void set_volume(double volume) override { _volume = (float)std::clamp(volume, 0.0, 1.0); }
			void set_loop(bool loop) override { _loop = loop; }
			std::string error() const override { return _video.error.empty() ? _audio.error : _video.error; }
			bool has_video() const override { return _video.pipe != nullptr; }
			int width() const override { return _width; }
			int height() const override { return _height; }
			uint64_t texture() const override { return (uint64_t)_texture; }
			void update() override
			{
				while (_video.pull(_playing))
				{
					const double t = _video.timestamp(_video_time);
					if (t > _time + 0.0001) break;
					show(_video.next);
					const auto duration = GST_BUFFER_DURATION(gst_sample_get_buffer(_video.next));
					_video.discard();
					_video_time = t + (GST_CLOCK_TIME_IS_VALID(duration) && duration > 0 ? (double)duration / GST_SECOND : 1.0 / 30.0);
					if (!_playing) break;
				}
			}
			void advance(float* mix, int frames)
			{
				if (!playing()) return;
				while (frames > 0)
				{
					const int64_t start = (int64_t)std::llround(_time * sound_rate);
					const int64_t remaining = _duration > 0 ? (int64_t)std::llround(_duration * sound_rate) - start : frames;
					const int count = (int)std::min<int64_t>(frames, std::max<int64_t>(0, remaining));
					const int64_t end = start + count;
					while (count && _audio.pull(true))
					{
						GstBuffer* buffer = gst_sample_get_buffer(_audio.next);
						GstMapInfo map{};
						if (!gst_buffer_map(buffer, &map, GST_MAP_READ)) { _audio.discard(); continue; }
						const int64_t first = (int64_t)std::llround(_audio.timestamp(_audio_time) * sound_rate);
						const int64_t length = map.size / (sound_channels * sizeof(float)), last = first + length;
						const int64_t from = std::max(start, first), to = std::min(end, last);
						const auto* samples = reinterpret_cast<const float*>(map.data);
						for (int64_t i = from; i < to; i++)
							for (int ch = 0; ch < sound_channels; ch++)
								mix[(i - start) * sound_channels + ch] += samples[(i - first) * sound_channels + ch] * _volume;
						gst_buffer_unmap(buffer, &map);
						if (last > end) break;
						_audio_time = (double)last / sound_rate;
						_audio.discard();
					}
					_time = (double)end / sound_rate;
					mix += count * sound_channels; frames -= count;
					if ((_duration > 0 && end >= (int64_t)std::llround(_duration * sound_rate))
						|| (_duration <= 0 && (!_audio.pipe || _audio.end) && (!_video.pipe || _video.end)))
					{
						if (_loop && count) seek(0);
						else { _ended = true; pause(); break; }
					}
					if (!count) break;
				}
			}
		private:
			Track _video, _audio;
			ImTextureID _texture = 0;
			int _width = 0, _height = 0;
			double _time = 0.0, _duration = 0.0, _audio_time = 0.0, _video_time = 0.0;
			float _volume = 1.0f;
			bool _playing = false, _ended = false, _loop = false;
			void show(GstSample* sample)
			{
				GstVideoInfo info;
				GstVideoFrame frame{};
				if (!gst_video_info_from_caps(&info, gst_sample_get_caps(sample)) ||
					!gst_video_frame_map(&frame, &info, gst_sample_get_buffer(sample), GST_MAP_READ)) return;
				const int w = GST_VIDEO_FRAME_WIDTH(&frame), h = GST_VIDEO_FRAME_HEIGHT(&frame);
				if (w > 0 && h > 0 && w <= 8192 && h <= 8192)
				{
					if (w != _width || h != _height)
					{
						if (_texture) imgui_app::render::destroy_texture(_texture);
						_width = w; _height = h;
						_texture = imgui_app::render::create_texture(w, h, imgui_app::render::Format::RGBA, false, true);
					}
					const int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
					if (_texture && stride >= w * 4)
						imgui_app::render::update_texture(_texture, w, h, imgui_app::render::Format::RGBA, GST_VIDEO_FRAME_PLANE_DATA(&frame, 0), stride / 4);
				}
				gst_video_frame_unmap(&frame);
			}
		};
	}
	void start() { g_active = true; }
	void stop() { g_active = false; }
	bool active() { return g_active; }
	std::unique_ptr<Player> open(const std::string& path, std::string& error)
	{
		auto player = std::make_unique<OfflinePlayer>();
		if (!player->load(path, error)) return nullptr;
		return player;
	}
	void advance(float* mix, int frames) { for (auto* p : players) p->advance(mix, frames); }
}
#endif
