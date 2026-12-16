// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pace of a movement: a cubic Bezier curve from (0, 0) to (1, 1) with two handles, time across and progress up, as in CSS.
// The progress may go beyond 0 and 1 (a movement that overshoots, then settles).

#pragma once
#ifndef _CURVE_H
#define _CURVE_H

#include <cmath>

struct Curve
{
	bool set = false;							// false: each movement keeps its own pace
	float x1 = 0.4f, y1 = 0.0f, x2 = 0.2f, y2 = 1.0f;	// the handles; x in 0..1
	static constexpr float min_y = -0.6f, max_y = 1.6f;

	// Progress at time `t` (0..1)
	float at(float t) const
	{
		if (t <= 0.0f || t >= 1.0f)
			return t <= 0.0f ? 0.0f : 1.0f;
		// x grows along the curve: its parameter is found by bisection
		float lo = 0.0f, hi = 1.0f;
		for (int i = 0; i < 22; i++)
		{
			const float s = (lo + hi) * 0.5f;
			(bezier(x1, x2, s) < t ? lo : hi) = s;
		}
		return bezier(y1, y2, (lo + hi) * 0.5f);
	}

	bool same_shape(const Curve& c) const
	{
		return std::fabs(x1 - c.x1) + std::fabs(y1 - c.y1) + std::fabs(x2 - c.x2) + std::fabs(y2 - c.y2) < 2e-3f;
	}

	static float bezier(float a, float b, float s)
	{
		const float r = 1.0f - s;
		return 3.0f * r * r * s * a + 3.0f * r * s * s * b + s * s * s;
	}
};

#endif
