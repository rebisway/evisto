// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/camera.h"
#include "common/logger.h"
#include <algorithm>
#include <cmath>

namespace view
{
	static float clamp_scale(float s)
	{
		return std::clamp(s, Camera::min_scale, Camera::max_scale);
	}

	// A view which is not made of numbers would spread to everything drawn: it is refused
	static bool sound(const View& v)
	{
		return std::isfinite(v.center.x) && std::isfinite(v.center.y) && std::isfinite(v.scale) && std::isfinite(v.angle);
	}

	// Cubic ease in and out
	static float ease(float t)
	{
		return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
	}

	static constexpr float pi = 3.14159265358979f;

	// Vector turned by an angle (clockwise on screen, y going down)
	static ImVec2 turned(const ImVec2& v, float angle)
	{
		const float c = std::cos(angle), s = std::sin(angle);
		return ImVec2(v.x * c - v.y * s, v.x * s + v.y * c);
	}

	// Angle in (-pi, pi]
	static float wrapped(float a)
	{
		a = std::fmod(a + pi, 2.0f * pi);
		return (a < 0.0f ? a + 2.0f * pi : a) - pi;
	}

	ImVec2 Camera::to_screen(const ImVec2& w) const
	{
		const ImVec2 d = turned(ImVec2((w.x - _view.center.x) * _view.scale, (w.y - _view.center.y) * _view.scale), _view.angle);
		return ImVec2(_vp_pos.x + _vp_size.x * 0.5f + d.x, _vp_pos.y + _vp_size.y * 0.5f + d.y);
	}

	ImVec2 Camera::to_world(const ImVec2& s) const
	{
		const ImVec2 d = turned(ImVec2(s.x - _vp_pos.x - _vp_size.x * 0.5f, s.y - _vp_pos.y - _vp_size.y * 0.5f), -_view.angle);
		return ImVec2(_view.center.x + d.x / _view.scale, _view.center.y + d.y / _view.scale);
	}

	Camera Camera::upright() const
	{
		Camera c = *this;
		c._view.angle = 0.0f;
		c._animating = false;
		const float side = std::sqrt(_vp_size.x * _vp_size.x + _vp_size.y * _vp_size.y);
		const ImVec2 mid(_vp_pos.x + _vp_size.x * 0.5f, _vp_pos.y + _vp_size.y * 0.5f);
		c._vp_pos = ImVec2(mid.x - side * 0.5f, mid.y - side * 0.5f);
		c._vp_size = ImVec2(side, side);
		return c;
	}

	void Camera::set(const View& v)
	{
		if (!sound(v))
		{
			Logger::log("Camera: invalid view refused (set)");
			return;
		}
		_view = v;
		_view.scale = clamp_scale(v.scale);
		_animating = false;
	}

	void Camera::pan(const ImVec2& d)
	{
		View v = _view;
		const ImVec2 w = turned(d, -v.angle);
		v.center.x -= w.x / v.scale;
		v.center.y -= w.y / v.scale;
		set(v);
	}

	void Camera::rescale(float factor)
	{
		// widths of 0 while the window or a docked panel changes give 0 / 0
		if (!(factor > 0.0f) || !std::isfinite(factor))
			return;
		for (View* v : { &_view, &_from, &_to })
			v->scale = clamp_scale(v->scale * factor);
	}

	View Camera::zoomed_at(const ImVec2& screen, float factor) const
	{
		// from where a running move goes, so repeated notches add up
		const View& base = target();
		const float scale = clamp_scale(base.scale * factor);
		const ImVec2 offset = turned(ImVec2(screen.x - _vp_pos.x - _vp_size.x * 0.5f, screen.y - _vp_pos.y - _vp_size.y * 0.5f), -base.angle);
		// the world point under the mouse, seen from the base view, stays under the mouse
		const ImVec2 anchor(base.center.x + offset.x / base.scale, base.center.y + offset.y / base.scale);
		return View{ ImVec2(anchor.x - offset.x / scale, anchor.y - offset.y / scale), scale, base.angle };
	}

	void Camera::move_to(const View& v, double duration, const Curve& curve)
	{
		if (!sound(v))
		{
			Logger::log("Camera: invalid view refused (move)");
			return;
		}
		View to = v;
		to.scale = clamp_scale(v.scale);
		if (duration <= 0.0)
		{
			set(to);
			return;
		}
		_from = _view;
		_to = to;
		_duration = duration;
		_curve = curve;
		_start = -1.0;
		_animating = true;
	}

	View Camera::fit(const ImVec2& a, const ImVec2& b, float margin, float degrees) const
	{
		const float w = std::max(b.x - a.x, 1e-3f), h = std::max(b.y - a.y, 1e-3f);
		const float usable = std::max(1.0f - 2.0f * margin, 0.1f);
		const float scale = std::min(_vp_size.x * usable / w, _vp_size.y * usable / h);
		return View{ ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), clamp_scale(scale), wrapped(-degrees * pi / 180.0f) };
	}

	void Camera::update(double now)
	{
		if (!_animating)
			return;
		if (_start < 0.0)
			_start = now;
		const float t = (float)std::clamp((now - _start) / _duration, 0.0, 1.0);
		const float e = _curve.set ? _curve.at(t) : ease(t);
		// scale: geometric, so each instant of the move zooms by the same ratio
		const float scale = _from.scale * std::pow(_to.scale / _from.scale, e);
		// centre: follows the scale (1/scale is linear in world size), which keeps the screen motion steady while zooming;
		// a move without zoom is a plain linear one
		float k = e;
		const float inv0 = 1.0f / _from.scale, inv1 = 1.0f / _to.scale;
		if (std::fabs(inv1 - inv0) > 1e-3f * std::max(inv0, inv1))
			k = (1.0f / scale - inv0) / (inv1 - inv0);
		_view.center = ImVec2(_from.center.x + (_to.center.x - _from.center.x) * k, _from.center.y + (_to.center.y - _from.center.y) * k);
		_view.scale = scale;
		_view.angle = _from.angle + wrapped(_to.angle - _from.angle) * e;		// the shorter way round
		if (!sound(_view))
			Logger::log("Camera: invalid view refused (animation)");
		if (t >= 1.0f || !sound(_view))
		{
			_view = _to;
			_animating = false;
		}
	}
}
