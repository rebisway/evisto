// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Right-angle route between two ports which goes around rectangles

#pragma once
#include <algorithm>
#include <cmath>
#include <queue>
#include <vector>

namespace route
{
	struct Point { float x, y; };
	struct Rect { float x0, y0, x1, y1; };

	// The corners of a line from `a` to `b` which leaves and reaches them sideways (to the right when `a_right`,
	// `b_right`) and keeps `margin` away from the rectangles; empty when there is no way. The rectangles which hold
	// an end of the line, such as a background, are ignored
	inline std::vector<Point> around(Point a, Point b, bool a_right, bool b_right, const std::vector<Rect>& rects, float margin)
	{
		const Point s{ a.x + (a_right ? margin : -margin), a.y }, e{ b.x + (b_right ? margin : -margin), b.y };
		const float reach = margin * 0.9f;
		auto holds = [reach](const Rect& r, Point p) { return p.x > r.x0 - reach && p.x < r.x1 + reach && p.y > r.y0 - reach && p.y < r.y1 + reach; };
		std::vector<Rect> walls;
		std::vector<float> xs{ s.x, e.x }, ys{ s.y, e.y };
		for (const Rect& r : rects)
			if (!holds(r, s) && !holds(r, e))
			{
				walls.push_back(r);
				xs.insert(xs.end(), { r.x0 - margin, r.x1 + margin });
				ys.insert(ys.end(), { r.y0 - margin, r.y1 + margin });
			}
		for (auto* values : { &xs, &ys })
		{
			std::sort(values->begin(), values->end());
			values->erase(std::unique(values->begin(), values->end()), values->end());
		}
		// shortest path on the grid of these coordinates; a state is a crossing reached across (0) or upright (1)
		const int nx = (int)xs.size(), ny = (int)ys.size();
		auto state = [&](int x, int y, int upright) { return (y * nx + x) * 2 + upright; };
		auto index = [](const std::vector<float>& values, float v) { return (int)(std::lower_bound(values.begin(), values.end(), v) - values.begin()); };
		std::vector<float> cost(nx * ny * 2, INFINITY);
		std::vector<int> from(cost.size(), -1);
		using Item = std::pair<float, int>;
		std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
		const int start = state(index(xs, s.x), index(ys, s.y), 0), ex = index(xs, e.x), ey = index(ys, e.y);
		cost[start] = 0.0f;
		open.push({ 0.0f, start });
		int found = -1;
		while (!open.empty() && found < 0)
		{
			const auto [c, at] = open.top();
			open.pop();
			if (c > cost[at])
				continue;
			const int x = at / 2 % nx, y = at / 2 / nx, upright = at % 2;
			if (x == ex && y == ey)
			{
				found = at;
				break;
			}
			const int steps[4][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 1 }, { 0, -1, 1 } };
			for (const auto& [dx, dy, turn] : steps)
			{
				const int X = x + dx, Y = y + dy;
				if (X < 0 || Y < 0 || X >= nx || Y >= ny)
					continue;
				const Point middle{ (xs[x] + xs[X]) * 0.5f, (ys[y] + ys[Y]) * 0.5f };
				if (std::any_of(walls.begin(), walls.end(), [&](const Rect& r) { return holds(r, middle); }))
					continue;
				// a corner costs as much as some length, so that the line has few of them
				const float next = c + std::fabs(xs[X] - xs[x]) + std::fabs(ys[Y] - ys[y]) + (turn != upright ? margin * 4.0f : 0.0f);
				const int to = state(X, Y, turn);
				if (next < cost[to])
					cost[to] = next, from[to] = at, open.push({ next, to });
			}
		}
		if (found < 0)
			return {};
		std::vector<Point> line{ b };
		for (int at = found; at >= 0; at = from[at])
			line.push_back({ xs[at / 2 % nx], ys[at / 2 / nx] });
		line.push_back(a);
		std::reverse(line.begin(), line.end());
		// only the corners are kept
		std::vector<Point> corners{ line.front() };
		for (size_t i = 1; i + 1 < line.size(); i++)
			if (!(line[i - 1].x == line[i].x && line[i].x == line[i + 1].x) && !(line[i - 1].y == line[i].y && line[i].y == line[i + 1].y))
				corners.push_back(line[i]);
		corners.push_back(line.back());
		return corners;
	}
}
