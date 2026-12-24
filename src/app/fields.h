// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Fields used by several panels of properties (defined in app_editor.cpp). Each returns true when its value has changed.

#pragma once
#ifndef _FIELDS_H
#define _FIELDS_H

#include "imgui.h"
#include <cstdint>
#include <string>

namespace model { class Fields; }

namespace ui
{
	// Colour picker on a 0xRRGGBBAA value
	bool color_edit(const char* id, uint32_t& rgba, ImGuiColorEditFlags flags = 0);
	// Rows of a form: a box for an optional background, then its colour; alpha 0 = none
	bool background_rows(uint32_t& color);
	// Width of the labels of the panels, which follows the size of the text
	float label_column();
	// Row of a form named by a key of the language file. Over the label, the text of the key followed by _TIP; without one, the
	// label itself when the column cuts it
	void label_row(const char* key);
	// Channel picker, with constants displayed separately from the other channels.
	bool channel_picker(const model::Fields& fields, std::string& channel);
	// Read-only path with a browse button at the right edge of its row.
	bool path_button(const char* id, const std::string& path);
	// A multiline field on a std::string, which grows with its text
	bool multiline_field(const char* id, std::string& text, const ImVec2& size);
	// Number field on a float
	bool number(const char* id, float& value, float speed, double lo, double hi, const char* format = "%.0f", const char* unit = nullptr);
}

#endif
