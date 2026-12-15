// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <imgui.h>
#include <vector>

// Geometry of the free shapes, in any unit: slide units as well as pixels
namespace view
{
	// Vector turned by an angle in degrees, clockwise on the screen
	ImVec2 turned(const ImVec2& v, float degrees);

	// Fewest points keeping the path within `tolerance` of the original one (Douglas-Peucker)
	std::vector<ImVec2> simplified(const std::vector<ImVec2>& points, float tolerance);

	// Curve through the points (centripetal Catmull-Rom: no loop nor cusp between two points), as a polyline.
	// `starts`, when given, receives the index in the result of each of the points.
	std::vector<ImVec2> smoothed(const std::vector<ImVec2>& points, bool closed, std::vector<int>* starts = nullptr);

	// Closed contours of a free shape, the ones after the first starting at the indices `breaks`; curves when `smooth`
	std::vector<std::vector<ImVec2>> split_contours(const std::vector<ImVec2>& points, const std::vector<int>& breaks, bool smooth);
}
