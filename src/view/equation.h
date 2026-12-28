// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Formulas written as in LaTeX: fractions, roots, exponents, indices, Greek letters and common signs

#pragma once
#include "imgui.h"
#include <string>
#include <vector>

namespace view
{
	// Draws `source` centred in the rectangle, at most `size` pixels high for a letter, smaller when it does not fit
	void draw_equation(ImDrawList* dl, const std::string& source, ImVec2 a, ImVec2 b, float size, ImU32 color);
	// ImGuiMdConfig::MathCallback: the formulas written in a line of Markdown
	float markdown_math(const char* tex, const char* tex_end, float size, ImU32 color, ImDrawList* dl, ImVec2 pos, float* up, float* down, void* user);
	// Room taken by `source` drawn with letters of `size` pixels
	ImVec2 equation_size(const std::string& source, float size);

	// A Markdown text cut at its display formulas: `$$ x^2 $$` on a line, or lines between two `$$`
	struct TextPart
	{
		bool formula;
		std::string text;
	};
	std::vector<TextPart> split_formulas(const std::string& markdown);
}
