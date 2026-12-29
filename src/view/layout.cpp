// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/layout.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <functional>

namespace view
{
	static constexpr float pi = 3.14159265358979f;

	// Angle on each side of a slide centre where a circle of radius r through that centre meets the edge of the slide
	// (a chord of length d / 2): 2 asin(d / 4r)
	static float edge_angle(float diameter, float r)
	{
		return 2.0f * std::asin(std::min(1.0f, diameter / (4.0f * r)));
	}

	// Segment between two points, shortened at each end; nothing when the slides overlap
	static void add_segment(std::vector<LinkPiece>& links, const ImVec2& a, const ImVec2& b, float cut_a, float cut_b)
	{
		const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
		if (len <= cut_a + cut_b + 1e-3f)
			return;
		LinkPiece s;
		s.a = ImVec2(a.x + dx * cut_a / len, a.y + dy * cut_a / len);
		s.b = ImVec2(b.x - dx * cut_b / len, b.y - dy * cut_b / len);
		links.push_back(s);
	}

	// Arc from angle a0 to a1, each end shortened, in radians, towards the other; nothing when they meet
	static void add_arc(std::vector<LinkPiece>& links, const ImVec2& c, float r, float a0, float a1, float cut0, float cut1)
	{
		const float dir = a1 >= a0 ? 1.0f : -1.0f;
		if (std::fabs(a1 - a0) <= cut0 + cut1)
			return;
		LinkPiece s;
		s.arc = true;
		s.c = c, s.r = r;
		s.a0 = a0 + dir * cut0, s.a1 = a1 - dir * cut1;
		links.push_back(s);
	}

