// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Cameras of Windows, by Media Foundation

#include "devices/media/camera_device.h"
#include <cmath>
#include <cstdio>
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mferror.h>
#include <mfreadwrite.h>
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")

namespace media
{
	template <typename T> static void release(T*& p)
	{
		if (p)
			p->Release(), p = nullptr;
	}

	static std::string code_text(const char* what, HRESULT hr)
	{
		char b[160];
		snprintf(b, sizeof(b), "%s (0x%08lX)", what, (unsigned long)hr);
		return b;
	}

	static const char* error_key(HRESULT hr)
	{
		switch (hr)
		{
		case E_ACCESSDENIED: return "CAMERA_DENIED";
		case MF_E_HW_MFT_FAILED_START_STREAMING:
		case MF_E_VIDEO_RECORDING_DEVICE_PREEMPTED:
		case HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION):
		case HRESULT_FROM_WIN32(ERROR_BUSY): return "CAMERA_BUSY";
		case MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED: return "CAMERA_NONE";
		default: return "CAMERA_FAILED";
		}
	}

	// COM and Media Foundation for a thread
	struct Session
	{
		HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED), mf = MFStartup(MF_VERSION);
		~Session()
		{
			if (SUCCEEDED(mf))
				MFShutdown();
			if (SUCCEEDED(com))
				CoUninitialize();
		}
	};

	static std::vector<IMFActivate*> devices()
	{
		std::vector<IMFActivate*> out;
		IMFAttributes* a = nullptr;
		IMFActivate** found = nullptr;
		UINT32 n = 0;
		if (SUCCEEDED(MFCreateAttributes(&a, 1)) && SUCCEEDED(a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID))
			&& SUCCEEDED(MFEnumDeviceSources(a, &found, &n)))
			out.assign(found, found + n);
		CoTaskMemFree(found);
		release(a);
		return out;
	}

	static std::string name_of(IMFActivate* d)
	{
		wchar_t* w = nullptr;
		UINT32 n = 0;
		if (FAILED(d->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &w, &n)))
			return "";
		std::string out(WideCharToMultiByte(CP_UTF8, 0, w, (int)n, nullptr, 0, nullptr, nullptr), '\0');
		WideCharToMultiByte(CP_UTF8, 0, w, (int)n, out.data(), (int)out.size(), nullptr, nullptr);
		CoTaskMemFree(w);
		return out;
	}

	// Among the modes of the camera, the nearest to 1280 x 720 that moves smoothly
	static HRESULT choose_mode(IMFSourceReader* reader)
	{
		const DWORD stream = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
		IMFMediaType* best = nullptr, *type = nullptr;
		double least = 1e300;
		for (DWORD i = 0; SUCCEEDED(reader->GetNativeMediaType(stream, i, &type)); i++)
		{
			UINT32 w = 0, h = 0, num = 0, den = 1;
			MFGetAttributeSize(type, MF_MT_FRAME_SIZE, &w, &h);
			MFGetAttributeRatio(type, MF_MT_FRAME_RATE, &num, &den);
			const double fps = den ? (double)num / den : 0.0;
			const double cost = std::fabs((double)w * h - 1280.0 * 720.0) / 1e4 + (fps < 24.0 ? (24.0 - fps) * 50.0 : 0.0);
			if (w && h && cost < least)
			{
				release(best);
				best = type, least = cost;
			}
			else
				release(type);
			type = nullptr;
		}
		const HRESULT hr = best ? reader->SetCurrentMediaType(stream, nullptr, best) : E_FAIL;
		release(best);
		return hr;
	}

	void run_device(Camera::State& s)
	{
		Session session;
		const DWORD stream = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
		std::vector<IMFActivate*> found = devices();
		IMFActivate* device = nullptr;
		for (IMFActivate* d : found)
			if (!device && (s.name.empty() || name_of(d) == s.name))
				device = d;
		if (!device)
		{
			for (IMFActivate* d : found)
				d->Release();
			return s.fail("CAMERA_NONE", "not found");
		}
		IMFMediaSource* source = nullptr;
		IMFSourceReader* reader = nullptr;
		IMFAttributes* options = nullptr;
		IMFMediaType* type = nullptr;
		HRESULT hr = device->ActivateObject(IID_PPV_ARGS(&source));
		if (SUCCEEDED(hr))
			hr = MFCreateAttributes(&options, 1);
		if (SUCCEEDED(hr))
			hr = options->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);	// decodes and converts to RGB
		if (SUCCEEDED(hr))
			hr = MFCreateSourceReaderFromMediaSource(source, options, &reader);
		if (SUCCEEDED(hr))
			hr = choose_mode(reader);
		if (SUCCEEDED(hr))
			hr = MFCreateMediaType(&type);
		if (SUCCEEDED(hr))
		{
			type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
			type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
			hr = reader->SetCurrentMediaType(stream, nullptr, type);
		}
		release(type);

		UINT32 w = 0, h = 0;
		LONG stride = 0;
		auto read_type = [&] {
			IMFMediaType* t = nullptr;
			HRESULT r = reader->GetCurrentMediaType(stream, &t);
			if (SUCCEEDED(r))
				r = MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h);
			UINT32 v = 0;
			if (SUCCEEDED(r) && SUCCEEDED(t->GetUINT32(MF_MT_DEFAULT_STRIDE, &v)))
				stride = (LONG)v;
			else if (SUCCEEDED(r))
				r = MFGetStrideForBitmapInfoHeader(MFVideoFormat_RGB32.Data1, w, &stride);
			release(t);
			return r;
		};
		if (SUCCEEDED(hr))
			hr = read_type();
		if (SUCCEEDED(hr))
			Logger::log("Camera: " + name_of(device) + ", " + std::to_string(w) + " x " + std::to_string(h));
		while (SUCCEEDED(hr) && !s.quit)
		{
			IMFSample* sample = nullptr;
			DWORD flags = 0;
			hr = reader->ReadSample(stream, 0, nullptr, &flags, nullptr, &sample);
			if (SUCCEEDED(hr) && (flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR)))
				hr = MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED;
			if (SUCCEEDED(hr) && (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED))
				hr = read_type();
			IMFMediaBuffer* buffer = nullptr;
			if (SUCCEEDED(hr) && sample && SUCCEEDED(sample->ConvertToContiguousBuffer(&buffer)))
			{
				BYTE* data = nullptr;
				DWORD size = 0;
				if (SUCCEEDED(buffer->Lock(&data, nullptr, &size)))
				{
					const size_t row = (size_t)std::abs(stride);
					if (row >= (size_t)w * 4 && size >= row * h)
						s.give(stride < 0 ? data + row * (h - 1) : data, stride, (int)w, (int)h);
					buffer->Unlock();
				}
			}
			release(buffer);
			release(sample);
		}
		if (FAILED(hr) && !s.quit)
			s.fail(error_key(hr), code_text("no picture", hr));
		release(reader);
		release(options);
		if (source)
			source->Shutdown();
		release(source);
		device->ShutdownObject();
		for (IMFActivate* d : found)
			d->Release();
	}

	std::vector<std::string> device_names()
	{
		Session session;
		std::vector<std::string> out;
		for (IMFActivate* d : devices())
		{
			out.push_back(name_of(d));
			d->Release();
		}
		return out;
	}
}
