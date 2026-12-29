// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/camera_controller.h"

namespace ui
{
	void CameraController::set_viewport(const ImVec2& pos, float width, float height, float panel, float dock,
		float left, float top, float right, float bottom)
	{
		camera.set_viewport(ImVec2(pos.x + panel, pos.y), ImVec2(width - panel - dock, height));
		if (left != 0.0f || top != 0.0f || right != 0.0f || bottom != 0.0f)
		{
			const ImVec2 at = camera.viewport_pos(), size = camera.viewport_size();
			camera.set_viewport(ImVec2(at.x + size.x * left, at.y + size.y * top),
				ImVec2(size.x * (1.0f - left - right), size.y * (1.0f - top - bottom)));
		}
		// The docked properties can change width; keep the same part of the view in sight.
		if (dock != dock_width)
		{
			camera.rescale((width - panel - dock) / (width - panel - dock_width));
			dock_width = dock;
		}
	}

	ImVec2 CameraController::view_center() const
	{
		const ImVec2 p = camera.viewport_pos(), s = camera.viewport_size();
		return ImVec2(p.x + s.x * 0.5f, p.y + s.y * 0.5f);
	}

	ImVec2 CameraController::zoom_point(bool script_hover, bool pointer_hidden) const
	{
		const ImGuiIO& io = ImGui::GetIO();
		const ImVec2 p = camera.viewport_pos(), s = camera.viewport_size(), m = io.MousePos;
		const bool over = m.x >= p.x && m.y >= p.y && m.x < p.x + s.x && m.y < p.y + s.y && (!io.WantCaptureMouse || script_hover);
		return over && !pointer_hidden ? m : view_center();
	}

	view::View CameraController::framing(const model::Presentation& presentation, int slide, int widget, float margin, bool editing) const
	{
		if (widget < 0 || widget >= (int)presentation.slides[slide].widgets.size())
			return layout.real_view(slide, camera.fit(layout.slide_min(slide), layout.slide_max(slide), margin, 0.0f));
		const model::Widget& w = *presentation.slides[slide].widgets[widget];
		const model::Widget::Place at = w.place();
		view::View v = camera.fit(layout.widget_min(slide, at.frame), layout.widget_max(slide, at.frame), margin, at.angle);
		if (!editing)
			v.scale /= 1.0f + presentation.highlight_of(w).zoom;	// room for the widget to grow
		return layout.real_view(slide, v);
	}

	view::View CameraController::full_framing(const model::Presentation& presentation, int slide, int widget) const
	{
		const model::Widget& w = *presentation.slides[slide].widgets[widget];
		const model::Widget::Place at = w.place();
		return layout.real_view(slide, camera.fit(layout.widget_min(slide, at.frame), layout.widget_max(slide, at.frame), 0.0f, at.angle));
	}

	void CameraController::zoom(const ImVec2& point, float factor)
	{
		camera.move_to(camera.zoomed_at(point, factor), 0.12);
	}

	void CameraController::overview(float margin, double duration, const Curve& curve)
	{
		camera.move_to(camera.fit(layout.bounds_min, layout.bounds_max, margin), duration, curve);
	}
}
