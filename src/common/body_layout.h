// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The places of the copies of a body: where the simulation starts, and what is drawn before it does

#pragma once
#include "common/transform.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

constexpr int max_body_copies = 10000;			// of one body

// Unit quaternion of a turn in degrees around x, y and z: z first, then x, then y, as the turns of a scene
inline std::array<float, 4> quaternion_of(const std::array<double, 3>& degrees)
{
	constexpr double half = 3.14159265358979323846 / 360.0;
	const double cx = std::cos(degrees[0] * half), sx = std::sin(degrees[0] * half), cy = std::cos(degrees[1] * half), sy = std::sin(degrees[1] * half),
		cz = std::cos(degrees[2] * half), sz = std::sin(degrees[2] * half);
	return { (float)(cy * sx * cz + sy * cx * sz), (float)(sy * cx * cz - cy * sx * sz), (float)(cy * cx * sz - sy * sx * cz), (float)(cy * cx * cz + sy * sx * sz) };
}

// `count` copies along each axis, `gap` metres from one to the next, the first one at `at`; x goes fastest
inline std::vector<Transform> body_places(const std::array<double, 3>& at, const std::array<double, 3>& turn, const std::array<int, 3>& count, const std::array<double, 3>& gap)
{
	std::vector<Transform> places;
	const std::array<float, 4> q = quaternion_of(turn);
	for (int z = 0; z < count[2]; z++)
		for (int y = 0; y < count[1]; y++)
			for (int x = 0; x < count[0] && (int)places.size() < max_body_copies; x++)
			{
				Transform& t = places.emplace_back();
				const int step[3] = { x, y, z };
				for (int k = 0; k < 3; k++)
					t.at[k] = (float)(at[k] + step[k] * gap[k]);
				std::copy(q.begin(), q.end(), t.turn);
			}
	return places;
}
