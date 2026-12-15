// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/polygon.h"
#include "view/path.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <utility>

// Every edge is cut where it meets the others. A piece belongs to the result when the result is on one of its sides only; the pieces
// kept, all with the result on the same side, are then linked into contours.
namespace view
{
	static constexpr double pi = 3.14159265358979;
	static constexpr double grid = 0.005;			// the points are rounded to it: edges that nearly overlap do overlap
	static constexpr double aside = 0.012;			// from a piece to the points tested on its two sides, more than the rounding
	static constexpr double least_area = 1.0;
	static constexpr float flat = 0.02f;			// a point closer than that to the line of its neighbours is useless

	struct Point
	{
		long long x = 0, y = 0;						// in grid steps
		bool operator<(const Point& p) const { return x != p.x ? x < p.x : y < p.y; }
		bool operator==(const Point& p) const { return x == p.x && y == p.y; }
	};
	struct Edge { Point a, b; int shape = 0; };
	using Inside = std::function<bool(const std::vector<int>& winding)>;

	static Point rounded(double x, double y) { return { std::llround(x / grid), std::llround(y / grid) }; }

	// Turns of the edges of each shape around a point in grid steps
	static void windings(const std::vector<Edge>& edges, double x, double y, std::vector<int>& out)
	{
		std::fill(out.begin(), out.end(), 0);
		for (const Edge& e : edges)
		{
			const bool up = e.a.y <= y, above = e.b.y <= y;
			if (up == above)
				continue;
			const double side = (double)(e.b.x - e.a.x) * (y - e.a.y) - (x - e.a.x) * (double)(e.b.y - e.a.y);
			if (up && side > 0.0)
				out[e.shape]++;
			else if (!up && side < 0.0)
				out[e.shape]--;
		}
	}

	// Cuts the edges where they meet, so that they only touch at their ends
	static std::vector<Edge> cut(const std::vector<Edge>& edges)
	{
		std::vector<std::vector<std::pair<double, Point>>> cuts(edges.size());
		// a point on an edge, or within a step of it
		auto on_edge = [&](size_t i, const Point& p) {
			const Edge& e = edges[i];
			const double dx = (double)(e.b.x - e.a.x), dy = (double)(e.b.y - e.a.y), length2 = dx * dx + dy * dy;
			const double t = ((p.x - e.a.x) * dx + (p.y - e.a.y) * dy) / length2, off = (p.x - e.a.x) * dy - (p.y - e.a.y) * dx;
			if (t > 0.0 && t < 1.0 && off * off <= 1.1 * length2)
				cuts[i].push_back({ t, p });
		};
		for (size_t i = 0; i < edges.size(); i++)
		{
			const Edge& e = edges[i];
			const long long x0 = std::min(e.a.x, e.b.x) - 1, x1 = std::max(e.a.x, e.b.x) + 1, y0 = std::min(e.a.y, e.b.y) - 1, y1 = std::max(e.a.y, e.b.y) + 1;
			for (size_t j = i + 1; j < edges.size(); j++)
			{
				const Edge& f = edges[j];
				if (std::max(f.a.x, f.b.x) < x0 || std::min(f.a.x, f.b.x) > x1 || std::max(f.a.y, f.b.y) < y0 || std::min(f.a.y, f.b.y) > y1)
					continue;
				on_edge(i, f.a), on_edge(i, f.b), on_edge(j, e.a), on_edge(j, e.b);
				const double ux = (double)(e.b.x - e.a.x), uy = (double)(e.b.y - e.a.y), vx = (double)(f.b.x - f.a.x), vy = (double)(f.b.y - f.a.y);
				const double cross = ux * vy - uy * vx, wx = (double)(f.a.x - e.a.x), wy = (double)(f.a.y - e.a.y);
				if (cross == 0.0)
					continue;
				const double t = (wx * vy - wy * vx) / cross, u = (wx * uy - wy * ux) / cross;
				if (t <= 0.0 || t >= 1.0 || u <= 0.0 || u >= 1.0)
					continue;
				const Point p{ std::llround(e.a.x + ux * t), std::llround(e.a.y + uy * t) };
				cuts[i].push_back({ t, p }), cuts[j].push_back({ u, p });
			}
		}
		std::vector<Edge> out;
		for (size_t i = 0; i < edges.size(); i++)
		{
			std::sort(cuts[i].begin(), cuts[i].end(), [](const auto& p, const auto& q) { return p.first < q.first; });
			Point last = edges[i].a;
			cuts[i].push_back({ 1.0, edges[i].b });
			for (const auto& c : cuts[i])
				if (!(c.second == last))
					out.push_back({ last, c.second, edges[i].shape }), last = c.second;
		}
		return out;
	}

