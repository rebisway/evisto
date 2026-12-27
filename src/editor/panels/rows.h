// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Rows of the property panels

#pragma once
#include "model/presentation.h"
#include "imgui.h"
#include <cstdint>
#include <string>

namespace ui
{
	class PanelHost;

	float label_column();
	// The label of a row, translated, with its tooltip
	void label_row(const char* key);
	// Colour picker on a 0xRRGGBBAA value; like the fields below, true when the value has changed
	bool color_edit(const char* id, uint32_t& rgba, ImGuiColorEditFlags flags = 0);
	// Rows of a form: a box for an optional background, then its colour; alpha 0 = none
	bool background_rows(uint32_t& color);
	// A multiline field on a std::string, which grows with its text
	bool multiline_field(const char* id, std::string& text, const ImVec2& size);
	// Number field on a float
	bool number(const char* id, float& value, float speed, double lo, double hi, const char* format = "%.0f", const char* unit = nullptr);
	// Read-only path with a browse button at the right edge of its row
	bool path_button(const char* id, const std::string& path);
	// Combo of the transitions; `with_default` offers "as the slide / presentation" first
	bool transition_combo(const char* id, model::Transition& t, bool with_default);
	// Row which makes `file` the picture of a generative widget, when some have a name; true when it changed
	bool generated_row(PanelHost& host, std::string& file);
}
