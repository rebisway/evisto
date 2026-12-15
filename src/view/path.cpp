// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/path.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace view
{
	ImVec2 turned(const ImVec2& v, float degrees)
	{
		const float a = degrees * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
		return ImVec2(v.x * c - v.y * s, v.x * s + v.y * c);
	}

	static float distance(const ImVec2& a, const ImVec2& b)
	{
		return std::hypot(b.x - a.x, b.y - a.y);
	}

	// Distance from a point to the segment a b
	static float segment_distance(const ImVec2& p, const ImVec2& a, const ImVec2& b)
	{
		const ImVec2 d(b.x - a.x, b.y - a.y);
		const float len2 = d.x * d.x + d.y * d.y;
		const float t = len2 > 0.0f ? std::clamp(((p.x - a.x) * d.x + (p.y - a.y) * d.y) / len2, 0.0f, 1.0f) : 0.0f;
		return distance(p, ImVec2(a.x + d.x * t, a.y + d.y * t));
	}

	std::vector<ImVec2> simplified(const std::vector<ImVec2>& points, float tolerance)
	{
		if (points.size() < 3)
			return points;
		std::vector<bool> keep(points.size(), false);
		keep.front() = keep.back() = true;
		std::vector<std::pair<size_t, size_t>> ranges{ { 0, points.size() - 1 } };
		while (!ranges.empty())
		{
			const auto [first, last] = ranges.back();
			ranges.pop_back();
			float worst = tolerance;
			size_t split = 0;
			for (size_t i = first + 1; i < last; i++)
				if (const float d = segment_distance(points[i], points[first], points[last]); d > worst)
					worst = d, split = i;
			if (!split)
				continue;
			keep[split] = true;
			ranges.push_back({ first, split });
			ranges.push_back({ split, last });
		}
		std::vector<ImVec2> out;
		for (size_t i = 0; i < points.size(); i++)
			if (keep[i])
				out.push_back(points[i]);
		return out;
	}

	// Bezier handle of `p` towards `next`, for a segment which follows the one from `previous`
	static ImVec2 handle(const ImVec2& previous, const ImVec2& p, const ImVec2& next)
	{
		const float a = std::sqrt(distance(previous, p)), b = std::sqrt(distance(p, next));
		if (a < 1e-4f || b < 1e-4f)
			return p;
		const float k = 2.0f * a * a + 3.0f * a * b + b * b, div = 3.0f * a * (a + b);
		return ImVec2((a * a * next.x - b * b * previous.x + k * p.x) / div, (a * a * next.y - b * b * previous.y + k * p.y) / div);
	}

	std::vector<ImVec2> smoothed(const std::vector<ImVec2>& points, bool closed, std::vector<int>* starts)
	{
		const int n = (int)points.size();
		if (starts)
			starts->clear();
		std::vector<ImVec2> out;
		const int segments = closed ? n : n - 1;
		for (int i = 0; i < segments; i++)
		{
			const ImVec2 p1 = points[i], p2 = points[(i + 1) % n];
			// an open curve has no neighbour before its first point nor after its last one
			const ImVec2 p0 = i > 0 ? points[i - 1] : closed ? points[n - 1] : p1;
			const ImVec2 p3 = i + 2 < n ? points[i + 2] : closed ? points[(i + 2) % n] : p2;
			const ImVec2 h1 = handle(p0, p1, p2), h2 = handle(p3, p2, p1);
			if (starts)
				starts->push_back((int)out.size());
			const int steps = std::clamp((int)(distance(p1, p2) / 6.0f), 8, 48);
			for (int s = 0; s < steps; s++)
			{
				const float t = (float)s / steps, u = 1.0f - t;
				const float a = u * u * u, b = 3.0f * u * u * t, c = 3.0f * u * t * t, d = t * t * t;
				out.push_back(ImVec2(a * p1.x + b * h1.x + c * h2.x + d * p2.x, a * p1.y + b * h1.y + c * h2.y + d * p2.y));
			}
		}
		if (!closed && n > 0)
		{
			if (starts)
				starts->push_back((int)out.size());
			out.push_back(points[n - 1]);
		}
		return out;
	}

	std::vector<std::vector<ImVec2>> split_contours(const std::vector<ImVec2>& points, const std::vector<int>& breaks, bool smooth)
	{
		std::vector<std::vector<ImVec2>> out;
		size_t start = 0;
		for (size_t k = 0; k <= breaks.size(); k++)
		{
			const size_t end = std::min(k < breaks.size() ? (size_t)breaks[k] : points.size(), points.size());
			if (end > start)
			{
				out.emplace_back(points.begin() + start, points.begin() + end);
				if (smooth)
					out.back() = smoothed(out.back(), true);
			}
			start = std::max(start, end);
		}
		return out;
	}
}
