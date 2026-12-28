// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "export/printer.h"
#include <algorithm>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#endif

namespace exporter
{
#ifdef _WIN32
	// the choice of the dialog: printer and its settings
	static HGLOBAL g_mode = nullptr, g_names = nullptr;

	// Runs the print dialog, or reads the default printer with PD_RETURNDEFAULT
	static HDC dialog(DWORD flags)
	{
		PRINTDLGW pd{};
		pd.lStructSize = sizeof pd;
		pd.hwndOwner = GetActiveWindow();
		pd.hDevMode = g_mode, pd.hDevNames = g_names;
		pd.Flags = flags;
		if (!PrintDlgW(&pd))
			return nullptr;
		g_mode = pd.hDevMode, g_names = pd.hDevNames;
		return pd.hDC;
	}

	void PrintJob::setup()
	{
		if (HDC dc = dialog(PD_RETURNDC | PD_NOPAGENUMS | PD_NOSELECTION))
			DeleteDC(dc);
	}

	bool PrintJob::open(const std::string& title)
	{
		if (!g_names)
		{
			// the default printer, its sheets turned to the shape of the slides
			PRINTDLGW pd{};
			pd.lStructSize = sizeof pd;
			pd.Flags = PD_RETURNDEFAULT;
			if (!PrintDlgW(&pd))
				return false;
			g_mode = pd.hDevMode, g_names = pd.hDevNames;
			if (auto* mode = static_cast<DEVMODEW*>(GlobalLock(g_mode)))
			{
				mode->dmFields |= DM_ORIENTATION;
				mode->dmOrientation = DMORIENT_LANDSCAPE;
				GlobalUnlock(g_mode);
			}
		}
		const auto* names = static_cast<const DEVNAMES*>(GlobalLock(g_names));
		const auto* mode = static_cast<const DEVMODEW*>(GlobalLock(g_mode));
		if (names)
		{
			const auto* base = reinterpret_cast<const wchar_t*>(names);
			_dc = CreateDCW(base + names->wDriverOffset, base + names->wDeviceOffset, nullptr, mode);
		}
		GlobalUnlock(g_mode);
		GlobalUnlock(g_names);
		if (!_dc)
			return false;
		std::wstring name(MultiByteToWideChar(CP_UTF8, 0, title.c_str(), -1, nullptr, 0), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, title.c_str(), -1, name.data(), (int)name.size());
		DOCINFOW doc{ sizeof doc, name.c_str() };
		if (StartDocW((HDC)_dc, &doc) <= 0)
		{
			DeleteDC((HDC)_dc);
			_dc = nullptr;
		}
		return _dc != nullptr;
	}

	bool PrintJob::page(const uint8_t* rgba, int width, int height)
	{
		if (!_dc || StartPage((HDC)_dc) <= 0)
			return !(_failed = true);
		std::vector<uint8_t> bgra(rgba, rgba + (size_t)width * height * 4);
		for (size_t i = 0; i < bgra.size(); i += 4)
			std::swap(bgra[i], bgra[i + 2]);
		BITMAPINFO info{};
		info.bmiHeader = { sizeof info.bmiHeader, width, -height, 1, 32, BI_RGB };
		// as large as the sheet allows, centred
		const int sheet_w = GetDeviceCaps((HDC)_dc, HORZRES), sheet_h = GetDeviceCaps((HDC)_dc, VERTRES);
		const double fit = std::min((double)sheet_w / width, (double)sheet_h / height);
		const int w = (int)(width * fit), h = (int)(height * fit);
		SetStretchBltMode((HDC)_dc, HALFTONE);
		if (StretchDIBits((HDC)_dc, (sheet_w - w) / 2, (sheet_h - h) / 2, w, h, 0, 0, width, height, bgra.data(), &info, DIB_RGB_COLORS, SRCCOPY) <= 0
			|| EndPage((HDC)_dc) <= 0)
			_failed = true;
		return !_failed;
	}

	bool PrintJob::close()
	{
		if (!_dc)
			return false;
		const bool sent = EndDoc((HDC)_dc) > 0;
		DeleteDC((HDC)_dc);
		_dc = nullptr;
		return sent && !_failed;
	}

	PrintJob::~PrintJob()
	{
		if (_dc)
		{
			AbortDoc((HDC)_dc);
			DeleteDC((HDC)_dc);
		}
	}
#else
	void PrintJob::setup() {}
	bool PrintJob::open(const std::string&) { return false; }
	bool PrintJob::page(const uint8_t*, int, int) { return false; }
	bool PrintJob::close() { return false; }
	PrintJob::~PrintJob() = default;
#endif
}
