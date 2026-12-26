// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Outlines of the shape library, and the strokes that follow them

#pragma once
#ifndef _SHAPES_H
#define _SHAPES_H

#include "model/widget.h"
#include "model/widgets/content.h"
#include <imgui.h>
#include <vector>

namespace view
{
	struct Outline
	{
		std::vector<ImVec2> points;
		bool closed = true;						// closed outlines are filled, clockwise on the screen
	};

	// Outlines of a shape filling the rectangle a b; `scale` converts the slide units of its radius. The first one is the
	// contour, the others are lines inside it. Empty for the lines, the arrows and the free shapes.
	std::vector<Outline> shape_outlines(const model::ShapeWidget& shape, const ImVec2& a, const ImVec2& b, float scale);

	// Rectangle for the text of a shape, as fractions of its frame: left, top, right, bottom
	ImVec4 shape_text_box(const model::ShapeWidget& shape);

	// Any simple polygon, whatever its direction. `smooth_edge` = antialiased, useless under a stroke: it moves the points by
	// half a pixel, which opens thin gaps at the sharp corners
	void fill_path(ImDrawList* dl, std::vector<ImVec2> points, ImU32 color, bool smooth_edge);

	// Stroke with round joins at the corners: the mitre of a sharp one would stick out
	void stroke_path(ImDrawList* dl, const std::vector<ImVec2>& points, bool closed, ImU32 color, float width,
		model::ShapeWidget::Dash dash = model::ShapeWidget::Dash::Solid);

	// Open path with the heads of the shape at its ends, which the stroke does not go beyond
	void stroke_with_heads(ImDrawList* dl, std::vector<ImVec2> points, const model::ShapeWidget& shape, ImU32 color, float width);
	// Widest of the two heads for a stroke of this width; 0 without head
	float head_width(const model::ShapeWidget& shape, float width);
}

#endif
