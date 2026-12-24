// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/player.h"
#include "devices/media/offline.h"

#ifdef _WIN32
#include <windows.h>
#include <mfapi.h>
#include <mfmediaengine.h>
#include <dxgiformat.h>
#include <wincodec.h>
#include "imgui_app_render.h"
#include <algorithm>
#include <atomic>
#include <cmath>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace media
{
	namespace
	{
		bool start(std::string& error)
		{
			static int state = 0;						// 0 not tried, 1 running, -1 failed
			if (state == 0)
			{
				// the main thread may already be in an apartment (file dialogs): RPC_E_CHANGED_MODE is fine
				CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
				state = SUCCEEDED(MFStartup(MF_VERSION)) ? 1 : -1;
			}
			if (state < 0)
				error = "Media Foundation is not available on this system";
			return state > 0;
		}

		std::wstring wide(const std::string& utf8)
		{
			std::wstring w(MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), w.data(), (int)w.size());
			return w;
		}

		// Events of the media engine, sent from its own threads
		class Notify : public IMFMediaEngineNotify
		{
		public:
			std::atomic<bool> loaded{ false }, failed{ false };
			std::atomic<long> code{ 0 };

			STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
			{
				if (riid == __uuidof(IUnknown) || riid == __uuidof(IMFMediaEngineNotify))
				{
					*ppv = static_cast<IMFMediaEngineNotify*>(this);
					AddRef();
					return S_OK;
				}
				*ppv = nullptr;
				return E_NOINTERFACE;
			}
			STDMETHODIMP_(ULONG) AddRef() override { return ++_refs; }
			STDMETHODIMP_(ULONG) Release() override
			{
				const ULONG r = --_refs;
				if (r == 0)
					delete this;
				return r;
			}
			STDMETHODIMP EventNotify(DWORD event, DWORD_PTR, DWORD param2) override
			{
				if (event == MF_MEDIA_ENGINE_EVENT_LOADEDMETADATA)
					loaded = true;
				else if (event == MF_MEDIA_ENGINE_EVENT_ERROR)
					code = (long)param2, failed = true;
				return S_OK;
			}

		private:
			std::atomic<ULONG> _refs{ 1 };
		};

		template <typename T> void release(T*& p)
		{
			if (p)
				p->Release(), p = nullptr;
		}

		// The media engine in frame-server mode, without Direct3D: each new frame is copied into a WIC bitmap, then
		// into a texture
		class MFPlayer : public Player
		{
		public:
			~MFPlayer() override
			{
				if (_engine)
					_engine->Shutdown();
				release(_engine);
				release(_notify);
				release(_bitmap);
				release(_wic);
				if (_texture)
					imgui_app::render::destroy_texture(_texture);
			}

			bool load(const std::string& path, std::string& error)
			{
				IMFMediaEngineClassFactory* factory = nullptr;
				IMFAttributes* attributes = nullptr;
				HRESULT hr = CoCreateInstance(CLSID_MFMediaEngineClassFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
				if (SUCCEEDED(hr))
					hr = MFCreateAttributes(&attributes, 2);
				if (SUCCEEDED(hr))
				{
					_notify = new Notify();
					attributes->SetUnknown(MF_MEDIA_ENGINE_CALLBACK, _notify);
					attributes->SetUINT32(MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT, DXGI_FORMAT_B8G8R8A8_UNORM);
					hr = factory->CreateInstance(0, attributes, &_engine);
				}
				release(attributes);
				release(factory);
				if (FAILED(hr))
				{
					error = "cannot create the media engine";
					return false;
				}
				_engine->SetAutoPlay(FALSE);
				_engine->SetPreload(MF_MEDIA_ENGINE_PRELOAD_AUTOMATIC);
				BSTR url = SysAllocString(wide(path).c_str());
				hr = _engine->SetSource(url);
				SysFreeString(url);
				if (FAILED(hr))
				{
					error = "cannot open " + path;
					return false;
				}
				return true;
			}

			void play() override
			{
				if (_engine->IsEnded())
					_engine->SetCurrentTime(0.0);
				_engine->Play();
			}
			void pause() override { _engine->Pause(); }
			bool playing() const override { return !_engine->IsPaused() && !_engine->IsEnded(); }
			bool ended() const override { return _engine->IsEnded() != FALSE; }
			void seek(double seconds) override { _engine->SetCurrentTime(std::max(seconds, 0.0)); }
			double time() const override { return _engine->GetCurrentTime(); }
			double duration() const override
			{
				const double d = _engine->GetDuration();
				return std::isfinite(d) && d > 0.0 ? d : 0.0;
			}
			void set_volume(double volume) override { _engine->SetVolume(std::clamp(volume, 0.0, 1.0)); }
			void set_loop(bool loop) override { _engine->SetLoop(loop ? TRUE : FALSE); }

			std::string error() const override
			{
				if (!_notify->failed)
					return _failure;
				switch (_notify->code)
				{
				case MF_MEDIA_ENGINE_ERR_DECODE: return "cannot decode the file";
				case MF_MEDIA_ENGINE_ERR_SRC_NOT_SUPPORTED: return "format not supported";
				default: return "cannot play the file";
				}
			}

			bool has_video() const override { return _width > 0; }
			int width() const override { return _width; }
			int height() const override { return _height; }
			uint64_t texture() const override { return _has_frame ? (uint64_t)_texture : 0; }

			void update() override
			{
				if (_notify->failed || !_failure.empty() || !_notify->loaded)
					return;
				if (!_width && !prepare_video())
					return;
				LONGLONG pts = 0;
				if (_engine->OnVideoStreamTick(&pts) != S_OK)
					return;									// no new frame
				const MFVideoNormalizedRect source{ 0.0f, 0.0f, 1.0f, 1.0f };
				const RECT target{ 0, 0, _width, _height };
				const MFARGB border{ 0, 0, 0, 255 };
				if (FAILED(_engine->TransferVideoFrame(_bitmap, &source, &target, &border)))
				{
					_failure = "cannot read the frames of the video";
					return;
				}
				IWICBitmapLock* lock = nullptr;
				const WICRect all{ 0, 0, _width, _height };
				if (FAILED(_bitmap->Lock(&all, WICBitmapLockRead, &lock)))
					return;
				UINT stride = 0, size = 0;
				BYTE* data = nullptr;
				lock->GetStride(&stride);
				lock->GetDataPointer(&size, &data);
				imgui_app::render::update_texture(_texture, _width, _height, imgui_app::render::Format::BGRA, data, (int)(stride / 4));
				lock->Release();
				_has_frame = true;
			}

		private:
			// Once the size is known: the WIC bitmap and the texture of the frames; false for a sound file
			bool prepare_video()
			{
				if (_tried_video)
					return false;
				_tried_video = true;
				DWORD w = 0, h = 0;
				if (!_engine->HasVideo() || FAILED(_engine->GetNativeVideoSize(&w, &h)) || !w || !h)
					return false;
				if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&_wic)))
					|| FAILED(_wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppBGRA, WICBitmapCacheOnDemand, &_bitmap)))
				{
					_failure = "cannot prepare the frames of the video";
					return false;
				}
				// the alpha of the frames is not meaningful
				_texture = imgui_app::render::create_texture((int)w, (int)h, imgui_app::render::Format::BGRA, false, true);
				if (!_texture)
					return false;
				_width = (int)w, _height = (int)h;
				return true;
			}

			IMFMediaEngine* _engine = nullptr;
			Notify* _notify = nullptr;
			IWICImagingFactory* _wic = nullptr;
			IWICBitmap* _bitmap = nullptr;
			ImTextureID _texture = 0;
			int _width = 0, _height = 0;
			bool _tried_video = false, _has_frame = false;
			std::string _failure;
		};
	}

	std::unique_ptr<Player> Player::open(const std::string& path, std::string& error)
	{
		if (!start(error))
			return nullptr;
		if (offline::active())
			return offline::open(path, error);
		auto player = std::make_unique<MFPlayer>();
		if (!player->load(path, error))
			return nullptr;
		return player;
	}
}