	// Star layout. The first slide and every slide marked as a centre head a star: the slides that follow it, up to the next
	// centre, go around it on a circle. The centres are linked in a chain, and each is placed away from the ones before it,
	// at a direction that wanders from one to the next so the whole looks like a network rather than a grid. The slides of a
	// star keep clear of the directions of the links of their centre, so no link crosses a slide.
	static void place_stars(const model::Presentation& p, const std::vector<const model::Slide*>& slides, Layout& l, float spacing, const std::vector<float>& cuts)
	{
		const int n = (int)slides.size();
		const float d = p.slide_diameter, tau = 2.0f * pi;
		std::vector<int> hubs;							// slide index of each centre
		std::vector<std::vector<int>> arms;				// slides around each one
		for (int i = 0; i < n; i++)
		{
			if (i == 0 || slides[i]->center)
			{
				hubs.push_back(i);
				arms.emplace_back();
			}
			else
				arms.back().push_back(i);
		}
		const int stars = (int)hubs.size();
		l.centers.assign(n, ImVec2(0.0f, 0.0f));
		if (n == 0)
			return;

		// half-width of the angle kept free around a link: a slide and its margin seen from the centre at radius r
		auto clearance = [](float r, float size) { return std::asin(std::min(1.0f, size * 0.65f / r)); };
		std::vector<float> size(stars, d);				// of the largest slide around each centre
		// radius of each star, from the number of its slides and the links that cut its circle
		std::vector<float> radius(stars), extent(stars);
		for (int k = 0; k < stars; k++)
		{
			const int m = (int)arms[k].size(), links = stars == 1 ? 0 : (k == 0 || k == stars - 1 ? 1 : 2);
			float r = p.wheel_radius;
			if (m > 0)
				size[k] = 0.0f;
			for (int i : arms[k])
				size[k] = std::max(size[k], d * l.room(i));
			const float hub = d * l.room(hubs[k]), reach = (size[k] + hub) * 0.5f, least = reach * std::max(1.3f, spacing), gap = size[k] * spacing;
			if (r <= 0.0f)
			{
				r = least;
				for (int pass = 0; pass < 6 && m > 0; pass++)
				{
					const float free_angle = std::max(tau - links * 2.0f * clearance(r, size[k]), 0.8f);
					const float step = std::min(free_angle / m, pi);
					r = std::max(least, m >= 2 ? gap / (2.0f * std::sin(step * 0.5f)) : 0.0f);
				}
			}
			radius[k] = m > 0 ? r : 0.0f;
			extent[k] = std::max(radius[k] + (m > 0 ? size[k] * 0.5f : 0.0f), hub * 0.5f);
		}

		// centres: each one in a direction near the last one, farther when it would touch a star or a link
		std::vector<ImVec2> pos(stars, ImVec2(0.0f, 0.0f));
		std::vector<float> heading(stars, 0.0f);
		float direction = -0.35f * pi;
		const float margin = d * 0.3f;
		for (int k = 1; k < stars; k++)
		{
			// the same turns for the same presentation: no random number
			const float wander = 0.55f + 0.7f * (0.5f + 0.5f * std::sin(k * 2.399f));
			const float base = direction + (k % 2 == 1 ? 1.0f : -1.0f) * wander;
			float best_angle = base, best_dist = extent[k - 1] + extent[k] + margin;
			bool found = false;
			for (int ring = 0; ring < 8 && !found; ring++)
			{
				const float dist = (extent[k - 1] + extent[k] + margin) * (1.0f + 0.2f * ring);
				for (int attempt = 0; attempt < 13 && !found; attempt++)
				{
					const float turn = ((attempt + 1) / 2) * 0.35f * (attempt % 2 == 1 ? 1.0f : -1.0f);
					const float angle = base + turn;
					const ImVec2 c(pos[k - 1].x + dist * std::cos(angle), pos[k - 1].y + dist * std::sin(angle));
					bool ok = true;
					for (int j = 0; j < k && ok; j++)
					{
						if (j != k - 1)
							ok = std::hypot(c.x - pos[j].x, c.y - pos[j].y) >= extent[k] + extent[j] + margin;
						if (j < k - 1 && ok)
						{
							// the link from the last star to this one passes clear of the star j
							const ImVec2 a = pos[k - 1];
							const float ux = c.x - a.x, uy = c.y - a.y, vx = pos[j].x - a.x, vy = pos[j].y - a.y;
							const float t = std::clamp((vx * ux + vy * uy) / (ux * ux + uy * uy), 0.0f, 1.0f);
							ok = std::hypot(vx - ux * t, vy - uy * t) >= extent[j] + margin;
						}
					}
					if (ok)
						found = true, best_angle = angle, best_dist = dist;
				}
			}
			pos[k] = ImVec2(pos[k - 1].x + best_dist * std::cos(best_angle), pos[k - 1].y + best_dist * std::sin(best_angle));
			direction = best_angle;
		}

		// slides around each centre, in the free arcs between the directions of its links
		for (int k = 0; k < stars; k++)
		{
			l.centers[hubs[k]] = pos[k];
			const int m = (int)arms[k].size();
			if (m == 0)
				continue;
			std::vector<float> blocked;					// directions of the links
			if (k > 0)
				blocked.push_back(std::atan2(pos[k - 1].y - pos[k].y, pos[k - 1].x - pos[k].x));
			if (k + 1 < stars)
				blocked.push_back(std::atan2(pos[k + 1].y - pos[k].y, pos[k + 1].x - pos[k].x));
			const float half = clearance(radius[k], size[k]);
			// angles are measured from the start of the first blocked interval; the arcs left are the free ones
			std::vector<std::pair<float, float>> free_arcs;
			float origin = -pi * 0.5f;					// without link: from the top, clockwise
			if (blocked.empty())
				free_arcs.push_back({ 0.0f, tau });
			else
			{
				std::vector<std::pair<float, float>> taken;
				origin = *std::min_element(blocked.begin(), blocked.end()) - half;
				for (float a : blocked)
				{
					float s = std::fmod(a - half - origin + 2.0f * tau, tau);
					taken.push_back({ s, std::min(s + 2.0f * half, tau) });
				}
				std::sort(taken.begin(), taken.end());
				float cursor = 0.0f;
				for (const auto& c : taken)
				{
					if (c.first > cursor)
						free_arcs.push_back({ cursor, c.first });
					cursor = std::max(cursor, c.second);
				}
				if (cursor < tau)
					free_arcs.push_back({ cursor, tau });
				// the first blocked interval starts at 0: the arcs begin right after it
			}
			float total = 0.0f;
			for (const auto& a : free_arcs)
				total += a.second - a.first;
			total = std::max(total, 0.01f);
			for (int j = 0; j < m; j++)
			{
				float along = (j + 0.5f) * total / m, u = 0.0f;
				for (const auto& a : free_arcs)
				{
					const float len = a.second - a.first;
					if (along <= len || &a == &free_arcs.back())
					{
						u = a.first + std::min(along, len);
						break;
					}
					along -= len;
				}
				const float angle = origin + u;
				l.centers[arms[k][j]] = ImVec2(pos[k].x + radius[k] * std::cos(angle), pos[k].y + radius[k] * std::sin(angle));
			}
		}

		// links: from a centre to each of its slides, and from a centre to the next centre
		for (int k = 0; k < stars; k++)
		{
			for (int i : arms[k])
				add_segment(l.links, l.centers[hubs[k]], l.centers[i], cuts[hubs[k]], cuts[i]);
			if (k + 1 < stars)
				add_segment(l.links, l.centers[hubs[k]], l.centers[hubs[k + 1]], cuts[hubs[k]], cuts[hubs[k + 1]]);
		}
	}

