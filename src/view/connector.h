// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Connectors: lines whose ends follow the widgets of their slide

#pragma once
#ifndef _CONNECTOR_H
#define _CONNECTOR_H

#include "model/presentation.h"
#include "model/widgets/content.h"
#include <imgui.h>

namespace view
{
	// Where the border of a widget is met by a half line from its centre (slide units): the outline of a closed shape, else the frame
	ImVec2 border_point(const model::Widget& widget, const ImVec2& direction);
	ImVec2 side_direction(model::ShapeWidget::Side side, float angle = 0.0f);

	// Gives the connectors of a slide their path and their frame. An end whose widget is gone stays where it was.
	void route_connectors(model::Slide& slide);
}

#endif
