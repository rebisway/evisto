// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Minimal PDF writer: one image per page, each page the size of its image. The images are kept as JPEG
// (DCTDecode), so the file is written without any other encoding.

#pragma once
#ifndef _PDF_H
#define _PDF_H

#include <cstdint>
#include <string>
#include <vector>

namespace exporter
{
	class Pdf
	{
	public:
		// `rgba` rows from the top, 4 bytes a pixel; `quality` 1..100. The page is `width_pt` points wide.
		bool add_page(const uint8_t* rgba, int width, int height, float width_pt, int quality = 90);
		size_t pages() const { return _pages.size(); }
		// Writes the file; `title` goes to the document information
		bool save(const std::string& path, const std::string& title, std::string& error) const;

	private:
		struct Page
		{
			std::vector<uint8_t> jpeg;
			int width = 0, height = 0;
			float width_pt = 0.0f, height_pt = 0.0f;
		};
		std::vector<Page> _pages;
	};
}

#endif