	// Arc from a to b through m, or a segment when they are in line
	static void add_curve(std::vector<LinkPiece>& links, const ImVec2& a, const ImVec2& m, const ImVec2& b, float cut_a, float cut_b)
	{
		const float ux = m.x - a.x, uy = m.y - a.y, vx = b.x - a.x, vy = b.y - a.y, cross = ux * vy - uy * vx;
		const float u2 = ux * ux + uy * uy, v2 = vx * vx + vy * vy;
		if (std::fabs(cross) < 1e-3f * v2)
			return add_segment(links, a, b, cut_a, cut_b);
		const ImVec2 c(a.x + (vy * u2 - uy * v2) / (2.0f * cross), a.y + (ux * v2 - vx * u2) / (2.0f * cross));
		const float r = std::hypot(a.x - c.x, a.y - c.y), dir = cross > 0.0f ? 1.0f : -1.0f, tau = 2.0f * pi;
		const float a0 = std::atan2(a.y - c.y, a.x - c.x), a1 = std::atan2(b.y - c.y, b.x - c.x);
		const float turn = std::fmod(dir * (a1 - a0) + 2.0f * tau, tau);
		add_arc(links, c, r, a0, a0 + dir * turn, cut_a > 0.0f ? edge_angle(cut_a * 2.0f, r) : 0.0f, cut_b > 0.0f ? edge_angle(cut_b * 2.0f, r) : 0.0f);
	}

	// Spiral layout: the first slide in the middle, the next ones around it, always farther. Each turn is a slide and its margin
	// away from the one before it.
	static void place_spiral(Layout& l, int n, float spacing, const std::vector<float>& cuts)
	{
		float widest = 1.0f;
		for (int i = 0; i < n; i++)
			widest = i == 0 ? l.room(i) : std::max(widest, l.room(i));
		const float grow = l.diameter * spacing * widest / (2.0f * pi);		// of the radius, for a radian
		auto at = [&](float angle) { return ImVec2(grow * angle * std::cos(angle), grow * angle * std::sin(angle)); };
		float angle = 0.0f;
		for (int i = 0; i < n; i++)
		{
			const float before = angle;
			if (i > 0)
			{
				const ImVec2 last = l.centers.back();
				const float wanted = l.diameter * spacing * (l.room(i - 1) + l.room(i)) * 0.5f;
				auto away = [&](float a) { const ImVec2 q = at(a); return std::hypot(q.x - last.x, q.y - last.y) >= wanted; };
				float high = angle + (i == 1 ? pi : 0.0f);					// the second slide leaves the middle at once
				while (!away(high))
					high += 0.05f;
				float low = std::max(high - 0.05f, angle);
				for (int k = 0; k < 12; k++)
					(away((low + high) * 0.5f) ? high : low) = (low + high) * 0.5f;
				angle = high;
			}
			l.centers.push_back(at(angle));
			if (i == 1)
				add_segment(l.links, l.centers[0], l.centers[1], cuts[0], cuts[1]);
			else if (i > 1)
				add_curve(l.links, l.centers[i - 1], at((before + angle) * 0.5f), l.centers[i], cuts[i - 1], cuts[i]);
		}
	}

	// Tree layout. The order of the slides is the one of an outline: a slide is under the last one before it whose level is lower,
	// and the first slide is above them all. The slides of a level share a row; each slide keeps the width of all that is under
	// it, so nothing overlaps.
	static void place_tree(const model::Presentation& p, const std::vector<const model::Slide*>& slides, Layout& l, int n, float spacing, const std::vector<float>& cuts)
	{
		if (n == 0)
			return;
		const float d = l.diameter;
		std::vector<int> level(n, 0), parent(n, -1);
		std::vector<std::vector<int>> under(n);
		for (int i = 1; i < n; i++)
		{
			level[i] = std::clamp(slides[i]->level, 1, level[i - 1] + 1);
			for (parent[i] = i - 1; level[parent[i]] >= level[i];)
				parent[i] = parent[parent[i]];
			under[parent[i]].push_back(i);
		}
		// rows, with a corridor between them for the links
		const int rows = *std::max_element(level.begin(), level.end()) + 1;
		std::vector<float> height(rows, 0.0f), row(rows, 0.0f), across(n, 0.0f);
		for (int i = 0; i < n; i++)
			height[level[i]] = std::max(height[level[i]], l.room(i));
		for (int k = 1; k < rows; k++)
			row[k] = row[k - 1] + d * ((height[k - 1] + height[k]) * 0.5f * spacing + 0.25f);
		// from the last slide to the first, a slide comes after the ones under it: shifts of whole branches are added at the end
		float next = 0.0f;
		std::function<void(int)> place = [&](int i) {
			const float width = d * spacing * l.room(i), start = next;
			if (under[i].empty())
			{
				across[i] = next + width * 0.5f;
				next += width;
				return;
			}
			for (int k : under[i])
				place(k);
			across[i] = (across[under[i].front()] + across[under[i].back()]) * 0.5f;
			const float shift = std::max(start + width * 0.5f - across[i], 0.0f);
			if (shift > 0.0f)
			{
				// wider than its branch: the branch, which is all the slides up to the next one that is not under it, moves with it
				across[i] += shift;
				for (int k = i + 1; k < n && level[k] > level[i]; k++)
					across[k] += shift;
			}
			next = std::max(next + shift, across[i] + width * 0.5f);
		};
		place(0);
		auto point = [&](float x, float y) { return p.tree_across ? ImVec2(y, x) : ImVec2(x, y); };
		for (int i = 0; i < n; i++)
			l.centers.push_back(point(across[i], row[level[i]]));
		// links with right angles: down from a slide, along the corridor, then down to each of the ones under it
		for (int i = 0; i < n; i++)
		{
			if (under[i].empty())
				continue;
			const int k = level[i];
			const float middle = (row[k] + d * height[k] * 0.5f + row[k + 1] - d * height[k + 1] * 0.5f) * 0.5f;
			const float first = std::min(across[under[i].front()], across[i]), last = std::max(across[under[i].back()], across[i]);
			if (last - first < 1.0f)
			{
				add_segment(l.links, l.centers[i], l.centers[under[i].front()], cuts[i], cuts[under[i].front()]);
				continue;
			}
			const float half = p.ring * 0.5f;							// the corners are filled, without drawing anything twice
			add_segment(l.links, l.centers[i], point(across[i], middle - half), cuts[i], 0.0f);
			add_segment(l.links, point(first - half, middle), point(last + half, middle), 0.0f, 0.0f);
			for (int j : under[i])
				add_segment(l.links, point(across[j], middle + half), l.centers[j], 0.0f, cuts[j]);
		}
	}

