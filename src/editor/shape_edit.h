// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Changes of the free shapes: their points, their contours, the frame that holds them

#pragma once
#include "imgui.h"
#include "view/polygon.h"
#include <vector>

namespace model
{
	class ShapeWidget;
	class Widget;
}

namespace ui
{
	// Gives a free shape its points, in its axes and from `center` (slide), and the frame that holds them
	void fit_points(model::ShapeWidget& shape, const ImVec2& center, const std::vector<ImVec2>& points);
	// Points of a free shape in slide units, in its axes and from its centre
	std::vector<ImVec2> local_points(const model::ShapeWidget& shape);
	// Shapes made of few points: the polygons and the ellipse
	bool can_convert(const model::ShapeWidget& shape);
	// Makes one of them a free shape of the same look
	void to_free_shape(model::ShapeWidget& shape);
	// Contours of a closed shape along the middle of its stroke, in slide units
	view::Contours contours_of(const model::ShapeWidget& shape);
	// Makes it a free shape of these contours
	void set_contours(model::ShapeWidget& shape, const view::Contours& contours);
	// Moves a widget, the ends of a connector included
	void shift_widget(model::Widget& w, float dx, float dy);
}
