// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A presentation is a folder: presentation.json (title, slides, widgets) and assets/ (images and other files,
// referenced by paths relative to the folder, so the folder can be moved or copied).

#pragma once
#ifndef _PRESENTATION_H
#define _PRESENTATION_H

#include "model/widget.h"
#include <memory>
#include <string>
#include <vector>

namespace model
{
	struct Slide
	{
		std::string title;
		std::string notes;							// speaker notes, shown on the presenter screen only
		std::vector<std::unique_ptr<Widget>> widgets;	// in navigation order

		Slide() = default;
		Slide(Slide&&) = default;
		Slide& operator=(Slide&&) = default;
		Slide clone() const;
	};

	class Presentation
	{
	public:
		static constexpr const char* file_name = "presentation.json";
		static constexpr const char* assets_folder = "assets";
		static constexpr int format_version = 1;

		std::string title;
		std::string language = "fr";				// of the texts, for spelling and grammar: "fr", "en_US"...
		// A slide is a disc; widgets are placed in the square around it (slide units, origin at its top left corner)
		float slide_diameter = 1200.0f;
		float wheel_radius = 0.0f;					// distance from the centre of the wheel to the centre of a slide; 0 = automatic
		uint32_t slide_color = 0x2A2E38FF;			// background of the slides, 0xRRGGBBAA
		uint32_t title_color = 0xEBEBF0FF;			// title of the presentation, at the centre of the wheel
		float slide_border = 8.0f;					// width of the circle drawn around each slide, slide units; 0 = none
		uint32_t slide_border_color = 0x000000FF;
		float ring = 28.0f;							// width of the circle linking the slides through their centres; 0 = none
		uint32_t ring_color = 0x454B5AFF;
		std::vector<Slide> slides;

		// Folder of the presentation; empty while it was never saved
		const std::string& folder() const { return _folder; }
		// Absolute path of a file referenced relative to the folder
		std::string path_of(const std::string& relative) const;

		// Reads <folder>/presentation.json; on failure the presentation is left unchanged and `error` says why
		bool load(const std::string& folder, std::string& error);
		// Writes <folder>/presentation.json and creates assets/; the folder becomes the folder of the presentation
		bool save(const std::string& folder, std::string& error);

		json::Value to_json() const;
		// Replaces the content (not the folder) by the one of a JSON object written by to_json
		void read(const json::Value& root);
		// Copies a file into assets/ under a free name; returns its path relative to the folder, empty on failure
		std::string import_asset(const std::string& source, std::string& error);

	private:
		std::string _folder;
	};
}

#endif
