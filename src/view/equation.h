// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Formulas written as in LaTeX: fractions, roots, exponents, indices, Greek letters and common signs

#pragma once
#include "imgui.h"
#include <string>

namespace view
{
	// Draws `source` centred in the rectangle, at most `size` pixels high for a letter, smaller when it does not fit
	void draw_equation(ImDrawList* dl, const std::string& source, ImVec2 a, ImVec2 b, float size, ImU32 color);
}
