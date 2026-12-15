// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Operations on polygons with holes and separate parts, in slide units

#pragma once
#ifndef _POLYGON_H
#define _POLYGON_H

#include <imgui.h>
#include <vector>

namespace view
{
	// Closed contours; a contour inside another one is a hole (even-odd rule)
	using Contours = std::vector<std::vector<ImVec2>>;

	enum class Boolean { Union, Difference, Intersection, Exclusion };

	// Difference: the first shape without the others. Exclusion: what belongs to an odd number of shapes. Empty when nothing is left.
	Contours combined(const std::vector<Contours>& shapes, Boolean operation);

	// The shape grown by a distance, with round corners, or shrunk by a negative one; empty when nothing is left
	Contours grown(const Contours& shape, float distance);
}

#endif