	static double signed_area(const std::vector<ImVec2>& p)
	{
		double area = 0.0;
		for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
			area += ((double)p[j].x * p[i].y - (double)p[i].x * p[j].y) * 0.5;
		return area;
	}

	// Without its useless points; from its two farthest points, which stay
	static std::vector<ImVec2> tidy(std::vector<ImVec2> p)
	{
		auto farthest = [&](size_t from) {
			size_t best = from;
			float most = 0.0f;
			for (size_t i = 0; i < p.size(); i++)
				if (const float d = std::hypot(p[i].x - p[from].x, p[i].y - p[from].y); d > most)
					most = d, best = i;
			return best;
		};
		std::rotate(p.begin(), p.begin() + farthest(0), p.end());
		const size_t middle = farthest(0);
		p.push_back(p[0]);
		std::vector<ImVec2> out = simplified(std::vector<ImVec2>(p.begin(), p.begin() + middle + 1), flat);
		const std::vector<ImVec2> rest = simplified(std::vector<ImVec2>(p.begin() + middle, p.end()), flat);
		out.insert(out.end(), rest.begin() + 1, rest.end() - 1);
		return out;
	}

	// Contours of the zone where `inside` is true, which is on the same side of all of them
	static Contours arranged(const std::vector<Edge>& edges, int shapes, const Inside& inside)
	{
		std::vector<Edge> kept;
		std::set<std::pair<Point, Point>> seen;				// edges of two shapes that overlap count once
		std::vector<int> winding(shapes);
		for (const Edge& e : cut(edges))
		{
			if (!seen.insert(e.a < e.b ? std::make_pair(e.a, e.b) : std::make_pair(e.b, e.a)).second)
				continue;
			const double dx = (double)(e.b.x - e.a.x), dy = (double)(e.b.y - e.a.y), k = aside / grid / std::hypot(dx, dy);
			const double mx = (e.a.x + e.b.x) * 0.5, my = (e.a.y + e.b.y) * 0.5;
			windings(edges, mx - dy * k, my + dx * k, winding);
			const bool left = inside(winding);
			windings(edges, mx + dy * k, my - dx * k, winding);
			if (left != inside(winding))
				kept.push_back(left ? e : Edge{ e.b, e.a, e.shape });
		}

		std::multimap<Point, size_t> starts;
		for (size_t i = 0; i < kept.size(); i++)
			starts.insert({ kept[i].a, i });
		std::vector<char> used(kept.size(), 0);
		Contours out;
		for (size_t first = 0; first < kept.size(); first++)
		{
			if (used[first])
				continue;
			std::vector<ImVec2> contour;
			size_t at = first;
			bool closed = false;
			for (;;)
			{
				used[at] = 1;
				contour.push_back(ImVec2((float)(kept[at].a.x * grid), (float)(kept[at].a.y * grid)));
				const Point end = kept[at].b;
				if (end == kept[first].a)
				{
					closed = true;
					break;
				}
				// where contours touch each other, the sharpest turn keeps them apart
				const double ux = (double)(end.x - kept[at].a.x), uy = (double)(end.y - kept[at].a.y);
				size_t next = kept.size();
				double most = -10.0;
				const auto range = starts.equal_range(end);
				for (auto it = range.first; it != range.second; ++it)
				{
					if (used[it->second])
						continue;
					const Edge& f = kept[it->second];
					const double vx = (double)(f.b.x - f.a.x), vy = (double)(f.b.y - f.a.y);
					const double turn = std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
					if (turn > most)
						most = turn, next = it->second;
				}
				if (next == kept.size())
				{
					// the rounding may have opened a tiny gap
					double least = 20.0;
					for (size_t i = 0; i < kept.size(); i++)
						if (const double d = std::hypot((double)(kept[i].a.x - end.x), (double)(kept[i].a.y - end.y)); !used[i] && d < least)
							least = d, next = i;
					if (next == kept.size())
					{
						closed = std::hypot((double)(kept[first].a.x - end.x), (double)(kept[first].a.y - end.y)) < 20.0;
						break;
					}
				}
				at = next;
			}
			if (!closed || contour.size() < 3 || std::fabs(signed_area(contour)) < least_area)
				continue;
			contour = tidy(std::move(contour));
			if (contour.size() >= 3)
				out.push_back(std::move(contour));
		}
		return out;
	}

