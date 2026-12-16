// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Minimal PDF writer: one image per page, each page the size of its image, and over it an unseen text to select, copy and search.
// The images are kept as JPEG (DCTDecode), so the file is written without any other encoding.

#pragma once
#ifndef _PDF_H
#define _PDF_H

#include <cstdint>
#include <string>
#include <vector>

namespace exporter
{
	// A line of text of the picture of a page, in its pixels from the top left corner
	struct PageText
	{
		std::string text;							// UTF-8
		float x = 0.0f, y = 0.0f;					// left end of the baseline
		float size = 0.0f, width = 0.0f;
		float angle = 0.0f;							// radians, clockwise
		std::vector<float> advances;				// width of each character, for a size of 1
	};

	class Pdf
	{
	public:
		// `rgba` rows from the top, 4 bytes a pixel; `quality` 1..100. The page is `width_pt` points wide.
		bool add_page(const uint8_t* rgba, int width, int height, float width_pt, std::vector<PageText> texts = {}, int quality = 90);
		size_t pages() const { return _pages.size(); }
		// Writes the file; `title` goes to the document information
		bool save(const std::string& path, const std::string& title, std::string& error) const;

	private:
		struct Page
		{
			std::vector<uint8_t> jpeg;
			int width = 0, height = 0;
			float width_pt = 0.0f, height_pt = 0.0f;
			std::vector<PageText> texts;
		};
		std::vector<Page> _pages;
	};
}

#endif
