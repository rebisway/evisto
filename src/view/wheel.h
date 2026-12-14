// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Place of the slides on the wheel, in world units. The wheel is centred on (0, 0), y goes down. Each slide is a disc
// whose centre lies on the circle of the wheel: slide 1 at the top, the next ones clockwise.

#pragma once
#ifndef _WHEEL_H
#define _WHEEL_H

#include "imgui.h"
#include "model/presentation.h"
#include <vector>

namespace view
{
	struct Wheel
	{
		float radius = 0.0f;						// from the centre of the wheel to the centre of a slide
		float diameter = 0.0f;						// of a slide
		std::vector<ImVec2> centers;				// centre of each slide
		ImVec2 bounds_min{ 0.0f, 0.0f }, bounds_max{ 0.0f, 0.0f };	// the whole wheel

		static Wheel compute(const model::Presentation& p);

		// Square around a slide: the frame of reference of its widgets
		ImVec2 slide_min(int i) const { return ImVec2(centers[i].x - diameter * 0.5f, centers[i].y - diameter * 0.5f); }
		ImVec2 slide_max(int i) const { return ImVec2(centers[i].x + diameter * 0.5f, centers[i].y + diameter * 0.5f); }
		// World rectangle of a widget frame
		ImVec2 widget_min(int slide, const model::Rect& r) const { const ImVec2 o = slide_min(slide); return ImVec2(o.x + r.x, o.y + r.y); }
		ImVec2 widget_max(int slide, const model::Rect& r) const { const ImVec2 o = slide_min(slide); return ImVec2(o.x + r.x + r.w, o.y + r.y + r.h); }
		// Slide whose disc holds a world point, -1 if none
		int slide_at(const ImVec2& world) const;
		// Widget of a slide whose frame holds a world point, the last drawn (the top one) first; -1 if none
		int widget_at(const model::Presentation& p, int slide, const ImVec2& world) const;
	};
}

#endif