#else

#include "devices/media/gst_media.h"
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>
#include "imgui_app_render.h"
#include <algorithm>
#include <cmath>

namespace media
{
	namespace
	{
		class GstPlayer : public Player
		{
		public:
			~GstPlayer() override
			{
				if (_pipe) gst_element_set_state(_pipe, GST_STATE_NULL);
				if (_sink) gst_object_unref(_sink);
				if (_pipe) gst_object_unref(_pipe);
				if (_texture) imgui_app::render::destroy_texture(_texture);
			}
			bool load(const std::string& path, std::string& error)
			{
				if (!gst::available(&error)) return false;
				_pipe = gst_element_factory_make("playbin", nullptr);
				_sink = gst_element_factory_make("appsink", nullptr);
				if (_pipe) gst_object_ref_sink(_pipe);
				if (_sink) gst_object_ref_sink(_sink);
				if (!_pipe || !_sink) { error = "GStreamer playback plugins are missing"; return false; }
				GstCaps* caps = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "RGBA", nullptr);
				g_object_set(_sink, "caps", caps, "sync", TRUE, "max-buffers", 2u, "drop", TRUE, "wait-on-eos", FALSE, nullptr);
				gst_caps_unref(caps);
				gchar* uri = gst_filename_to_uri(path.c_str(), nullptr);
				if (!uri) { error = "Cannot open media file"; return false; }
				g_object_set(_pipe, "uri", uri, "video-sink", _sink, "flags", 0x13u, nullptr);
				g_free(uri);
				g_signal_connect(_pipe, "source-setup", G_CALLBACK(gst::local_source), nullptr);
				if (gst_element_set_state(_pipe, GST_STATE_PAUSED) == GST_STATE_CHANGE_FAILURE)
				{
					error = "Cannot prepare media"; return false;
				}
				return true;
			}
			void play() override
			{
				if (_ended) seek(0);
				_playing = gst_element_set_state(_pipe, GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE;
			}
			void pause() override { _playing = false; gst_element_set_state(_pipe, GST_STATE_PAUSED); }
			bool playing() const override { return _playing && !_ended && _error.empty(); }
			bool ended() const override { return _ended; }
			void seek(double seconds) override
			{
				_seconds = std::max(0.0, std::isfinite(seconds) ? seconds : 0.0);
				_ended = false;
				_pending_seek = !do_seek();
			}
			double time() const override
			{
				gint64 value = 0;
				return gst_element_query_position(_pipe, GST_FORMAT_TIME, &value) && value >= 0 ? (double)value / GST_SECOND : _seconds;
			}
			double duration() const override
			{
				gint64 value = 0;
				return gst_element_query_duration(_pipe, GST_FORMAT_TIME, &value) && value > 0 ? (double)value / GST_SECOND : 0.0;
			}
			void set_volume(double volume) override { g_object_set(_pipe, "volume", std::clamp(volume, 0.0, 1.0), nullptr); }
			void set_loop(bool loop) override { _loop = loop; }
			std::string error() const override { return _error; }
			bool has_video() const override { return _width > 0; }
			int width() const override { return _width; }
			int height() const override { return _height; }
			uint64_t texture() const override { return (uint64_t)_texture; }
			void update() override
			{
				GstBus* bus = gst_element_get_bus(_pipe);
				while (GstMessage* message = gst_bus_pop_filtered(bus, (GstMessageType)(GST_MESSAGE_ERROR | GST_MESSAGE_EOS)))
				{
					if (GST_MESSAGE_TYPE(message) == GST_MESSAGE_ERROR)
					{
						_error = gst::message_error(message);
						pause();
					}
					else if (_loop && _playing) seek(0);
					else _ended = true, _playing = false;
					gst_message_unref(message);
				}
				gst_object_unref(bus);
				if (!_error.empty()) return;
				if (_pending_seek) _pending_seek = !do_seek();
				GstSample* sample = gst_app_sink_try_pull_preroll(GST_APP_SINK(_sink), 0);
				// Display the newest available frame without blocking the interface.
				while (GstSample* next = gst_app_sink_try_pull_sample(GST_APP_SINK(_sink), 0))
				{
					if (sample) gst_sample_unref(sample);
					sample = next;
				}
				if (!sample) return;
				GstVideoInfo info;
				GstVideoFrame frame{};
				if (gst_video_info_from_caps(&info, gst_sample_get_caps(sample)) &&
					gst_video_frame_map(&frame, &info, gst_sample_get_buffer(sample), GST_MAP_READ))
				{
					const int w = GST_VIDEO_FRAME_WIDTH(&frame), h = GST_VIDEO_FRAME_HEIGHT(&frame);
					if (w > 0 && h > 0 && w <= 8192 && h <= 8192)
					{
						if (w != _width || h != _height)
						{
							if (_texture) imgui_app::render::destroy_texture(_texture);
							_width = w; _height = h;
							_texture = imgui_app::render::create_texture(w, h, imgui_app::render::Format::RGBA, false, true);
						}
						const auto* pixels = static_cast<const uint8_t*>(GST_VIDEO_FRAME_PLANE_DATA(&frame, 0));
						const int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
						if (_texture && stride >= w * 4) imgui_app::render::update_texture(_texture, w, h, imgui_app::render::Format::RGBA, pixels, stride / 4);
					}
					gst_video_frame_unmap(&frame);
				}
				gst_sample_unref(sample);
			}
		private:
			GstElement* _pipe = nullptr;
			GstElement* _sink = nullptr;
			ImTextureID _texture = 0;
			int _width = 0, _height = 0;
			bool _playing = false, _ended = false, _loop = false, _pending_seek = false;
			double _seconds = 0.0;
			std::string _error;
			bool do_seek()
			{
				return gst_element_seek_simple(_pipe, GST_FORMAT_TIME, (GstSeekFlags)(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
					(gint64)(_seconds * GST_SECOND));
			}
		};
	}
	std::unique_ptr<Player> Player::open(const std::string& path, std::string& error)
	{
		if (offline::active()) return offline::open(path, error);
		auto player = std::make_unique<GstPlayer>();
		if (!player->load(path, error)) return nullptr;
		return player;
	}
}
#endif
