// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/wheel.h"
#include <algorithm>
#include <cmath>

namespace view
{
	static constexpr float pi = 3.14159265358979f;
	// Distance between the centres of neighbour slides, relative to the diameter. Above 0.5 + sqrt(2) / 2, the square
	// around a slide (masked outside the disc) never covers the disc of a neighbour.
	static constexpr float spacing = 1.25f;

	Wheel Wheel::compute(const model::Presentation& p)
	{
		Wheel w;
		w.diameter = p.slide_diameter;
		const int n = (int)p.slides.size();
		// the centre keeps room for the title
		const float min_radius = p.slide_diameter * 1.3f;
		if (p.wheel_radius > 0.0f)
			w.radius = p.wheel_radius;
		else
			// chord between neighbours: 2 R sin(pi / n)
			w.radius = n >= 2 ? std::max(min_radius, p.slide_diameter * spacing / (2.0f * std::sin(pi / n))) : min_radius;

		w.bounds_min = ImVec2(-w.radius * 0.5f, -w.radius * 0.5f);
		w.bounds_max = ImVec2(w.radius * 0.5f, w.radius * 0.5f);
		for (int i = 0; i < n; i++)
		{
			// angle from the top, clockwise (screen y goes down)
			const float a = 2.0f * pi * i / n;
			w.centers.push_back(ImVec2(w.radius * std::sin(a), -w.radius * std::cos(a)));
			const ImVec2 lo = w.slide_min(i), hi = w.slide_max(i);
			w.bounds_min = ImVec2(std::min(w.bounds_min.x, lo.x), std::min(w.bounds_min.y, lo.y));
			w.bounds_max = ImVec2(std::max(w.bounds_max.x, hi.x), std::max(w.bounds_max.y, hi.y));
		}
		return w;
	}

	int Wheel::slide_at(const ImVec2& p) const
	{
		const float r2 = diameter * diameter * 0.25f;
		for (int i = 0; i < (int)centers.size(); i++)
		{
			const float dx = p.x - centers[i].x, dy = p.y - centers[i].y;
			if (dx * dx + dy * dy <= r2)
				return i;
		}
		return -1;
	}

	int Wheel::widget_at(const model::Presentation& p, int slide, const ImVec2& world) const
	{
		const auto& widgets = p.slides[slide].widgets;
		for (int i = (int)widgets.size() - 1; i >= 0; i--)
		{
			const ImVec2 lo = widget_min(slide, widgets[i]->frame), hi = widget_max(slide, widgets[i]->frame);
			if (world.x >= lo.x && world.x <= hi.x && world.y >= lo.y && world.y <= hi.y)
				return i;
		}
		return -1;
	}
}
