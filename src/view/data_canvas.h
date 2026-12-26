// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the drawings of the data widgets share: text, colours, graduations, legend (data_view.cpp and data_charts.cpp only)

#pragma once
#ifndef _DATA_CANVAS_H
#define _DATA_CANVAS_H

#include "view/data_view.h"
#include "view/renderer.h"
#include "data/table.h"
#include "model/widgets/data.h"

namespace model
{
	class DataWidget;
}
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <functional>

namespace view
{
	enum class Anchor { Left, Center, Right };

	// What every part of the drawing needs: the list, the font at the size of the widget, the colours
	struct Canvas
	{
		ImDrawList* dl;
		ImFont* font;
		float px;									// size of the text in pixels
		ImU32 ink;
		bool light;

		ImU32 faded(float alpha) const { return (ink & ~IM_COL32_A_MASK) | (ImU32)((float)(ink >> IM_COL32_A_SHIFT) * alpha) << IM_COL32_A_SHIFT; }
		// Measured at a fixed size: what depends on it does not move with the zoom
		float width(const std::string& s, float size = 1.0f) const { return font->CalcTextSizeA(64.0f, FLT_MAX, 0.0f, s.c_str()).x * px * size / 64.0f; }
		// The text ends with "..." when it is wider than `room`
		void text(const std::string& s, ImVec2 p, Anchor anchor, ImU32 color, float room = FLT_MAX, float size = 1.0f) const
		{
			if (px * size < 3.0f || s.empty())			// too small to be read
				return;
			std::string cut = s;
			float w = width(cut, size);
			if (w > room)
			{
				const float dots = width("...", size);
				if (dots > room)
					return;
				while (!cut.empty() && w + dots > room)
				{
					// whole UTF-8 characters, several at a time while the text is far too long
					const size_t drop = std::max<size_t>(1, (size_t)((w + dots - room) / std::max(w, 1.0f) * (float)cut.size() * 0.8f));
					size_t end = cut.size() - std::min(drop, cut.size());
					while (end > 0 && ((unsigned char)cut[end] & 0xC0) == 0x80)
						end--;
					cut.resize(end);
					w = width(cut, size);
				}
				cut += "...";
				w += dots;
			}
			if (anchor != Anchor::Left)
				p.x -= anchor == Anchor::Center ? w * 0.5f : w;
			draw_text(dl, font, px * size, p, color, cut.c_str(), cut.c_str() + cut.size(), ImVec4(p.x, -FLT_MAX, p.x + w + px, FLT_MAX));
		}
		ImU32 series(const model::DataWidget& w, size_t n) const { return shade(n < w.y.size() && (w.y[n].color & 0xFF) ? w.y[n].color : series_color(n)); }
		// The palette is made for a dark slide: darker on a light one
		ImU32 shade(uint32_t c) const
		{
			const float k = light ? 0.82f : 1.0f;
			return IM_COL32((int)((c >> 24 & 0xFF) * k), (int)((c >> 16 & 0xFF) * k), (int)((c >> 8 & 0xFF) * k), c & 0xFF);
		}
	};

	// Graduations of an axis
	struct Scale
	{
		double lo = 0.0, hi = 1.0, step = 1.0;
		bool date = false;
		int decimals = 0;
		std::vector<double> ticks;
		float at(double v, float from, float to) const { return from + (float)((v - lo) / (hi - lo)) * (to - from); }
	};

	inline std::string one_line(std::string s)
	{
		std::replace(s.begin(), s.end(), '\n', ' ');
		return s;
	}

	// About `count` graduations, at multiples of 1, 2 or 5; `round` extends the range to whole steps
	void graduate(Scale& s, int count, bool round);
	// Names with their colours on as many lines as needed, from `a`; returns the ordinate under them
	struct Entry { std::string name; ImU32 color; };
	float draw_legend(const Canvas& c, const std::vector<Entry>& entries, const ImVec2& a, const ImVec2& b);
	// The views of data_charts.cpp, in the rectangle left by the title
	void draw_other_chart(const Canvas& c, const model::DataWidget& w, const data::Table& t, const ImVec2& a, const ImVec2& b);
}

#endif
