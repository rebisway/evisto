// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The icons of flat buttons, drawn with lines so that they stay sharp at any size.

#include "view/control_icons.h"
#include <cmath>

namespace view
{
	void draw_icon(ImDrawList* dl, const std::string& name, const ImVec2& c, float size, ImU32 color)
	{
		const float h = size * 0.5f, t = std::max(1.0f, size * 0.1f);
		auto at = [&](float x, float y) { return ImVec2(c.x + x * h, c.y + y * h); };
		auto line = [&](float x0, float y0, float x1, float y1) { dl->AddLine(at(x0, y0), at(x1, y1), color, t); };
		auto path = [&](std::initializer_list<ImVec2> points, bool closed) {
			for (const ImVec2& p : points)
				dl->PathLineTo(at(p.x, p.y));
			dl->PathStroke(color, closed ? ImDrawFlags_Closed : ImDrawFlags_None, t);
		};
		if (name == "add")
			line(-0.8f, 0, 0.8f, 0), line(0, -0.8f, 0, 0.8f);
		else if (name == "group")
		{
			path({ { -0.9f, -0.6f }, { -0.3f, -0.6f }, { -0.05f, -0.3f }, { 0.9f, -0.3f }, { 0.9f, 0.7f }, { -0.9f, 0.7f } }, true);
			line(-0.3f, 0.2f, 0.3f, 0.2f), line(0, -0.1f, 0, 0.5f);
		}
		else if (name == "edit")
			path({ { -0.8f, 0.8f }, { -0.65f, 0.3f }, { 0.45f, -0.8f }, { 0.8f, -0.45f }, { -0.3f, 0.65f } }, true), line(0.2f, -0.55f, 0.55f, -0.2f);
		else if (name == "delete")
		{
			line(-0.85f, -0.55f, 0.85f, -0.55f);
			path({ { -0.3f, -0.55f }, { -0.3f, -0.85f }, { 0.3f, -0.85f }, { 0.3f, -0.55f } }, false);
			path({ { -0.65f, -0.55f }, { -0.5f, 0.85f }, { 0.5f, 0.85f }, { 0.65f, -0.55f } }, false);
			line(-0.18f, -0.2f, -0.14f, 0.5f), line(0.18f, -0.2f, 0.14f, 0.5f);
		}
		else if (name == "flag")
			line(-0.6f, -0.85f, -0.6f, 0.85f), path({ { -0.6f, -0.75f }, { 0.75f, -0.75f }, { 0.4f, -0.3f }, { 0.75f, 0.15f }, { -0.6f, 0.15f } }, false);
		else if (name == "filter")
			path({ { -0.85f, -0.7f }, { 0.85f, -0.7f }, { 0.2f, 0.05f }, { 0.2f, 0.8f }, { -0.2f, 0.55f }, { -0.2f, 0.05f } }, true);
		else if (name == "settings")
		{
			// three sliders
			for (int i = 0; i < 3; i++)
			{
				const float y = -0.6f + 0.6f * i, knob = i == 1 ? 0.35f : -0.35f;
				line(-0.85f, y, 0.85f, y);
				dl->AddCircleFilled(at(knob, y), h * 0.2f, color);
			}
		}
	}
}
