// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "media/player.h"
#include "media/offline.h"

#ifdef _WIN32
#include <windows.h>
#include <mfapi.h>
#include <mfmediaengine.h>
#include <dxgiformat.h>
#include <wincodec.h>
#include <GL/gl.h>
#include <algorithm>
#include <atomic>
#include <cmath>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "windowscodecs.lib")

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
		// into an OpenGL texture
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
					glDeleteTextures(1, &_texture);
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
			unsigned texture() const override { return _has_frame ? _texture : 0; }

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
				glBindTexture(GL_TEXTURE_2D, _texture);
				glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
				glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)(stride / 4));
				glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, GL_BGRA, GL_UNSIGNED_BYTE, data);
				glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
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
				glGenTextures(1, &_texture);
				glBindTexture(GL_TEXTURE_2D, _texture);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);	// the alpha of the frames is not meaningful
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
				_width = (int)w, _height = (int)h;
				return true;
			}

			IMFMediaEngine* _engine = nullptr;
			Notify* _notify = nullptr;
			IWICImagingFactory* _wic = nullptr;
			IWICBitmap* _bitmap = nullptr;
			GLuint _texture = 0;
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

namespace media
{
	std::unique_ptr<Player> Player::open(const std::string&, std::string& error)
	{
		error = "video and sound are not available on this system yet";
		return nullptr;
	}
}

#endif
