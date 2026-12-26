// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Tables and charts of the data widgets, drawn straight into the slide: sharp at any zoom, and the same in the PDF export

#pragma once
#ifndef _DATA_VIEW_H
#define _DATA_VIEW_H

#include "imgui.h"
#include "model/widget.h"
#include "data/table.h"

namespace model
{
	class DataWidget;
}

namespace view
{
	// Colour of the n-th series, 0xRRGGBBAA
	uint32_t series_color(size_t n);
	// Draws the widget in the rectangle a b of the screen; `scale` = pixels per slide unit, `ink` = colour of the text
	void draw_data(ImDrawList* dl, ImFont* font, const model::DataWidget& w, const data::Table& t, const ImVec2& a, const ImVec2& b, float scale,
		ImU32 ink, bool light);
}

#endif