	// Nested layout. The outline of the tree layout, but a slide is drawn inside the one it hangs from: the slides under a slide go
	// round a ring in the lower part of its disc, which leaves its top for its own title, and are smaller by what it takes to fit.
	// Going down the outline is a zoom into the slide; each slide turns with the one that holds it.
	static void place_nested(const std::vector<const model::Slide*>& slides, Layout& l, int n)
	{
		std::vector<int> level(n, 0), parent(n, -1);
		std::vector<std::vector<int>> inside(n);
		for (int i = 1; i < n; i++)
		{
			level[i] = std::clamp(slides[i]->level, 1, level[i - 1] + 1);
			for (parent[i] = i - 1; level[parent[i]] >= level[i];)
				parent[i] = parent[parent[i]];
			inside[parent[i]].push_back(i);
		}
		l.centers.assign(n, ImVec2(0.0f, 0.0f));
		// the ring of the children is a disc of this radius (a share of the diameter) whose centre is a little under the middle
		constexpr float zone = 0.3f, drop = 0.18f, gap = 1.1f;
		for (int i = 0; i < n; i++)			// a parent always comes before its children
		{
			const int m = (int)inside[i].size();
			if (m == 0)
				continue;
			const float s = m == 1 ? 0.0f : std::sin(pi / m);
			const float ring = m == 1 ? 0.0f : zone / (1.0f + s / gap), child = m == 1 ? zone : ring * s / gap;	// share of the diameter
			const float cs = std::cos(l.turns[i]), sn = std::sin(l.turns[i]);
			for (int k = 0; k < m; k++)
			{
				const int c = inside[i][k];
				const float a = 2.0f * pi * k / m;
				// from the top of the ring, clockwise, in the slide as it stands upright, then turned with it
				const float ox = ring * std::sin(a) * l.diameter * l.scales[i], oy = (drop - ring * std::cos(a)) * l.diameter * l.scales[i];
				l.centers[c] = ImVec2(l.centers[i].x + ox * cs - oy * sn, l.centers[i].y + ox * sn + oy * cs);
				l.scales[c] = l.scales[i] * child * 2.0f * slides[c]->scale;
				l.turns[c] += l.turns[i];
			}
		}
		l.largest = 0.0f;
		for (float s : l.scales)
			l.largest = std::max(l.largest, s);
	}

	ImVec2 Layout::to_slide(int i, const ImVec2& w) const
	{
		const ImVec2 c = centers[i];
		const float cs = std::cos(turns[i]), sn = std::sin(turns[i]), x = (w.x - c.x) / scales[i], y = (w.y - c.y) / scales[i];
		return ImVec2(c.x + x * cs + y * sn, c.y - x * sn + y * cs);
	}

	Camera Layout::seen_from(int i, const Camera& cam) const
	{
		if (i < 0 || i >= (int)centers.size() || (turns[i] == 0.0f && scales[i] == 1.0f))
			return cam;
		const View& v = cam.view();
		Camera c = cam;
		c.set(View{ to_slide(i, v.center), v.scale * scales[i], v.angle + turns[i] });
		return c;
	}

