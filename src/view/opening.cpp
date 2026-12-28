// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/opening.h"
#include <algorithm>
#include <cmath>

namespace view
{
	using model::Opening;

	static constexpr float pi = 3.14159265f;
	static constexpr float turns = 2.0f;				// of the spin
	static constexpr float close_up = 30.0f;			// zoom of the first view of the zoom out
	static constexpr float far_away = 0.004f;			// and of the first view of the grow
	static constexpr float slide_share = 0.3f;			// of the duration, for the move of one slide among the others

	static constexpr float unfold_turn = 2.5f;			// radians, while the slides go away from the centre
	static constexpr float landing = 0.7f;				// part of a fall before the slide touches its place and bounces
	static constexpr float bounce = 0.05f;				// height of the bounce, part of the fall
	static constexpr float flight = 0.75f;				// part of the tour spent over the slides
	static constexpr float tour_frame = 1.5f;			// sides of a slide seen during the tour

	static float ease_out(float t) { const float u = 1.0f - t; return 1.0f - u * u * u; }
	static float ease_in_out(float t) { return t * t * (3.0f - 2.0f * t); }

	Opening resolved(Opening opening, model::LayoutKind layout)
	{
		if (opening != Opening::Auto)
			return opening;
		switch (layout)
		{
		case model::LayoutKind::Wheel: return Opening::Spin;
		case model::LayoutKind::Snake: return Opening::Follow;
		case model::LayoutKind::Line: return Opening::Enter;
		case model::LayoutKind::Grid: return Opening::Appear;
		case model::LayoutKind::Free: return Opening::Deal;
		case model::LayoutKind::Star: return Opening::Spin;
		case model::LayoutKind::Spiral: return Opening::Spin;
		case model::LayoutKind::Tree: return Opening::Appear;
		case model::LayoutKind::Nested: return Opening::ZoomOut;
		case model::LayoutKind::Rectangle: return Opening::Follow;
		}
		return Opening::None;
	}

	static float fall(float t)
	{
		if (t < landing)
			return t * t / (landing * landing);
		const float x = (t - landing) / (1.0f - landing);
		return 1.0f - bounce * 4.0f * x * (1.0f - x);
	}

	// Centres of the slides that are shown, in order
	static std::vector<ImVec2> path_of(const Layout& l)
	{
		std::vector<ImVec2> path;
		for (size_t i = 0; i < l.centers.size(); i++)
			if (!l.hidden[i])
				path.push_back(l.centers[i]);
		return path;
	}

	// Place at `u` along the path, 1 per slide, on a smooth curve through the centres; before the first one, the path
	// comes straight from the left
	static ImVec2 along(const std::vector<ImVec2>& path, float u, float step)
	{
		const int last = (int)path.size() - 1;
		if (u <= 0.0f || last < 1)
			return ImVec2(path[0].x + std::min(u, 0.0f) * step, path[0].y);
		if (u >= (float)last)
			return path[last];
		const int i = (int)u;
		const float t = u - i, t2 = t * t, t3 = t2 * t;
		const ImVec2 a = i > 0 ? path[i - 1] : ImVec2(path[0].x - step, path[0].y), b = path[i], c = path[i + 1], d = path[std::min(i + 2, last)];
		auto curve = [&](float p, float q, float r, float s) {
			return 0.5f * (2.0f * q + (r - p) * t + (2.0f * p - 5.0f * q + 4.0f * r - s) * t2 + (3.0f * q - p - 3.0f * r + s) * t3);
		};
		return ImVec2(curve(a.x, b.x, c.x, d.x), curve(a.y, b.y, c.y, d.y));
	}

	static void move(Layout& l, float dx)
	{
		for (ImVec2& c : l.centers)
			c.x += dx;
		for (LinkPiece& piece : l.links)
			piece.a.x += dx, piece.b.x += dx, piece.c.x += dx;
	}

	// Turns the places around the centre of the talk; the slides themselves stay upright, so they can be read
	static void spin(Layout& l, const ImVec2& o, float angle)
	{
		const float c = std::cos(angle), s = std::sin(angle);
		auto turn = [&](ImVec2& p) {
			const float x = p.x - o.x, y = p.y - o.y;
			p = ImVec2(o.x + x * c - y * s, o.y + x * s + y * c);
		};
		for (ImVec2& p : l.centers)
			turn(p);
		for (LinkPiece& piece : l.links)
		{
			turn(piece.a), turn(piece.b), turn(piece.c);
			piece.a0 += angle, piece.a1 += angle;
		}
	}

	// Everything closer to a point, the slides smaller in proportion
	static void shrink(Layout& l, const ImVec2& o, float k)
	{
		auto closer = [&](ImVec2& p) { p = ImVec2(o.x + (p.x - o.x) * k, o.y + (p.y - o.y) * k); };
		for (ImVec2& p : l.centers)
			closer(p);
		for (LinkPiece& piece : l.links)
			closer(piece.a), closer(piece.b), closer(piece.c), piece.r *= k;
		l.shown.assign(l.centers.size(), k);
		l.links_shown = k;
	}

