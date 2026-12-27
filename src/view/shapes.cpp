// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/shapes.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace view
{
	static constexpr float pi = 3.14159265358979f;

	using Points = std::vector<ImVec2>;

	// Arc of ellipse, angles in radians, clockwise on the screen when a1 > a0; both ends included
	static void add_arc(Points& out, const ImVec2& c, float rx, float ry, float a0, float a1)
	{
		const float r = std::max(rx, ry);
		if (r < 0.01f)
		{
			out.push_back(c);
			return;
		}
		const int n = std::clamp((int)(std::fabs(a1 - a0) * std::sqrt(r) * 0.8f), 4, 96);
		for (int i = 0; i <= n; i++)
		{
			const float a = a0 + (a1 - a0) * i / n;
			out.push_back(ImVec2(c.x + rx * std::cos(a), c.y + ry * std::sin(a)));
		}
	}

	// Rounded rectangle, without its bottom edge, from the bottom left corner to the bottom right one
	static void add_rounded(Points& out, float w, float h, float r)
	{
		r = std::clamp(r, 0.0f, std::min(w, h) * 0.5f);
		add_arc(out, ImVec2(r, h - r), r, r, pi * 0.5f, pi);
		add_arc(out, ImVec2(r, r), r, r, pi, pi * 1.5f);
		add_arc(out, ImVec2(w - r, r), r, r, pi * 1.5f, pi * 2.0f);
		add_arc(out, ImVec2(w - r, h - r), r, r, 0.0f, pi * 0.5f);
	}

	// Stretches the points so that they fill the rectangle 0 0 w h
	static void fit(Points& points, float w, float h)
	{
		ImVec2 lo(FLT_MAX, FLT_MAX), hi(-FLT_MAX, -FLT_MAX);
		for (const ImVec2& p : points)
			lo = ImVec2(std::min(lo.x, p.x), std::min(lo.y, p.y)), hi = ImVec2(std::max(hi.x, p.x), std::max(hi.y, p.y));
		for (ImVec2& p : points)
			p = ImVec2((p.x - lo.x) / (hi.x - lo.x) * w, (p.y - lo.y) / (hi.y - lo.y) * h);
	}

	// Puffs between points spread around an ellipse
	static Points cloud(float w, float h)
	{
		static const float angles[] = { 0.05f, 0.19f, 0.31f, 0.45f, 0.57f, 0.69f, 0.82f, 0.93f };	// turns, clockwise from the right
		const int n = IM_ARRAYSIZE(angles);
		Points out;
		for (int i = 0; i < n; i++)
		{
			const float t0 = angles[i] * 2.0f * pi, t1 = (i + 1 < n ? angles[i + 1] : angles[0] + 1.0f) * 2.0f * pi;
			const ImVec2 p(std::cos(t0) * w, std::sin(t0) * h), q(std::cos(t1) * w, std::sin(t1) * h);
			const ImVec2 c((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f);
			const float r = std::hypot(q.x - p.x, q.y - p.y) * 0.5f, start = std::atan2(p.y - c.y, p.x - c.x);
			add_arc(out, c, r, r, start, start + pi);
		}
		fit(out, w, h);
		return out;
	}

	// Parametric curve of a heart
	static Points heart(float w, float h)
	{
		Points out;
		const int n = 96;
		for (int i = 0; i < n; i++)
		{
			const float t = 2.0f * pi * i / n, s = std::sin(t);
			out.push_back(ImVec2(16.0f * s * s * s, -(13.0f * std::cos(t) - 5.0f * std::cos(2.0f * t) - 2.0f * std::cos(3.0f * t) - std::cos(4.0f * t))));
		}
		fit(out, w, h);
		return out;
	}

	std::vector<Outline> shape_outlines(const model::ShapeWidget& s, const ImVec2& a, const ImVec2& b, float scale)
	{
		using Kind = model::ShapeWidget::Kind;
		const float w = std::max(b.x - a.x, 0.01f), h = std::max(b.y - a.y, 0.01f), cx = w * 0.5f, cy = h * 0.5f;
		const float ratio = std::clamp(s.ratio, 0.0f, 1.0f);
		std::vector<Outline> out(1);
		if (s.kind >= Kind::Resistor && s.kind <= Kind::Tank)
		{
			// strokes of a symbol, in fractions of the frame
			out.clear();
			auto line = [&](std::initializer_list<ImVec2> points)
			{
				Outline o;
				o.closed = false;
				for (const ImVec2& q : points)
					o.points.push_back(ImVec2(a.x + q.x * w, a.y + q.y * h));
				out.push_back(std::move(o));
			};
			auto round = [&](float x, float y, float rx, float ry, float from, float to)
			{
				Outline o;
				o.closed = false;
				add_arc(o.points, ImVec2(a.x + x * w, a.y + y * h), rx, ry, from, to);
				out.push_back(std::move(o));
			};
			switch (s.kind)
			{
			case Kind::Resistor:
				line({ { 0, 0.5f }, { 0.2f, 0.5f } });
				line({ { 0.2f, 0.25f }, { 0.8f, 0.25f }, { 0.8f, 0.75f }, { 0.2f, 0.75f }, { 0.2f, 0.25f } });
				line({ { 0.8f, 0.5f }, { 1, 0.5f } });
				break;
			case Kind::Capacitor:
				line({ { 0, 0.5f }, { 0.44f, 0.5f } });
				line({ { 0.44f, 0.1f }, { 0.44f, 0.9f } });
				line({ { 0.56f, 0.1f }, { 0.56f, 0.9f } });
				line({ { 0.56f, 0.5f }, { 1, 0.5f } });
				break;
			case Kind::Inductor:
				line({ { 0, 0.5f }, { 0.2f, 0.5f } });
				for (int i = 0; i < 4; i++)
					round(0.275f + 0.15f * i, 0.5f, 0.075f * w, 0.3f * h, pi, 2.0f * pi);
				line({ { 0.8f, 0.5f }, { 1, 0.5f } });
				break;
			case Kind::Diode:
				line({ { 0, 0.5f }, { 1, 0.5f } });
				line({ { 0.35f, 0.15f }, { 0.65f, 0.5f }, { 0.35f, 0.85f }, { 0.35f, 0.15f } });
				line({ { 0.65f, 0.15f }, { 0.65f, 0.85f } });
				break;
			case Kind::Ground:
				line({ { 0.5f, 0 }, { 0.5f, 0.55f } });
				line({ { 0.15f, 0.55f }, { 0.85f, 0.55f } });
				line({ { 0.28f, 0.75f }, { 0.72f, 0.75f } });
				line({ { 0.4f, 0.95f }, { 0.6f, 0.95f } });
				break;
			case Kind::Source:
			{
				const float r = std::min(w * 0.3f, h * 0.45f);
				line({ { 0, 0.5f }, { 0.5f - r / w, 0.5f } });
				round(0.5f, 0.5f, r, r, 0.0f, 2.0f * pi);
				line({ { 0.5f + r / w, 0.5f }, { 1, 0.5f } });
				line({ { 0.5f - r * 0.55f / w, 0.5f }, { 0.5f - r * 0.15f / w, 0.5f } });
				line({ { 0.5f + r * 0.15f / w, 0.5f }, { 0.5f + r * 0.55f / w, 0.5f } });
				line({ { 0.5f + r * 0.35f / w, 0.5f - r * 0.2f / h }, { 0.5f + r * 0.35f / w, 0.5f + r * 0.2f / h } });
				break;
			}
			case Kind::Switch:
				line({ { 0, 0.7f }, { 0.3f, 0.7f }, { 0.68f, 0.2f } });
				line({ { 0.7f, 0.7f }, { 1, 0.7f } });
				break;
			case Kind::Valve:
				line({ { 0, 0.5f }, { 0.2f, 0.5f } });
				line({ { 0.2f, 0.2f }, { 0.8f, 0.8f }, { 0.8f, 0.2f }, { 0.2f, 0.8f }, { 0.2f, 0.2f } });
				line({ { 0.8f, 0.5f }, { 1, 0.5f } });
				break;
			case Kind::Pump:
			{
				const float r = std::min(w * 0.3f, h * 0.45f);
				line({ { 0, 0.5f }, { 0.5f - r / w, 0.5f } });
				round(0.5f, 0.5f, r, r, 0.0f, 2.0f * pi);
				line({ { 0.5f - r * 0.5f / w, 0.5f - r * 0.86f / h }, { 0.5f + r / w, 0.5f }, { 0.5f - r * 0.5f / w, 0.5f + r * 0.86f / h } });
				line({ { 0.5f + r / w, 0.5f }, { 1, 0.5f } });
				break;
			}
			default:	// tank
				line({ { 0.15f, 0.05f }, { 0.15f, 0.95f }, { 0.85f, 0.95f }, { 0.85f, 0.05f } });
				line({ { 0.15f, 0.4f }, { 0.85f, 0.4f } });
				line({ { 0, 0.85f }, { 0.15f, 0.85f } });
				line({ { 0.85f, 0.85f }, { 1, 0.85f } });
				break;
			}
			return out;
		}
		Points& p = out[0].points;
		switch (s.kind)
		{
		case Kind::Line:
		case Kind::Arrow:
		case Kind::DoubleArrow:
		case Kind::Freehand:
			return {};
		case Kind::Rectangle:
			if (s.radius > 0.0f)
				add_rounded(p, w, h, s.radius * scale);
			else
				p = { { 0, 0 }, { w, 0 }, { w, h }, { 0, h } };
			break;
		case Kind::Ellipse:
			add_arc(p, ImVec2(cx, cy), cx, cy, 0.0f, 2.0f * pi);
			p.pop_back();
			break;
		case Kind::TArrow:
		case Kind::FourWayArrow:
		case Kind::YArrow:
		case Kind::ThreeWayArrow:
		{
			const float size = std::min(w, h);
			const float half = size * s.arrow_thickness / 200.0f;
			const float adjust = s.arrowhead_size / 100.0f;
			const float head = half + size * (0.04f + 0.10f * adjust);
			const bool tee = s.kind == Kind::TArrow, fork = s.kind == Kind::YArrow, three_way = s.kind == Kind::ThreeWayArrow;
			const float length = size * (0.07f + 0.10f * adjust);
			const float y = tee ? head : three_way ? h - head : cy;
			const ImVec2 cardinal[] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
			const float sin60 = std::sqrt(3.0f) * 0.5f;
			const ImVec2 diagonal[] = { { -sin60, -0.5f }, { sin60, -0.5f }, { 0, 1 } };
			const ImVec2* directions = fork ? diagonal : cardinal;
			const float head_length = fork ? std::max(length, head / (2.0f * sin60)) : length;
			// The diagonal tips and both shoulders must fit inside the frame.
			const float diagonal_reach = std::min(cx / sin60, 2.0f * (y - sin60 * head) + head_length);
			const float reach[] = { fork ? diagonal_reach : y, fork ? diagonal_reach : cx, h - y, cx };
			const float hub = fork ? half / (2.0f * sin60) : half;
			// Walk the perimeter from arm to arm, starting at each corner of the hub.
			for (int i = 0; i < (fork ? 3 : 4); i++)
			{
				const ImVec2 d = directions[i];
				const auto point = [cx, y, d](float along, float across) {
					return ImVec2(cx + d.x * along - d.y * across, y + d.y * along + d.x * across);
				};
				p.push_back(point(hub, -half));
				if ((tee && i == 0) || (three_way && i == 2))
					continue;
				if ((tee || fork) && i == 2)
				{
					p.push_back(point(reach[i], -half));
					p.push_back(point(reach[i], half));
					continue;
				}
				const float base = reach[i] - head_length;
				p.insert(p.end(), { point(base, -half), point(base, -head), point(reach[i], 0),
					point(base, head), point(base, half) });
			}
			break;
		}
		case Kind::ElbowArrow:
		case Kind::UTurnArrow:
		{
			const float shaft = std::min(w, h) * s.arrow_thickness / 100.0f;
			const float half = shaft * 0.5f, head = shaft * 0.75f;
			const float axis = w - head;
			const float head_length = std::clamp(shaft * 1.1f, h * 0.13f, h * 0.34f);
			const bool turn_back = s.kind == Kind::UTurnArrow;
			const float width_limit = turn_back ? (axis - half - shaft) * 0.5f : axis - half;
			const float radius = std::min(width_limit, h - head_length - shaft) * s.bend_radius * 0.009f;
			const float outer = radius + shaft;
			if (turn_back)
			{
				const ImVec2 left(outer, outer), right(axis - half - radius, outer);
				const float base = h - head_length;
				p.push_back(ImVec2(0, h));
				add_arc(p, left, outer, outer, pi, pi * 1.5f);
				add_arc(p, right, outer, outer, pi * 1.5f, pi * 2.0f);
				p.insert(p.end(), { { axis + half, base }, { w, base }, { axis, h },
					{ axis - head, base }, { axis - half, base } });
				add_arc(p, right, radius, radius, 0.0f, -pi * 0.5f);
				add_arc(p, left, radius, radius, -pi * 0.5f, -pi);
				p.push_back(ImVec2(shaft, h));
			}
			else
			{
				const ImVec2 bend(axis - half - radius, h - outer);
				p.push_back(ImVec2(0, h - shaft));
				add_arc(p, bend, radius, radius, pi * 0.5f, 0.0f);
				p.insert(p.end(), { { axis - half, head_length }, { axis - head, head_length }, { axis, 0 },
					{ w, head_length }, { axis + half, head_length } });
				add_arc(p, bend, outer, outer, 0.0f, pi * 0.5f);
				p.push_back(ImVec2(0, h));
			}
			break;
		}
		case Kind::CurvedArrow:
		case Kind::CircularArrow:
		{
			const ImVec2 center(cx, cy);
			const float start = s.arc_start * pi / 180.0f, sweep = s.arc_sweep * pi / 180.0f;
			const float tip = start + sweep;
			const float shaft = s.arrow_thickness / 100.0f;
			const float head = shaft * 1.5f;
			const float shoulder = tip - std::min(sweep * 0.4f, 0.14f + shaft * 0.65f);
			const auto point = [cx, cy](float radius, float angle) {
				return ImVec2(cx + cx * radius * std::cos(angle), cy + cy * radius * std::sin(angle));
			};
			// A single contour follows the outer shaft, the head and the inner shaft.
			add_arc(p, center, cx * (1.0f - shaft * 0.25f), cy * (1.0f - shaft * 0.25f), start, shoulder);
			p.push_back(point(1.0f, shoulder));
			p.push_back(point(1.0f - head * 0.5f, tip));
			p.push_back(point(1.0f - head, shoulder));
			add_arc(p, center, cx * (1.0f - shaft * 1.25f), cy * (1.0f - shaft * 1.25f), shoulder, start);
			break;
		}
		case Kind::Arc:
		case Kind::Sector:
		case Kind::Ring:
		{
			const ImVec2 center(cx, cy);
			const float start = s.arc_start * pi / 180.0f, end = start + s.arc_sweep * pi / 180.0f;
			const bool full = s.arc_sweep >= 360.0f;
			add_arc(p, center, cx, cy, start, end);
			if (s.kind == Kind::Arc)
				out[0].closed = false;
			else
			{
				if (full && p.size() > 1)
					p.pop_back();
				if (s.kind == Kind::Ring)
				{
					const float inner = 1.0f - s.ring_thickness / 100.0f;
					if (full)
					{
						Outline hole;
						add_arc(hole.points, center, cx * inner, cy * inner, end, start);
						if (hole.points.size() > 1)
						{
							hole.points.pop_back();
							out.push_back(std::move(hole));
						}
					}
					else
						add_arc(p, center, cx * inner, cy * inner, end, start);
				}
				else if (!full)
					p.push_back(center);
			}
			break;
		}
		case Kind::Triangle:
			p = { { ratio * w, 0 }, { w, h }, { 0, h } };
			break;
		case Kind::Diamond:
			p = { { cx, 0 }, { w, cy }, { cx, h }, { 0, cy } };
			break;
		case Kind::Parallelogram:
		{
			const float d = ratio * w;
			p = { { d, 0 }, { w, 0 }, { w - d, h }, { 0, h } };
			break;
		}
		case Kind::Trapezoid:
		{
			const float d = ratio * cx;
			p = { { d, 0 }, { w - d, 0 }, { w, h }, { 0, h } };
			break;
		}
		case Kind::RegularPolygon:
		case Kind::Star:
		{
			const bool star = s.kind == Kind::Star;
			const int n = std::clamp(s.sides, 3, 60) * (star ? 2 : 1);
			for (int i = 0; i < n; i++)
			{
				const float t = 2.0f * pi * i / n, r = star && i % 2 ? ratio : 1.0f;
				p.push_back(ImVec2(cx + cx * r * std::sin(t), cy - cy * r * std::cos(t)));
			}
			break;
		}
		case Kind::Cross:
		{
			const float t = ratio * std::min(w, h) * 0.5f, l = cx - t, r = cx + t, u = cy - t, d = cy + t;
			p = { { l, 0 }, { r, 0 }, { r, u }, { w, u }, { w, d }, { r, d }, { r, h }, { l, h }, { l, d }, { 0, d }, { 0, u }, { l, u } };
			break;
		}
		case Kind::BlockArrow:
		{
			const float x = w - std::min(ratio * h, w * 0.75f), u = h * 0.25f, d = h * 0.75f;
			p = { { 0, u }, { x, u }, { x, 0 }, { w, cy }, { x, h }, { x, d }, { 0, d } };
			break;
		}
		case Kind::BlockDoubleArrow:
		{
			const float l = std::min(ratio * h, w * 0.35f), r = w - l, u = h * 0.25f, d = h * 0.75f;
			p = { { 0, cy }, { l, 0 }, { l, u }, { r, u }, { r, 0 }, { w, cy }, { r, h }, { r, d }, { l, d }, { l, h } };
			break;
		}
		case Kind::Chevron:
		{
			const float d = std::min(ratio * h, w);
			p = { { 0, 0 }, { w - d, 0 }, { w, cy }, { w - d, h }, { 0, h }, { d, cy } };
			break;
		}
		case Kind::Bubble:
		{
			// the tail starts from the bottom edge, between the rounded corners, and points to the bottom of the frame
			const float body = h * 0.78f, r = std::clamp(s.radius * scale, 0.0f, std::min(w, body) * 0.5f);
			const float base = std::min(w * 0.16f, w - 2.0f * r), x = std::clamp((ratio * 0.6f + 0.2f) * w, r + base * 0.5f, w - r - base * 0.5f);
			add_rounded(p, w, body, r);
			p.push_back(ImVec2(x + base * 0.5f, body));
			p.push_back(ImVec2(ratio * w, h));
			p.push_back(ImVec2(x - base * 0.5f, body));
			break;
		}
		case Kind::Cloud:
			p = cloud(w, h);
			break;
		case Kind::Heart:
			p = heart(w, h);
			break;
		case Kind::Cylinder:
		{
			const float r = ratio * cy;
			add_arc(p, ImVec2(cx, r), cx, r, pi, 2.0f * pi);
			add_arc(p, ImVec2(cx, h - r), cx, r, 0.0f, pi);
			Outline rim;
			rim.closed = false;
			add_arc(rim.points, ImVec2(cx, r), cx, r, pi, 0.0f);
			out.push_back(std::move(rim));
			break;
		}
		case Kind::Brace:
		{
			const float r = std::min(cx, h * 0.25f);
			out[0].closed = false;
			add_arc(p, ImVec2(w, r), w - cx, r, pi * 1.5f, pi);
			add_arc(p, ImVec2(0, cy - r), cx, r, 0.0f, pi * 0.5f);
			add_arc(p, ImVec2(0, cy + r), cx, r, pi * 1.5f, pi * 2.0f);
			add_arc(p, ImVec2(w, h - r), w - cx, r, pi, pi * 0.5f);
			break;
		}
		}
		for (Outline& o : out)
			for (ImVec2& q : o.points)
				q = ImVec2(q.x + a.x, q.y + a.y);
		return out;
	}

	ImVec4 shape_text_box(const model::ShapeWidget& s)
	{
		using Kind = model::ShapeWidget::Kind;
		const float ratio = std::clamp(s.ratio, 0.0f, 1.0f);
		switch (s.kind)
		{
		case Kind::Ellipse:
		case Kind::Cloud: return ImVec4(0.15f, 0.15f, 0.85f, 0.85f);
		case Kind::Triangle: return ImVec4(ratio * 0.5f, 0.5f, 0.5f + ratio * 0.5f, 0.97f);
		case Kind::Diamond: return ImVec4(0.2f, 0.25f, 0.8f, 0.75f);
		case Kind::Parallelogram:
		{
			const float d = std::min(ratio, 0.4f);
			return ImVec4(d, 0.04f, 1.0f - d, 0.96f);
		}
		case Kind::Trapezoid: return ImVec4(ratio * 0.35f, 0.04f, 1.0f - ratio * 0.35f, 0.96f);
		case Kind::RegularPolygon: return ImVec4(0.14f, 0.18f, 0.86f, 0.82f);
		case Kind::Star: return ImVec4(0.27f, 0.3f, 0.73f, 0.72f);
		case Kind::Heart: return ImVec4(0.16f, 0.16f, 0.84f, 0.64f);
		case Kind::BlockArrow: return ImVec4(0.04f, 0.25f, 0.86f, 0.75f);
		case Kind::BlockDoubleArrow: return ImVec4(0.14f, 0.25f, 0.86f, 0.75f);
		case Kind::Chevron: return ImVec4(0.2f, 0.04f, 0.86f, 0.96f);
		case Kind::Bubble: return ImVec4(0.05f, 0.04f, 0.95f, 0.74f);
		case Kind::Cylinder: return ImVec4(0.05f, std::min(ratio, 0.8f), 0.95f, 1.0f - ratio * 0.15f);
		default: return ImVec4(0.04f, 0.04f, 0.96f, 0.96f);
		}
	}

	// Points too close to the former one give joins in wrong directions
	static Points without_duplicates(const Points& points, bool closed)
	{
		Points out;
		for (const ImVec2& p : points)
			if (out.empty() || std::fabs(p.x - out.back().x) + std::fabs(p.y - out.back().y) > 0.02f)
				out.push_back(p);
		while (closed && out.size() > 1 && std::fabs(out[0].x - out.back().x) + std::fabs(out[0].y - out.back().y) <= 0.02f)
			out.pop_back();
		return out;
	}

	void fill_path(ImDrawList* dl, std::vector<ImVec2> points, ImU32 color, bool smooth_edge)
	{
		points = without_duplicates(points, true);
		if (smooth_edge)
		{
			// points crowded at a corner would cross each other once moved by half a pixel
			Points spaced;
			for (const ImVec2& p : points)
				if (spaced.empty() || std::hypot(p.x - spaced.back().x, p.y - spaced.back().y) >= 2.0f)
					spaced.push_back(p);
			points = std::move(spaced);
		}
		if (points.size() < 3)
			return;
		// the antialiased edge is outside only when the points turn clockwise
		float area = 0.0f;
		for (size_t i = 0; i < points.size(); i++)
		{
			const ImVec2 p = points[i], q = points[(i + 1) % points.size()];
			area += p.x * q.y - q.x * p.y;
		}
		if (area < 0.0f)
			std::reverse(points.begin(), points.end());
		const ImDrawListFlags flags = dl->Flags;
		if (!smooth_edge)
			dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;
		dl->AddConcavePolyFilled(points.data(), (int)points.size(), color);
		dl->Flags = flags;
	}

	// Dashes and gaps proportional to the width, stretched so that a closed path joins up and an open one ends with a dash
	static void stroke_dashes(ImDrawList* dl, Points p, bool closed, ImU32 color, float width, bool dots)
	{
		static constexpr int max_dashes = 2000;
		p = without_duplicates(p, closed);
		if (p.size() < 2)
			return;
		if (closed)
			p.push_back(p[0]);
		float total = 0.0f;
		for (size_t i = 1; i < p.size(); i++)
			total += std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
		// the round ends add a width to a dash and take it from the gap
		float on = dots ? 0.0f : width * 2.0f, period = dots ? width * 2.0f : width * 5.0f;
		const int count = std::clamp((int)std::lround((closed ? total : total - on) / period), 1, max_dashes);
		period = (closed ? total : std::max(total - on, 0.0f)) / count;
		on = std::min(on, period * 0.5f);

		size_t i = 1;										// segment p[i - 1] p[i], which starts at the length `at`
		float at = 0.0f, length = std::hypot(p[1].x - p[0].x, p[1].y - p[0].y);
		// moves on to a length along the path, adds the corners passed to `passed`
		auto advance = [&](float to, Points* passed) {
			while (to > at + length && i + 1 < p.size())
			{
				if (passed)
					passed->push_back(p[i]);
				at += length;
				i++;
				length = std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
			}
			const float t = std::clamp((to - at) / length, 0.0f, 1.0f);
			return ImVec2(p[i - 1].x + (p[i].x - p[i - 1].x) * t, p[i - 1].y + (p[i].y - p[i - 1].y) * t);
		};
		for (int k = 0; k < count + (closed ? 0 : 1); k++)
		{
			const ImVec2 start = advance(k * period, nullptr);
			if (dots)
			{
				dl->AddCircleFilled(start, std::max(width * 0.5f, 0.7f), color);
				continue;
			}
			Points piece{ start };
			const ImVec2 end = advance(k * period + on, &piece);
			piece.push_back(end);
			stroke_path(dl, piece, false, color, width);
		}
	}

	// Line of constant width: the curves are smooth and the corners sharp
	void stroke_path(ImDrawList* dl, const std::vector<ImVec2>& path, bool closed, ImU32 color, float width, model::ShapeWidget::Dash dash)
	{
		if (dash != model::ShapeWidget::Dash::Solid)
		{
			stroke_dashes(dl, path, closed, color, width, dash == model::ShapeWidget::Dash::Dotted);
			return;
		}
		Points p = without_duplicates(path, closed);
		int n = (int)p.size();
		if (n < 2)
			return;
		if (n == 2)
			closed = false;
		// a corner turns by more than 25 degrees
		auto is_corner = [&](int i) {
			const ImVec2 u = p[(i + n - 1) % n], v = p[i], w = p[(i + 1) % n];
			const ImVec2 d(v.x - u.x, v.y - u.y), e(w.x - v.x, w.y - v.y);
			return d.x * e.x + d.y * e.y < 0.906f * std::hypot(d.x, d.y) * std::hypot(e.x, e.y);
		};
		if (closed)
		{
			int first = 0;
			while (first < n && !is_corner(first))
				first++;
			if (first == n)
			{
				dl->AddPolyline(p.data(), n, color, ImDrawFlags_Closed, width);
				return;
			}
			// opened at a corner
			std::rotate(p.begin(), p.begin() + first, p.end());
			p.push_back(p[0]);
		}
		const int last = (int)p.size() - 1;
		n = (int)p.size();
		auto cap = [&](const ImVec2& c) {
			if (width > 3.0f)
				dl->AddCircleFilled(c, width * 0.5f, color);
		};
		// a polyline from each corner to the next one
		for (int start = 0; start < last;)
		{
			int end = start + 1;
			while (end < last && !is_corner(end))
				end++;
			dl->AddPolyline(&p[start], end - start + 1, color, ImDrawFlags_None, width);
			cap(p[start]);
			start = end;
		}
		if (!closed)
			cap(p[last]);
	}

	// ---- Heads ----

	using Head = model::ShapeWidget::Head;

	static constexpr float head_aspect = 1.2f;			// width of a head over its length

	static float head_length(const model::ShapeWidget& s, float width)
	{
		return std::max(width * 3.5f, 6.0f) * s.head_size;
	}

	float head_width(const model::ShapeWidget& s, float width)
	{
		return s.has_heads() && (s.heads[0] != Head::None || s.heads[1] != Head::None) ? head_length(s, width) * head_aspect : 0.0f;
	}

	// Takes a length off the end of a path; returns the point where it ends then
	static ImVec2 shorten(Points& p, float length)
	{
		while (p.size() > 1)
		{
			const ImVec2 a = p[p.size() - 2], b = p.back();
			const float d = std::hypot(b.x - a.x, b.y - a.y);
			if (d > length)
			{
				p.back() = ImVec2(b.x + (a.x - b.x) * length / d, b.y + (a.y - b.y) * length / d);
				break;
			}
			if (p.size() == 2)
			{
				p.back() = a;
				break;
			}
			length -= d;
			p.pop_back();
		}
		return p.back();
	}

	void stroke_with_heads(ImDrawList* dl, std::vector<ImVec2> path, const model::ShapeWidget& s, ImU32 color, float width)
	{
		path = without_duplicates(path, false);
		if (path.size() < 2)
			return;
		float total = 0.0f;
		for (size_t i = 1; i < path.size(); i++)
			total += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
		const float length = std::min(head_length(s, width), total / 3.0f), half = length * head_aspect * 0.5f;
		for (int end = 1; end >= 0; end--)
		{
			if (s.heads[end] != Head::None)
			{
				if (end == 0)
					std::reverse(path.begin(), path.end());
				// the head looks along the part of the path it covers
				const ImVec2 tip = path.back();
				Points rest = path;
				const ImVec2 back = shorten(rest, length);
				const float d = std::max(std::hypot(tip.x - back.x, tip.y - back.y), 1e-3f);
				const ImVec2 u((tip.x - back.x) / d, (tip.y - back.y) / d);
				auto at = [&](float along, float across) { return ImVec2(tip.x - u.x * along - u.y * across, tip.y - u.y * along + u.x * across); };
				float covered = length * 0.9f;				// of the stroke, replaced by the head
				switch (s.heads[end])
				{
				case Head::Triangle:
					dl->AddTriangleFilled(tip, at(length, half), at(length, -half), color);
					break;
				case Head::Stealth:
					fill_path(dl, { tip, at(length, half), at(length * 0.7f, 0.0f), at(length, -half) }, color, true);
					covered = length * 0.65f;
					break;
				case Head::Open:
					stroke_path(dl, { at(length, half), tip, at(length, -half) }, false, color, width);
					covered = 0.0f;
					break;
				case Head::Circle:
					dl->AddCircleFilled(at(half * 0.8f, 0.0f), half * 0.8f, color);
					covered = half * 0.8f;
					break;
				case Head::Diamond:
					dl->AddQuadFilled(tip, at(half, half * 0.8f), at(half * 2.0f, 0.0f), at(half, -half * 0.8f), color);
					covered = half;
					break;
				case Head::Bar:
					stroke_path(dl, { at(0.0f, half), at(0.0f, -half) }, false, color, width);
					covered = 0.0f;
					break;
				default:
					break;
				}
				if (covered > 0.0f)
					shorten(path, covered);
				if (end == 0)
					std::reverse(path.begin(), path.end());
			}
		}
		stroke_path(dl, path, false, color, width, s.dash);
	}
}
