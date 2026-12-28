// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "imgui.h"
#include <string>

namespace view
{
	// A line icon drawn in a square of side `size` around `c`: add, group, edit, delete, flag, filter, settings
	void draw_icon(ImDrawList* dl, const std::string& name, const ImVec2& c, float size, ImU32 color);
}
