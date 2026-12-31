// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "view/camera.h"
#include "view/layout.h"

namespace ui
{
	// Viewport, framing and movement of the presentation.
	class CameraController
	{
	public:
		view::Camera camera;
		view::Layout layout;
		bool fit_pending = true;					// show the whole wheel once the viewport is known
		bool pressed = false;						// left button went down on the wheel
		bool dragged = false;						// ... and moved beyond the drag threshold: not a click
		bool panning = false;						// right button went down on the wheel: the view follows the mouse
		double refit_until = -1.0;
		int refit_frames = 0;						// and the last frame for it at least: loading a script can take all this time
		float dock_width = 0.0f;					// of the docked properties in the last frame
		void set_viewport(const ImVec2& pos, float width, float height, float panel, float dock, float left, float top, float right, float bottom);
		ImVec2 view_center() const;
		ImVec2 zoom_point(bool script_hover, bool pointer_hidden) const;
		view::View framing(const model::Presentation& presentation, int slide, int widget, float margin, bool editing) const;
		// The widget alone, as large as the viewport allows
		view::View full_framing(const model::Presentation& presentation, int slide, int widget) const;
		view::Camera slide_camera(int slide) const { return layout.seen_from(slide, camera); }
		void zoom(const ImVec2& point, float factor);
		void overview(float margin, double duration, const Curve& curve);
	};
}