	// Edges of a closed contour, rounded to the grid; those without length are dropped
	static void add_edges(std::vector<Edge>& edges, const std::vector<ImVec2>& contour, int shape)
	{
		for (size_t i = 0; i < contour.size(); i++)
		{
			const ImVec2 &p = contour[i], &q = contour[(i + 1) % contour.size()];
			const Edge e{ rounded(p.x, p.y), rounded(q.x, q.y), shape };
			if (!(e.a == e.b))
				edges.push_back(e);
		}
	}

	Contours combined(const std::vector<Contours>& shapes, Boolean operation)
	{
		std::vector<Edge> edges;
		for (size_t i = 0; i < shapes.size(); i++)
			for (const auto& contour : shapes[i])
				add_edges(edges, contour, (int)i);
		return arranged(edges, (int)shapes.size(), [operation](const std::vector<int>& winding) {
			const int in = (int)std::count_if(winding.begin(), winding.end(), [](int w) { return (w & 1) != 0; });
			switch (operation)
			{
			case Boolean::Union: return in > 0;
			case Boolean::Difference: return in == 1 && (winding[0] & 1) != 0;
			case Boolean::Intersection: return in == (int)winding.size();
			default: return (in & 1) != 0;
			}
		});
	}

	Contours grown(const Contours& shape, float distance)
	{
		const double d = distance, r = std::fabs(d);
		// simple contours first, with the inside on their left: once moved aside, what they go around an odd way is out of the result
		const Contours simple = combined({ shape }, Boolean::Union);
		if (r < grid)
			return simple;
		const double step = std::max(2.0 * std::acos(std::max(1.0 - 0.04 / r, 0.0)), 0.02);
		std::vector<Edge> edges;
		for (const auto& c : simple)
		{
			const size_t n = c.size();
			std::vector<ImVec2> raw;
			auto add = [&](const ImVec2& p, double angle) { raw.push_back(ImVec2((float)(p.x + d * std::cos(angle)), (float)(p.y + d * std::sin(angle)))); };
			for (size_t i = 0; i < n; i++)
			{
				const ImVec2 &p = c[(i + n - 1) % n], &q = c[i], &s = c[(i + 1) % n];
				// directions of the outside, on the right of the edges before and after q
				const double a0 = std::atan2(q.y - p.y, q.x - p.x) - pi * 0.5, a1 = std::atan2(s.y - q.y, s.x - q.x) - pi * 0.5;
				const double turn = std::remainder(a1 - a0, 2.0 * pi);
				add(q, a0);
				if (turn * d > 0.0)
				{
					const int count = (int)(std::fabs(turn) / step);
					for (int k = 1; k <= count; k++)
						add(q, a0 + turn * k / (count + 1));
				}
				else
					raw.push_back(q);
				add(q, a1);
			}
			add_edges(edges, raw, 0);
		}
		return arranged(edges, 1, [](const std::vector<int>& winding) { return winding[0] > 0; });
	}
}
