// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/layout.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace view
{
	static constexpr float pi = 3.14159265358979f;

	// Angle on each side of a slide centre where a circle of radius r through that centre meets the edge of the slide
	// (a chord of length d / 2): 2 asin(d / 4r)
	static float edge_angle(float diameter, float r)
	{
		return 2.0f * std::asin(std::min(1.0f, diameter / (4.0f * r)));
	}

	// Segment between two centres, shortened by `cut` at both ends; nothing when the slides overlap
	static void add_segment(std::vector<LinkPiece>& links, const ImVec2& a, const ImVec2& b, float cut)
	{
		const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
		if (len <= 2.0f * cut + 1e-3f)
			return;
		LinkPiece s;
		s.a = ImVec2(a.x + dx * cut / len, a.y + dy * cut / len);
		s.b = ImVec2(b.x - dx * cut / len, b.y - dy * cut / len);
		links.push_back(s);
	}

	// Arc from angle a0 to a1, both ends shortened by `cut` radians towards each other; nothing when they meet
	static void add_arc(std::vector<LinkPiece>& links, const ImVec2& c, float r, float a0, float a1, float cut)
	{
		const float dir = a1 >= a0 ? 1.0f : -1.0f;
		if (std::fabs(a1 - a0) <= 2.0f * cut)
			return;
		LinkPiece s;
		s.arc = true;
		s.c = c, s.r = r;
		s.a0 = a0 + dir * cut, s.a1 = a1 - dir * cut;
		links.push_back(s);
	}

	// Star layout. The first slide and every slide marked as a centre head a star: the slides that follow it, up to the next
	// centre, go around it on a circle. The centres are linked in a chain, and each is placed away from the ones before it,
	// at a direction that wanders from one to the next so the whole looks like a network rather than a grid. The slides of a
	// star keep clear of the directions of the links of their centre, so no link crosses a slide.
	static void place_stars(const model::Presentation& p, Layout& l, float gap, float cut_len)
	{
		const int n = (int)p.slides.size();
		const float d = p.slide_diameter, tau = 2.0f * pi;
		std::vector<int> hubs;							// slide index of each centre
		std::vector<std::vector<int>> arms;				// slides around each one
		for (int i = 0; i < n; i++)
		{
			if (i == 0 || p.slides[i].center)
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
		auto clearance = [&](float r) { return std::asin(std::min(1.0f, d * 0.65f / r)); };
		// radius of each star, from the number of its slides and the links that cut its circle
		std::vector<float> radius(stars), extent(stars);
		for (int k = 0; k < stars; k++)
		{
			const int m = (int)arms[k].size(), links = stars == 1 ? 0 : (k == 0 || k == stars - 1 ? 1 : 2);
			float r = p.wheel_radius;
			if (r <= 0.0f)
			{
				r = std::max(d * 1.3f, gap);
				for (int pass = 0; pass < 6 && m > 0; pass++)
				{
					const float free_angle = std::max(tau - links * 2.0f * clearance(r), 0.8f);
					const float step = std::min(free_angle / m, pi);
					r = std::max(d * 1.3f, m >= 2 ? gap / (2.0f * std::sin(step * 0.5f)) : gap);
				}
			}
			radius[k] = m > 0 ? r : 0.0f;
			extent[k] = radius[k] + d * 0.5f;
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
			const float half = clearance(radius[k]);
			// angles are measured from the start of the first blocked interval; the arcs left are the free ones
			std::vector<std::pair<float, float>> free_arcs;
			float origin = -pi * 0.5f;					// without link: from the top, clockwise
			if (blocked.empty())
				free_arcs.push_back({ 0.0f, tau });
			else
			{
				std::vector<std::pair<float, float>> cuts;
				origin = *std::min_element(blocked.begin(), blocked.end()) - half;
				for (float a : blocked)
				{
					float s = std::fmod(a - half - origin + 2.0f * tau, tau);
					cuts.push_back({ s, std::min(s + 2.0f * half, tau) });
				}
				std::sort(cuts.begin(), cuts.end());
				float cursor = 0.0f;
				for (const auto& c : cuts)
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
				add_segment(l.links, l.centers[hubs[k]], l.centers[i], cut_len);
			if (k + 1 < stars)
				add_segment(l.links, l.centers[hubs[k]], l.centers[hubs[k + 1]], cut_len);
		}
	}

	// Places the slides, the links between them and the title, in the units of the presentation
	Layout Layout::compute(const model::Presentation& p)
	{
		using model::LayoutKind;
		Layout l;
		l.kind = p.layout;
		l.shape = p.slide_shape;
		l.diameter = p.slide_diameter;
		l.links_over_slides = p.slide_shape == model::SlideShape::Disc;
		const float d = p.slide_diameter;
		const float gap = d * std::max(p.layout_spacing, 0.5f);		// between neighbour centres
		// the link is cut at the edge of a slide, except under a square, which hides it
		const bool cut = p.slide_shape != model::SlideShape::Square;
		const float cut_len = cut ? d * 0.5f : 0.0f;
		const int n = (int)p.slides.size();
		for (const model::Slide& s : p.slides)
			l.hidden.push_back(s.hidden);

		switch (p.layout)
		{
		case LayoutKind::Wheel:
		{
			// the centre keeps room for the title; chord between neighbours: 2 R sin(pi / n)
			const float min_radius = d * 1.3f;
			if (p.wheel_radius > 0.0f)
				l.radius = p.wheel_radius;
			else
				l.radius = n >= 2 ? std::max(min_radius, gap / (2.0f * std::sin(pi / n))) : min_radius;
			for (int i = 0; i < n; i++)
			{
				// angle from the top, clockwise (screen y goes down)
				const float a = 2.0f * pi * i / n;
				l.centers.push_back(ImVec2(l.radius * std::sin(a), -l.radius * std::cos(a)));
			}
			// arcs of the circle through the centres; slide i is at the screen angle i * step - pi / 2
			if (n >= 2)
			{
				const float step = 2.0f * pi / n, half = cut ? edge_angle(d, l.radius) : 0.0f;
				for (int i = 0; i < n; i++)
					add_arc(l.links, ImVec2(0.0f, 0.0f), l.radius, i * step - pi * 0.5f, (i + 1) * step - pi * 0.5f, half);
			}
			l.title_center = ImVec2(0.0f, 0.0f);
			l.title_room = std::max(l.radius - d * 0.5f, d * 0.25f) * 2.0f * 0.85f;
			break;
		}
		case LayoutKind::Snake:
		case LayoutKind::Line:
		case LayoutKind::Grid:
		{
			int cols = n;
			if (p.layout != LayoutKind::Line)
				cols = p.layout_columns > 0 ? p.layout_columns : std::max(2, (int)std::ceil(std::sqrt((float)n)));
			for (int i = 0; i < n; i++)
			{
				const int row = i / cols, col = i % cols;
				// the S path goes back on every other row
				const int x = p.layout == LayoutKind::Snake && row % 2 == 1 ? cols - 1 - col : col;
				l.centers.push_back(ImVec2(x * gap, row * gap));
			}
			for (int i = 0; i + 1 < n; i++)
			{
				const ImVec2 a = l.centers[i], b = l.centers[i + 1];
				if (p.layout == LayoutKind::Snake && (i + 1) % cols == 0)
				{
					// end of a row: half turn outside the row, from the top of the circle to its bottom
					const float r = gap * 0.5f, half = cut ? edge_angle(d, r) : 0.0f;
					const bool right = (i / cols) % 2 == 0;
					add_arc(l.links, ImVec2(a.x, (a.y + b.y) * 0.5f), r, -pi * 0.5f, right ? pi * 0.5f : -pi * 1.5f, half);
				}
				else if (p.layout != LayoutKind::Grid || (i + 1) % cols != 0)
					add_segment(l.links, a, b, cut_len);			// the grid links the slides of a row only
			}
			break;
		}
		case LayoutKind::Star:
			place_stars(p, l, gap, cut_len);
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
					add_segment(l.links, l.centers[i], l.centers[i + 1], p.slide_shape == model::SlideShape::None ? cut_len : 0.0f);
			break;
		}
		}

		l.bounds_min = l.kind == LayoutKind::Wheel ? ImVec2(-l.radius * 0.5f, -l.radius * 0.5f) : ImVec2(FLT_MAX, FLT_MAX);
		l.bounds_max = l.kind == LayoutKind::Wheel ? ImVec2(l.radius * 0.5f, l.radius * 0.5f) : ImVec2(-FLT_MAX, -FLT_MAX);
		for (int i = 0; i < n; i++)
		{
			const ImVec2 lo = l.slide_min(i), hi = l.slide_max(i);
			l.bounds_min = ImVec2(std::min(l.bounds_min.x, lo.x), std::min(l.bounds_min.y, lo.y));
			l.bounds_max = ImVec2(std::max(l.bounds_max.x, hi.x), std::max(l.bounds_max.y, hi.y));
		}
		if (n == 0)
			l.bounds_min = ImVec2(-d * 0.5f, -d * 0.5f), l.bounds_max = ImVec2(d * 0.5f, d * 0.5f);
		l.title_size = d * 0.25f;
		if (l.kind != LayoutKind::Wheel)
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
		const float h = diameter * 0.5f;
		for (int i = (int)centers.size() - 1; i >= 0; i--)
		{
			if (i < (int)hidden.size() && hidden[i])
				continue;
			const float dx = p.x - centers[i].x, dy = p.y - centers[i].y;
			if (shape == model::SlideShape::Disc ? dx * dx + dy * dy <= h * h : std::fabs(dx) <= h && std::fabs(dy) <= h)
				return i;
		}
		return -1;
	}

	// Corners of a widget with its rotation, from the top left one, clockwise
	void Layout::widget_corners(int slide, const model::Widget& w, ImVec2 out[4]) const
	{
		const ImVec2 c = widget_center(slide, w.frame);
		const float a = w.angle * pi / 180.0f, cs = std::cos(a), sn = std::sin(a);
		const float hw = w.frame.w * 0.5f, hh = w.frame.h * 0.5f;
		const ImVec2 local[4] = { ImVec2(-hw, -hh), ImVec2(hw, -hh), ImVec2(hw, hh), ImVec2(-hw, hh) };
		for (int k = 0; k < 4; k++)
			out[k] = ImVec2(c.x + local[k].x * cs - local[k].y * sn, c.y + local[k].x * sn + local[k].y * cs);
	}

	int Layout::widget_at(const model::Presentation& p, int slide, const ImVec2& world, bool connectors) const
	{
		const auto& widgets = p.slides[slide].widgets;
		for (int i = (int)widgets.size() - 1; i >= 0; i--)
		{
			// the point in the axes of the widget, from its centre
			const model::Widget& w = *widgets[i];
			if (w.hidden)
				continue;
			const ImVec2 c = widget_center(slide, w.frame);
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
			const float a = -w.angle * pi / 180.0f, cs = std::cos(a), sn = std::sin(a);
			const float dx = world.x - c.x, dy = world.y - c.y;
			const float lx = dx * cs - dy * sn, ly = dx * sn + dy * cs;
			if (std::fabs(lx) <= w.frame.w * 0.5f && std::fabs(ly) <= w.frame.h * 0.5f)
				return i;
		}
		return -1;
	}
}