	void open_layout(Opening opening, float t, Layout& l, const View& rest, const ImVec2& screen)
	{
		const ImVec2 middle = l.kind == model::LayoutKind::Wheel ? l.title_center : (l.kind == model::LayoutKind::Star || l.kind == model::LayoutKind::Spiral) && !l.centers.empty() ? l.centers[0] : rest.center;
		switch (opening)
		{
		case Opening::Spin:
			spin(l, middle, -2.0f * pi * turns * (1.0f - ease_out(t)));
			break;
		case Opening::Enter:
			// from the left of the screen, the last slide first
			move(l, (rest.center.x - screen.x * 0.5f / rest.scale - l.bounds_max.x) * (1.0f - ease_out(t)));
			break;
		case Opening::Follow:
		{
			// in a line behind the last slide, each one along the places of the ones before it
			const std::vector<ImVec2> path = path_of(l);
			if (path.empty())
				break;
			l.crossing = true;
			const float step = std::max(std::fabs(path.back().x - path.front().x) / path.size(), l.diameter * 1.15f);
			const float hidden = (path[0].x - rest.center.x + screen.x * 0.5f / rest.scale + l.diameter) / step;	// steps from the edge
			const float back = (path.size() - 1 + hidden) * (1.0f - ease_out(t));
			int order = 0;
			for (size_t i = 0; i < l.centers.size(); i++)
				if (!l.hidden[i])
					l.centers[i] = along(path, order++ - back, step);
			l.links_shown = std::clamp((t - 0.75f) / 0.25f, 0.0f, 1.0f);
			break;
		}
		case Opening::Unfold:
			spin(l, middle, -unfold_turn * (1.0f - ease_out(t)));
			shrink(l, middle, ease_out(t));
			break;
		case Opening::Appear:
		case Opening::Deal:
		case Opening::Drop:
		case Opening::Gather:
		{
			l.crossing = opening != Opening::Appear;
			const int count = (int)l.centers.size();
			const int seen = count - (int)std::count_if(l.hidden.begin(), l.hidden.end(), [](char h) { return h != 0; });
			l.shown.assign(count, 1.0f);
			int order = 0;
			for (int i = 0; i < count; i++)
			{
				if (l.hidden[i])
					continue;
				// the last ones fall first: they are at the bottom
				const int turn = opening == Opening::Drop ? seen - 1 - order : order;
				const float begin = seen > 1 ? (1.0f - slide_share) * turn / (seen - 1) : 0.0f;
				order++;
				const float k = std::clamp((t - begin) / slide_share, 0.0f, 1.0f), e = ease_out(k);
				if (opening == Opening::Appear)
				{
					l.shown[i] = e;
					continue;
				}
				ImVec2& c = l.centers[i];
				if (opening == Opening::Drop)
				{
					const float top = rest.center.y - screen.y * 0.5f / rest.scale - l.diameter;
					c.y = top + (c.y - top) * fall(k);
					continue;
				}
				if (opening == Opening::Gather)
				{
					// straight from outside the screen, in the direction of its place
					const float dx = c.x - rest.center.x, dy = c.y - rest.center.y, len = std::hypot(dx, dy);
					const float angle = len > l.diameter * 0.1f ? std::atan2(dy, dx) : (float)i;
					const float away = (std::hypot(screen.x, screen.y) * 0.5f / rest.scale + l.diameter) * (1.0f - e);
					c = ImVec2(c.x + std::cos(angle) * away, c.y + std::sin(angle) * away);
					continue;
				}
				// from a pile in the middle
				l.shown[i] = std::min(k * 4.0f, 1.0f);
				l.centers[i] = ImVec2(rest.center.x + (l.centers[i].x - rest.center.x) * e, rest.center.y + (l.centers[i].y - rest.center.y) * e);
			}
			// the links join slides that are in place
			l.links_shown = std::clamp((t - 0.75f) / 0.25f, 0.0f, 1.0f);
			break;
		}
		default:
			break;
		}
	}

	View open_view(Opening opening, float t, const Layout& l, const View& rest, const ImVec2& screen)
	{
		View v = rest;
		// the zoom is geometric: each instant zooms by the same ratio
		if (opening == Opening::ZoomOut)
			v.scale = rest.scale * std::pow(close_up, 1.0f - ease_in_out(t));
		else if (opening == Opening::Grow)
			v.scale = rest.scale * std::pow(far_away, 1.0f - ease_out(t));
		else if (opening == Opening::Tour)
		{
			const std::vector<ImVec2> path = path_of(l);
			const float close = std::min(screen.x, screen.y) / (l.diameter * tour_frame);
			if (path.empty() || close <= rest.scale)
				return v;
			const float u = ease_in_out(std::min(t / flight, 1.0f)) * (path.size() - 1);
			const ImVec2 at = along(path, u, l.diameter);
			const float e = ease_in_out(std::clamp((t - flight) / (1.0f - flight), 0.0f, 1.0f));
			v.scale = close * std::pow(rest.scale / close, e);
			// the centre follows the zoom, as for a flight of the camera
			const float k = (1.0f / v.scale - 1.0f / close) / (1.0f / rest.scale - 1.0f / close);
			v.center = ImVec2(at.x + (rest.center.x - at.x) * k, at.y + (rest.center.y - at.y) * k);
		}
		return v;
	}
}
