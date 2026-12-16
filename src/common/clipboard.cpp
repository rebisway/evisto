// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/clipboard.h"
#include <cstring>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#endif

namespace clipboard
{
#ifdef _WIN32
	static bool put(UINT format, const void* data, size_t size)
	{
		HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
		if (!memory)
			return false;
		std::memcpy(GlobalLock(memory), data, size);
		GlobalUnlock(memory);
		if (SetClipboardData(format, memory))
			return true;										// it belongs to the system now
		GlobalFree(memory);
		return false;
	}

	bool set_picture(const std::vector<uint8_t>& rgba, int width, int height, const std::string& png)
	{
		// a bitmap, which every program reads: 24 bits, the last row first, the rows aligned on 4 bytes
		const size_t stride = ((size_t)width * 3 + 3) / 4 * 4;
		std::vector<uint8_t> bitmap(sizeof(BITMAPINFOHEADER) + stride * height);
		BITMAPINFOHEADER header = {};
		header.biSize = sizeof(header);
		header.biWidth = width, header.biHeight = height;
		header.biPlanes = 1, header.biBitCount = 24;
		header.biCompression = BI_RGB;
		header.biSizeImage = (DWORD)(stride * height);
		std::memcpy(bitmap.data(), &header, sizeof(header));
		for (int y = 0; y < height; y++)
		{
			const uint8_t* from = rgba.data() + (size_t)y * width * 4;
			uint8_t* to = bitmap.data() + sizeof(header) + stride * (height - 1 - y);
			for (int x = 0; x < width; x++, from += 4, to += 3)
				to[0] = from[2], to[1] = from[1], to[2] = from[0];
		}
		// the clipboard needs an owner to be filled
		if (!OpenClipboard(GetActiveWindow()))
			return false;
		EmptyClipboard();
		const bool ok = put(CF_DIB, bitmap.data(), bitmap.size());
		put(RegisterClipboardFormatW(L"PNG"), png.data(), png.size());
		CloseClipboard();
		return ok;
	}
#elif defined(__APPLE__)
	bool set_picture(const std::vector<uint8_t>&, int, int, const std::string& png)
	{
		std::error_code ec;
		const std::filesystem::path file = std::filesystem::temp_directory_path(ec) / "evisto-clipboard.png";
		std::ofstream(file, std::ios::binary) << png;
		const std::string command = "osascript -e 'set the clipboard to (read (POSIX file \"" + file.string() + "\") as «class PNGf»)' >/dev/null 2>&1";
		const bool ok = std::system(command.c_str()) == 0;
		std::filesystem::remove(file, ec);
		return ok;
	}
#else
	bool set_picture(const std::vector<uint8_t>&, int, int, const std::string& png)
	{
		// the tools of Wayland, then of X11, which stay in charge of the clipboard
		void (*former)(int) = std::signal(SIGPIPE, SIG_IGN);		// a tool that is not there must not end Evisto
		bool ok = false;
		for (const char* tool : { "wl-copy --type image/png 2>/dev/null", "xclip -selection clipboard -t image/png >/dev/null 2>&1" })
			if (FILE* pipe = popen(tool, "w"))
			{
				const bool written = std::fwrite(png.data(), 1, png.size(), pipe) == png.size();
				ok = pclose(pipe) == 0 && written;
				if (ok)
					break;
			}
		std::signal(SIGPIPE, former);
		return ok;
	}
#endif
}
