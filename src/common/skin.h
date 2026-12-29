// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A surface whose points move: what a simulation computes, and what is drawn from it

#pragma once
#include <array>
#include <cstdint>
#include <span>

struct Skin
{
	std::span<const std::array<float, 3>> points;
	std::span<const uint32_t> triangles;				// three points each, counter-clockwise seen from the front
	std::span<const std::array<float, 2>> uvs;			// one per corner of the triangles, or none
	float thickness = 0.0f;								// 0: closed, only seen from the front
};
