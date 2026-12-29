// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/connector.h"
#include "view/path.h"
#include "view/shapes.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace view
{
	using Shape = model::ShapeWidget;
	using Side = Shape::Side;

	static constexpr float stub = 40.0f;			// slide units: a bent connector leaves its widget by at least that

	// Outline of a widget around its centre, before its rotation
	static std::vector<ImVec2> outline(const model::Widget& w)
	{
		const model::Widget::Place place = w.place();
		const float hw = w.frame.w * 0.5f, hh = w.frame.h * 0.5f;
		std::vector<ImVec2> p;
		if (w.type() == model::WidgetType::Shape)
		{
			const auto& s = static_cast<const Shape&>(w);
			if (s.kind == Shape::Kind::Freehand && s.closed)
			{
				const size_t n = s.breaks.empty() ? s.points.size() : (size_t)s.breaks[0];
				for (size_t i = 0; i < n && i < s.points.size(); i++)
					p.push_back(ImVec2((s.points[i].x * 2.0f - 1.0f) * hw, (s.points[i].y * 2.0f - 1.0f) * hh));
				if (s.smooth)
					p = smoothed(p, true);
			}
			else if (s.is_closed())
				p = shape_outlines(s, ImVec2(-hw, -hh), ImVec2(hw, hh), 1.0f)[0].points;
		}
		if (p.size() < 3)
			p = { { -hw, -hh }, { hw, -hh }, { hw, hh }, { -hw, hh } };
		for (ImVec2& q : p)
		{
			const ImVec2 t = turned(q, place.angle);
			q = ImVec2(place.frame.x + hw + t.x, place.frame.y + hh + t.y);
		}
		return p;
	}

	ImVec2 border_point(const model::Widget& w, const ImVec2& d)
	{
		const model::Rect f = w.place().frame;
		const ImVec2 c(f.x + f.w * 0.5f, f.y + f.h * 0.5f);
		const std::vector<ImVec2> p = outline(w);
		float best = 0.0f;
		for (size_t i = 0; i < p.size(); i++)
		{
			const ImVec2 a(p[i].x - c.x, p[i].y - c.y), &q = p[(i + 1) % p.size()], e(q.x - p[i].x, q.y - p[i].y);
			const float cross = d.x * e.y - d.y * e.x;
			if (std::fabs(cross) < 1e-9f)
				continue;
			const float t = (a.x * e.y - a.y * e.x) / cross, u = (a.x * d.y - a.y * d.x) / cross;
			if (u >= 0.0f && u <= 1.0f)
				best = std::max(best, t);
		}
		return ImVec2(c.x + d.x * best, c.y + d.y * best);
	}

	// Direction in which a connector leaves a side; zero for an automatic side
	ImVec2 side_direction(Side side, float angle)
	{
		if (angle != 0.0f)
			return turned(side_direction(side), angle);
		switch (side)
		{
		case Side::Left: return ImVec2(-1.0f, 0.0f);
		case Side::Right: return ImVec2(1.0f, 0.0f);
		case Side::Top: return ImVec2(0.0f, -1.0f);
		case Side::Bottom: return ImVec2(0.0f, 1.0f);
		default: return ImVec2(0.0f, 0.0f);
		}
	}

	static bool is_symbol(const model::Widget& w)
	{
		if (w.type() != model::WidgetType::Shape)
			return false;
		const Shape::Kind kind = static_cast<const Shape&>(w).kind;
		return kind >= Shape::Kind::Resistor && kind <= Shape::Kind::Tank;
	}

	bool attach_point(const model::Widget& w, Side side, ImVec2& point)
	{
		if (!is_symbol(w))
		{
			point = border_point(w, side_direction(side, w.place().angle));
			return true;
		}
		// the ends of the strokes drawn by shape_outlines(), in fractions of the frame
		const Shape::Kind kind = static_cast<const Shape&>(w).kind;
		const float y = kind == Shape::Kind::Switch ? 0.7f : kind == Shape::Kind::Tank ? 0.85f : 0.5f;
		ImVec2 at;
		if (kind == Shape::Kind::Ground && side == Side::Top)
			at = ImVec2(0.5f, 0.0f);
		else if (kind != Shape::Kind::Ground && side == Side::Left)
			at = ImVec2(0.0f, y);
		else if (kind != Shape::Kind::Ground && side == Side::Right)
			at = ImVec2(1.0f, y);
		else
			return false;
		const ImVec2 t = turned(ImVec2((at.x - 0.5f) * w.frame.w, (at.y - 0.5f) * w.frame.h), w.place().angle);
		const model::Rect f = w.place().frame;
		point = ImVec2(f.x + f.w * 0.5f + t.x, f.y + f.h * 0.5f + t.y);
		return true;
	}

	// The side of the terminal of a symbol nearest to a point
	static Side nearest_terminal(const model::Widget& w, const ImVec2& to)
	{
		Side best = Side::Auto;
		float nearest = FLT_MAX;
		for (int k = (int)Side::Left; k <= (int)Side::Bottom; k++)
		{
			ImVec2 p;
			if (attach_point(w, (Side)k, p))
				if (const float d = std::hypot(p.x - to.x, p.y - to.y); d < nearest)
					nearest = d, best = (Side)k;
		}
		return best;
	}

	// Horizontal and vertical segments from p, left towards u, to q, reached from the side v
	static std::vector<ImVec2> elbow(const ImVec2& p, const ImVec2& u, const ImVec2& q, const ImVec2& v)
	{
		const bool h0 = u.x != 0.0f, h1 = v.x != 0.0f;
		const ImVec2 a(p.x + u.x * stub, p.y + u.y * stub), b(q.x + v.x * stub, q.y + v.y * stub);
		const float mx = (p.x + q.x) * 0.5f, my = (p.y + q.y) * 0.5f;
		if (h0 && h1)
		{
			if (u.x != v.x && (b.x - a.x) * u.x >= 0.0f)
				return { p, { mx, p.y }, { mx, q.y }, q };
			if (u.x == v.x)
			{
				const float x = u.x > 0.0f ? std::max(a.x, b.x) : std::min(a.x, b.x);
				return { p, { x, p.y }, { x, q.y }, q };
			}
			return { p, a, { a.x, my }, { b.x, my }, b, q };
		}
		if (!h0 && !h1)
		{
			if (u.y != v.y && (b.y - a.y) * u.y >= 0.0f)
				return { p, { p.x, my }, { q.x, my }, q };
			if (u.y == v.y)
			{
				const float y = u.y > 0.0f ? std::max(a.y, b.y) : std::min(a.y, b.y);
				return { p, { p.x, y }, { q.x, y }, q };
			}
			return { p, a, { mx, a.y }, { mx, b.y }, b, q };
		}
		// one corner when it is in front of both ends, else around
		const ImVec2 corner = h0 ? ImVec2(q.x, p.y) : ImVec2(p.x, q.y);
		if ((corner.x - p.x) * u.x + (corner.y - p.y) * u.y > 0.0f && (corner.x - q.x) * v.x + (corner.y - q.y) * v.y > 0.0f)
			return { p, corner, q };
		return { p, a, h0 ? ImVec2(a.x, b.y) : ImVec2(b.x, a.y), b, q };
	}

	// Bezier curve from p, left towards u, to q, reached from the side v
	static std::vector<ImVec2> curve(const ImVec2& p, const ImVec2& u, const ImVec2& q, const ImVec2& v)
	{
		static constexpr int steps = 64;
		const float k = std::max(std::hypot(q.x - p.x, q.y - p.y) * 0.45f, stub);
		const ImVec2 a(p.x + u.x * k, p.y + u.y * k), b(q.x + v.x * k, q.y + v.y * k);
		std::vector<ImVec2> out;
		for (int i = 0; i <= steps; i++)
		{
			const float t = (float)i / steps, s = 1.0f - t, c0 = s * s * s, c1 = 3.0f * s * s * t, c2 = 3.0f * s * t * t, c3 = t * t * t;
			out.push_back(ImVec2(c0 * p.x + c1 * a.x + c2 * b.x + c3 * q.x, c0 * p.y + c1 * a.y + c2 * b.y + c3 * q.y));
		}
		return out;
	}

	// Computes the path of a connector, then the frame that holds it. The ends attached to a deleted widget become free
	static void route(model::Slide& slide, Shape& s)
	{
		const model::Widget* widget[2] = {};
		ImVec2 at[2], half[2];
		for (int i = 0; i < 2; i++)
		{
			Shape::End& end = s.ends[i];
			for (const auto& w : slide.widgets)
				if (end.id && w->id == end.id && w.get() != &s)
					widget[i] = w.get();
			if (!widget[i])
				end.id = 0;
			const model::Rect f = widget[i] ? widget[i]->place().frame : model::Rect{ end.at.x, end.at.y, 0.0f, 0.0f };
			half[i] = ImVec2(f.w * 0.5f, f.h * 0.5f);
			at[i] = ImVec2(f.x + half[i].x, f.y + half[i].y);
		}
		const ImVec2 d(at[1].x - at[0].x, at[1].y - at[0].y);
		// towards the other widget, by the side with the most room between them
		const bool across = std::fabs(d.x) - half[0].x - half[1].x >= std::fabs(d.y) - half[0].y - half[1].y;
		const ImVec2 axis = across ? ImVec2(d.x < 0.0f ? -1.0f : 1.0f, 0.0f) : ImVec2(0.0f, d.y < 0.0f ? -1.0f : 1.0f);
		ImVec2 direction[2], tip[2];
		// an end on a symbol goes to a terminal: the chosen one, else the nearest to the other widget
		Side sides[2];
		for (int i = 0; i < 2; i++)
		{
			sides[i] = s.ends[i].side;
			ImVec2 p;
			if (widget[i] && is_symbol(*widget[i]) && (sides[i] == Side::Auto || !attach_point(*widget[i], sides[i], p)))
				sides[i] = nearest_terminal(*widget[i], at[1 - i]);
		}
		for (int i = 0; i < 2; i++)
		{
			const float sign = i == 0 ? 1.0f : -1.0f;
			const bool fixed = widget[i] && sides[i] != Side::Auto;
			direction[i] = fixed ? side_direction(sides[i], widget[i]->place().angle) : ImVec2(axis.x * sign, axis.y * sign);
			// a bent connector leaves along an axis: the nearest one to the side of a turned widget
			if (fixed && s.route == Shape::Route::Elbow)
			{
				const ImVec2 t = direction[i];
				direction[i] = std::fabs(t.x) >= std::fabs(t.y) ? ImVec2(t.x < 0.0f ? -1.0f : 1.0f, 0.0f) : ImVec2(0.0f, t.y < 0.0f ? -1.0f : 1.0f);
			}
			tip[i] = at[i];
			if (widget[i] && !(fixed && is_symbol(*widget[i]) && attach_point(*widget[i], sides[i], tip[i])))
				tip[i] = border_point(*widget[i], direction[i]);
		}
		std::vector<ImVec2> path;
		if (s.route == Shape::Route::Straight)
		{
			// straight from centre to centre, or to the chosen side
			for (int i = 0; i < 2; i++)
				if (widget[i] && sides[i] == Side::Auto)
				{
					const bool side = widget[1 - i] && sides[1 - i] != Side::Auto;
					const ImVec2 to = side ? tip[1 - i] : at[1 - i];
					tip[i] = border_point(*widget[i], ImVec2(to.x - at[i].x, to.y - at[i].y));
				}
			path = { tip[0], tip[1] };
		}
		else if (s.route == Shape::Route::Elbow)
			path = elbow(tip[0], direction[0], tip[1], direction[1]);
		else
			path = curve(tip[0], direction[0], tip[1], direction[1]);

		ImVec2 lo(FLT_MAX, FLT_MAX), hi(-FLT_MAX, -FLT_MAX);
		for (const ImVec2& p : path)
			lo = ImVec2(std::min(lo.x, p.x), std::min(lo.y, p.y)), hi = ImVec2(std::max(hi.x, p.x), std::max(hi.y, p.y));
		const float pad = std::max(s.stroke_width * 0.5f + head_width(s, s.stroke_width) * 0.5f, 5.0f);
		s.frame = { lo.x - pad, lo.y - pad, hi.x - lo.x + pad * 2.0f, hi.y - lo.y + pad * 2.0f };
		s.angle = 0.0f;
		s.points.clear();
		for (const ImVec2& p : path)
			s.points.push_back({ (p.x - s.frame.x) / s.frame.w, (p.y - s.frame.y) / s.frame.h });
		for (int i = 0; i < 2; i++)
			s.ends[i].at = { tip[i].x, tip[i].y };
	}

	void route_connectors(model::Slide& slide)
	{
		for (auto& w : slide.widgets)
			if (model::is_connector(*w))
				route(slide, static_cast<Shape&>(*w));
	}
}
