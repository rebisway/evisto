// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Camera over the world of the slides: a world point at the centre of the screen, a scale (pixels per world unit) and an
// angle (the world turns on screen around the centre of the viewport).
// Moves to a target are animated: the centre is interpolated in screen space and the scale geometrically, so a zoom
// feels uniform whatever its depth.

#pragma once
#ifndef _CAMERA_H
#define _CAMERA_H

#include "common/curve.h"
#include "imgui.h"

namespace view
{
	struct View
	{
		ImVec2 center{ 0.0f, 0.0f };				// world point shown at the centre of the screen
		float scale = 1.0f;							// pixels per world unit
		float angle = 0.0f;							// radians, clockwise on screen: the world is shown turned by it
	};

	class Camera
	{
	public:
		static constexpr float min_scale = 1e-4f;
		static constexpr float max_scale = 1e3f;

		// Screen rectangle the camera draws into; call at each frame before any conversion
		void set_viewport(const ImVec2& pos, const ImVec2& size) { _vp_pos = pos; _vp_size = size; }
		ImVec2 viewport_pos() const { return _vp_pos; }
		ImVec2 viewport_size() const { return _vp_size; }

		ImVec2 to_screen(const ImVec2& world) const;
		ImVec2 to_world(const ImVec2& screen) const;
		float scale() const { return _view.scale; }
		const View& view() const { return _view; }
		float angle() const { return _view.angle; }
		// The same view without its angle, over a square viewport with the same centre that covers the real viewport
		// whatever the angle: what is drawn with it, then turned around the centre, fills the real viewport
		Camera upright() const;
		// The view a move ends on (the current view when nothing moves)
		const View& target() const { return _animating ? _to : _view; }

		// Immediate changes (they stop any animation)
		void set(const View& v);
		void pan(const ImVec2& screen_delta);
		// Scales the view and the move under way around the centre, without stopping it: for a viewport that changes size
		void rescale(float factor);
		// The target view zoomed by `factor`, keeping in place the world point under `screen`
		View zoomed_at(const ImVec2& screen, float factor) const;

		// Animated move to a view, over `duration` seconds (0 = immediate), at the pace of `curve` if it is set
		void move_to(const View& v, double duration, const Curve& curve = {});
		// The view that shows a world rectangle whole, leaving `margin` (fraction of the screen) on each side; a rectangle
		// turned by `degrees` (clockwise, around its centre; min and max are its corners before the turn) is shown upright
		View fit(const ImVec2& world_min, const ImVec2& world_max, float margin, float degrees = 0.0f) const;
		// Advances the animation to time `now` (seconds)
		void update(double now);
		bool animating() const { return _animating; }

	private:
		View _view, _from, _to;
		bool _animating = false;
		Curve _curve;								// of the move under way
		double _start = -1.0, _duration = 0.0;		// _start < 0: the move starts at the next update
		ImVec2 _vp_pos{ 0.0f, 0.0f }, _vp_size{ 1.0f, 1.0f };
	};
}

#endif
