// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Fields used by several panels of properties (defined in app_editor.cpp). Each returns true when its value has changed.

#pragma once
#ifndef _FIELDS_H
#define _FIELDS_H

#include "imgui.h"
#include <cstdint>

namespace ui
{
	// Colour picker on a 0xRRGGBBAA value
	bool color_edit(const char* id, uint32_t& rgba, ImGuiColorEditFlags flags = 0);
	// Rows of a form: a box for an optional background, then its colour; alpha 0 = none
	bool background_rows(uint32_t& color);
	// Number field on a float
	bool number(const char* id, float& value, float speed, double lo, double hi, const char* format = "%.0f", const char* unit = nullptr);
}

#endif
