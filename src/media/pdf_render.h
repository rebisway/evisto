// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pages of a PDF file as pictures. Windows: the Windows.Data.Pdf component of the system. Other systems: not available yet.

#pragma once
#ifndef _MEDIA_PDF_H
#define _MEDIA_PDF_H

#include <string>

namespace media::pdf
{
	// False where pages cannot be drawn
	bool available();
	// Number of pages of a file (absolute path, UTF-8); 0 with a message when it cannot be read
	int page_count(const std::string& path, std::string& error);
	// Draws a page (from 1) as a PNG file `width` pixels wide
	bool render_page(const std::string& path, int page, int width, const std::string& png, std::string& error);
}

#endif