	View Layout::real_view(int i, const View& v) const
	{
		const ImVec2 c = centers[i];
		const float cs = std::cos(turns[i]), sn = std::sin(turns[i]), x = (v.center.x - c.x) * scales[i], y = (v.center.y - c.y) * scales[i];
		return View{ ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs), v.scale / scales[i], std::remainder(v.angle - turns[i], 2.0f * pi) };
	}

	float Layout::room(int i) const
	{
		return scales[i] * (shape == model::SlideShape::Disc ? 1.0f : std::fabs(std::cos(turns[i])) + std::fabs(std::sin(turns[i])));
	}

	// Places the slides, the links between them and the title, in the units of the presentation
	// Whether a slide holds a point: its square, or a disc for the other shapes, enlarged by a margin
	bool Layout::covers(int i, const ImVec2& world, float margin) const
	{
		const ImVec2 q = to_slide(i, world);
		const float more = margin / std::max(scales[i], 1e-6f), dx = q.x - centers[i].x, dy = q.y - centers[i].y;
		const ImVec2 half(size(i).x * 0.5f + more, size(i).y * 0.5f + more);
		return shape_of(i) == model::SlideShape::Square ? std::fabs(dx) <= half.x && std::fabs(dy) <= half.y : dx * dx + dy * dy <= half.x * half.x;
	}

	std::vector<std::vector<ImVec2>> Layout::join_path(const Join& join, bool apart) const
	{
		const ImVec2 a = centers[join.from], b = centers[join.to];
		const float dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy);
		if (len < 1.0f || diameter <= 0.0f)
			return {};
		// a quadratic curve rises to half the height of its control point
		const ImVec2 c((a.x + b.x) * 0.5f + dy * join.bend * 2.0f, (a.y + b.y) * 0.5f - dx * join.bend * 2.0f);
		auto at = [&](float t) {
			const float u = 1.0f - t;
			return ImVec2(u * u * a.x + 2.0f * u * t * c.x + t * t * b.x, u * u * a.y + 2.0f * u * t * c.y + t * t * b.y);
		};
		const float gap = diameter * 0.015f;
		const int steps = std::clamp((int)(len / diameter * 24.0f), 32, 400);
		// parameter where the line goes through an edge, between one point inside and one outside
		auto crossing = [&](float t0, float t1, auto&& inside) {
			const bool first = inside(t0);
			for (int i = 0; i < 16; i++)
			{
				const float m = (t0 + t1) * 0.5f;
				(inside(m) == first ? t0 : t1) = m;
			}
			return (t0 + t1) * 0.5f;
		};
		int first = 0, last = steps;
		auto in_from = [&](float t) { return covers(join.from, at(t), gap); };
		auto in_to = [&](float t) { return covers(join.to, at(t), gap); };
		while (first < steps && in_from((float)first / steps))
			first++;
		while (last > 0 && in_to((float)last / steps))
			last--;
		if (first == 0 || last == steps || first > last)
			return {};
		const float start = crossing((float)(first - 1) / steps, (float)first / steps, in_from);
		const float end = crossing((float)last / steps, (float)(last + 1) / steps, in_to);

		std::vector<int> others;
		for (int i = 0; apart && i < (int)centers.size(); i++)
			if (i != join.from && i != join.to && !(i < (int)hidden.size() && hidden[i]))
				others.push_back(i);
		auto in_others = [&](float t) {
			const ImVec2 p = at(t);
			return std::any_of(others.begin(), others.end(), [&](int i) { return covers(i, p); });
		};
		std::vector<std::vector<ImVec2>> out;
		float before = start;
		bool inside = in_others(start);
		if (!inside)
			out.push_back({ at(start) });
		for (int i = first; i <= last + 1; i++)
		{
			const float t = i > last ? end : (float)i / steps;
			const bool now = in_others(t);
			if (now != inside)
			{
				const ImVec2 edge = at(crossing(before, t, in_others));
				if (now)
					out.back().push_back(edge);
				else
					out.push_back({ edge });
			}
			if (!now)
				out.back().push_back(at(t));
			inside = now, before = t;
		}
		return out;
	}

	int Layout::join_at(const ImVec2& p, float reach) const
	{
		for (int k = (int)joins.size() - 1; k >= 0; k--)
			for (const std::vector<ImVec2>& line : join_path(joins[k], true))
				for (size_t i = 1; i < line.size(); i++)
				{
					const ImVec2 a = line[i - 1], d(line[i].x - a.x, line[i].y - a.y);
					const float t = std::clamp(((p.x - a.x) * d.x + (p.y - a.y) * d.y) / std::max(d.x * d.x + d.y * d.y, 1e-6f), 0.0f, 1.0f);
					if (std::hypot(a.x + d.x * t - p.x, a.y + d.y * t - p.y) <= reach)
						return k;
				}
		return -1;
	}

	Layout Layout::compute(const model::Presentation& p)
	{
		using model::LayoutKind;
		Layout l;
		l.kind = p.layout;
		l.shape = p.slide_shape;
		l.diameter = p.slide_diameter;
		l.links_over_slides = p.slide_shape == model::SlideShape::Disc;
		const float d = p.slide_diameter;
		for (const model::Slide& s : p.slides)
		{
			const bool own = s.is_free(p.layout);
			l.sizes.emplace_back(own && s.width > 0.0f ? s.width : d, own && s.height > 0.0f ? s.height : d);
		}
		const float gap = d * std::max(p.layout_spacing, 0.5f);		// between neighbour centres
		// the link is cut at the edge of a slide, except under a square, which hides it
		const bool cut = p.slide_shape != model::SlideShape::Square;
		// Automatic layouts operate on linked slides only, in presentation order.
		std::vector<const model::Slide*> slides;
		for (const model::Slide& s : p.slides)
			if (p.layout == LayoutKind::Free || !s.free_placement)
				slides.push_back(&s);
		const int n = (int)slides.size();
		std::vector<float> cuts;								// half of each slide, where a link stops
		float widest = n ? 0.0f : 1.0f;							// room of the largest slide
		for (int i = 0; i < n; i++)
		{
			const model::Slide& s = *slides[i];
			l.hidden.push_back(s.hidden);
			l.turns.push_back(s.angle * pi / 180.0f), l.scales.push_back(s.scale);
			l.largest = std::max(l.largest, s.scale);
			cuts.push_back(cut ? d * 0.5f * s.scale : 0.0f);
			widest = std::max(widest, l.room(i));
		}

		switch (p.layout)
		{
		case LayoutKind::Wheel:
		{
			// the centre keeps room for the title; chord between neighbours: 2 R sin(pi / n)
			const float min_radius = d * 1.3f * widest;
			float pair = 0.0f;									// the two neighbours that need the most room
			for (int i = 0; i < n; i++)
				pair = std::max(pair, (l.room(i) + l.room((i + 1) % n)) * 0.5f);
			if (p.wheel_radius > 0.0f)
				l.radius = p.wheel_radius;
			else
				l.radius = n >= 2 ? std::max(min_radius, gap * pair / (2.0f * std::sin(pi / n))) : min_radius;
			for (int i = 0; i < n; i++)
			{
				// angle from the top, clockwise (screen y goes down)
				const float a = 2.0f * pi * i / n;
				l.centers.push_back(ImVec2(l.radius * std::sin(a), -l.radius * std::cos(a)));
			}
			// arcs of the circle through the centres; slide i is at the screen angle i * step - pi / 2
			if (n >= 2)
			{
				const float step = 2.0f * pi / n;
				auto half = [&](int i) { return cut ? edge_angle(d * l.scales[i % n], l.radius) : 0.0f; };
				for (int i = 0; i < n; i++)
					add_arc(l.links, ImVec2(0.0f, 0.0f), l.radius, i * step - pi * 0.5f, (i + 1) * step - pi * 0.5f, half(i), half(i + 1));
			}
			l.title_center = ImVec2(0.0f, 0.0f);
			l.title_room = std::max(l.radius - d * 0.5f * widest, d * 0.25f) * 2.0f * 0.85f;
			break;
		}
		case LayoutKind::Snake:
		case LayoutKind::Line:
		case LayoutKind::Grid:
		{
			int cols = n;
			if (p.layout != LayoutKind::Line)
				cols = p.layout_columns > 0 ? p.layout_columns : std::max(2, (int)std::ceil(std::sqrt((float)n)));
			// the S path goes back on every other row
			auto column = [&](int i) { return p.layout == LayoutKind::Snake && i / cols % 2 == 1 ? cols - 1 - i % cols : i % cols; };
			// a column is as wide, and a row as high, as its largest slide
			std::vector<float> wide(std::max(cols, 1), 0.0f), high(n ? (n - 1) / cols + 1 : 1, 0.0f);
			for (int i = 0; i < n; i++)
			{
				wide[column(i)] = std::max(wide[column(i)], l.room(i));
				high[i / cols] = std::max(high[i / cols], l.room(i));
			}
			auto places = [&](const std::vector<float>& sizes) {
				std::vector<float> out(sizes.size(), 0.0f);
				for (size_t k = 1; k < sizes.size(); k++)
					out[k] = out[k - 1] + gap * (sizes[k - 1] + sizes[k]) * 0.5f;
				return out;
			};
			const std::vector<float> xs = places(wide), ys = places(high);
			for (int i = 0; i < n; i++)
				l.centers.push_back(ImVec2(xs[column(i)], ys[i / cols]));
			for (int i = 0; i + 1 < n; i++)
			{
				const ImVec2 a = l.centers[i], b = l.centers[i + 1];
				if (p.layout == LayoutKind::Snake && (i + 1) % cols == 0)
				{
					// end of a row: half turn outside the row, from the top of the circle to its bottom
					const float r = (b.y - a.y) * 0.5f;
					const bool right = (i / cols) % 2 == 0;
					add_arc(l.links, ImVec2(a.x, (a.y + b.y) * 0.5f), r, -pi * 0.5f, right ? pi * 0.5f : -pi * 1.5f, cut ? edge_angle(cuts[i] * 2.0f, r) : 0.0f,
						cut ? edge_angle(cuts[i + 1] * 2.0f, r) : 0.0f);
				}
				else if (p.layout != LayoutKind::Grid || (i + 1) % cols != 0)
					add_segment(l.links, a, b, cuts[i], cuts[i + 1]);			// the grid links the slides of a row only
			}
			break;
		}
		case LayoutKind::Rectangle:
		{
			// around a square or a wider rectangle, clockwise from the top left: across + down - 2 is half its places
			const int sum = (n + 1) / 2 + 2, down = n < 4 ? 1 : sum / 2, across = n < 4 ? n : sum - down;
			const float pitch = gap * widest;
			for (int i = 0; i < n; i++)
			{
				int x = i, y = 0;
				if (i >= across)
				{
					const int right = i - across + 1;				// places below the top right corner
					if (right < down)
						x = across - 1, y = right;
					else if (const int bottom = right - down + 1; bottom < across)
						x = across - 1 - bottom, y = down - 1;
					else
						x = 0, y = down - 1 - (bottom - across + 1);
				}
				l.centers.push_back(ImVec2(x * pitch, y * pitch));
			}
			for (int i = 0; n > 1 && i < n; i++)
				if (i + 1 < n || n > 3)
					add_segment(l.links, l.centers[i], l.centers[(i + 1) % n], cuts[i], cuts[(i + 1) % n]);
			// the title stands inside when there is room for it
			if (across > 2 && down > 2)
			{
				l.title_center = ImVec2((across - 1) * pitch * 0.5f, (down - 1) * pitch * 0.5f);
				l.title_room = ((across - 1) * pitch - d * widest) * 0.85f;
			}
			break;
		}
		case LayoutKind::Star:
			place_stars(p, slides, l, gap / d, cuts);
			break;
		case LayoutKind::Spiral:
			place_spiral(l, n, gap / d, cuts);
			break;
		case LayoutKind::Tree:
			place_tree(p, slides, l, n, gap / d, cuts);
			break;
		case LayoutKind::Nested:
			place_nested(slides, l, n);
			l.links_over_slides = false;
			break;
		case LayoutKind::Free:
		{
			// a slide not placed yet goes to the right of the previous one
			ImVec2 last(-gap, 0.0f);
			for (const model::Slide& s : p.slides)
			{
				last = s.placed ? ImVec2(s.x, s.y) : ImVec2(last.x + gap, last.y);
				l.centers.push_back(last);
			}
			// from centre to centre under the slides: a link may cross others on its way
			l.links_over_slides = false;
			if (p.free_links)
				for (int i = 0; i + 1 < n; i++)
					add_segment(l.links, l.centers[i], l.centers[i + 1], p.slide_shape == model::SlideShape::None ? cuts[i] : 0.0f,
						p.slide_shape == model::SlideShape::None ? cuts[i + 1] : 0.0f);
			break;
		}
		}

		// Restore original indices before computing bounds and explicit links.
		const int total = (int)p.slides.size();
		if (n != total)
		{
			const auto centers = std::move(l.centers);
			const auto scales = std::move(l.scales);
			const auto turns = std::move(l.turns);
			l.centers.clear(), l.scales.clear(), l.turns.clear(), l.hidden.clear();
			size_t linked = 0;
			for (const model::Slide& s : p.slides)
			{
				if (s.free_placement)
				{
					l.centers.emplace_back(s.x, s.y);
					l.scales.push_back(s.scale);
					l.turns.push_back(s.angle * pi / 180.0f);
					l.largest = std::max(l.largest, s.scale);
				}
				else
				{
					const size_t index = linked++;
					l.centers.push_back(centers[index]);
					l.scales.push_back(scales[index]);
					l.turns.push_back(turns[index]);
				}
				l.hidden.push_back(s.hidden);
			}
		}

		l.bounds_min = l.kind == LayoutKind::Wheel ? ImVec2(-l.radius * 0.5f, -l.radius * 0.5f) : ImVec2(FLT_MAX, FLT_MAX);
		l.bounds_max = l.kind == LayoutKind::Wheel ? ImVec2(l.radius * 0.5f, l.radius * 0.5f) : ImVec2(-FLT_MAX, -FLT_MAX);
		for (int i = 0; i < total; i++)
		{
			// a turned rectangle of another size is held by the circle around it
			const ImVec2 s = l.size(i), c = l.centers[i];
			const bool turned = l.turns[i] != 0.0f && (s.x != d || s.y != d);
			const float round = std::hypot(s.x, s.y) * 0.5f * l.scales[i], each = 0.5f * l.room(i);
			const ImVec2 half(turned ? round : s.x * each, turned ? round : s.y * each), lo(c.x - half.x, c.y - half.y), hi(c.x + half.x, c.y + half.y);
			l.bounds_min = ImVec2(std::min(l.bounds_min.x, lo.x), std::min(l.bounds_min.y, lo.y));
			l.bounds_max = ImVec2(std::max(l.bounds_max.x, hi.x), std::max(l.bounds_max.y, hi.y));
		}
		for (int i = 0; i < total; i++)
			for (int k = 0; k < (int)p.slides[i].links.size(); k++)
			{
				const int to = p.slide_of(p.slides[i].links[k].to);
				if (to < 0 || to == i)
					continue;
				l.joins.push_back({ i, to, k, p.slides[i].links[k].bend });
				for (const std::vector<ImVec2>& line : l.join_path(l.joins.back(), false))
					for (const ImVec2& q : line)
					{
						l.bounds_min = ImVec2(std::min(l.bounds_min.x, q.x), std::min(l.bounds_min.y, q.y));
						l.bounds_max = ImVec2(std::max(l.bounds_max.x, q.x), std::max(l.bounds_max.y, q.y));
					}
			}
		if (total == 0)
			l.bounds_min = ImVec2(-d * 0.5f, -d * 0.5f), l.bounds_max = ImVec2(d * 0.5f, d * 0.5f);
		l.title_size = d * 0.25f;
		if (l.kind != LayoutKind::Wheel && l.title_room <= 0.0f)
		{
			// above the slides, as wide as them
			l.title_room = std::max(l.bounds_max.x - l.bounds_min.x, d) * 0.85f;
			l.title_center = ImVec2((l.bounds_min.x + l.bounds_max.x) * 0.5f, l.bounds_min.y - d * 0.3f);
			if (!p.title.empty())
				l.bounds_min.y -= d * 0.5f;
		}
		return l;
	}

	int Layout::slide_at(const ImVec2& p) const
	{
		for (int i = (int)centers.size() - 1; i >= 0; i--)
		{
			if (i < (int)hidden.size() && hidden[i])
				continue;
			const ImVec2 q = to_slide(i, p);
			const float dx = q.x - centers[i].x, dy = q.y - centers[i].y;
			const float w = size(i).x * 0.5f, h = size(i).y * 0.5f;
			if (shape_of(i) == model::SlideShape::Disc ? dx * dx + dy * dy <= h * h : std::fabs(dx) <= w && std::fabs(dy) <= h)
				return i;
		}
		return -1;
	}

	// Corners of a widget with its rotation, from the top left one, clockwise
	void Layout::widget_corners(int slide, const model::Rect& frame, float degrees, ImVec2 out[4]) const
	{
		const ImVec2 c = widget_center(slide, frame);
		const float a = degrees * pi / 180.0f, cs = std::cos(a), sn = std::sin(a);
		const float hw = frame.w * 0.5f, hh = frame.h * 0.5f;
		const ImVec2 local[4] = { ImVec2(-hw, -hh), ImVec2(hw, -hh), ImVec2(hw, hh), ImVec2(-hw, hh) };
		for (int k = 0; k < 4; k++)
			out[k] = ImVec2(c.x + local[k].x * cs - local[k].y * sn, c.y + local[k].x * sn + local[k].y * cs);
	}

	int Layout::widget_at(const model::Presentation& p, int slide, const ImVec2& point, bool connectors) const
	{
		const ImVec2 world = to_slide(slide, point);
		const auto& widgets = p.slides[slide].widgets;
		for (int i = (int)widgets.size() - 1; i >= 0; i--)
		{
			// the point in the axes of the widget, from its centre
			const model::Widget& w = *widgets[i];
			if (w.hidden || w.unbuilt)
				continue;
			const model::Widget::Place place = w.place();
			const ImVec2 c = widget_center(slide, place.frame);
			if (model::is_connector(w))
			{
				// its frame holds what it goes around: only its line counts
				const auto& s = static_cast<const model::ShapeWidget&>(w);
				const ImVec2 o = widget_min(slide, w.frame);
				const float reach = std::max(s.stroke_width * 0.5f, 12.0f);
				for (size_t k = 1; connectors && k < s.points.size(); k++)
				{
					const ImVec2 p0(o.x + s.points[k - 1].x * w.frame.w, o.y + s.points[k - 1].y * w.frame.h);
					const ImVec2 p1(o.x + s.points[k].x * w.frame.w, o.y + s.points[k].y * w.frame.h);
					const float ux = p1.x - p0.x, uy = p1.y - p0.y, vx = world.x - p0.x, vy = world.y - p0.y;
					const float t = std::clamp((vx * ux + vy * uy) / std::max(ux * ux + uy * uy, 1e-6f), 0.0f, 1.0f);
					if (std::hypot(vx - ux * t, vy - uy * t) <= reach)
						return i;
				}
				continue;
			}
			const float a = -place.angle * pi / 180.0f, cs = std::cos(a), sn = std::sin(a);
			const float dx = world.x - c.x, dy = world.y - c.y;
			const float lx = dx * cs - dy * sn, ly = dx * sn + dy * cs;
			if (std::fabs(lx) <= w.frame.w * 0.5f && std::fabs(ly) <= w.frame.h * 0.5f)
				return i;
		}
		return -1;
	}
}
