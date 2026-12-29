// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/canvas_editor.h"
#include "app/camera_controller.h"
#include "editor/editor.h"
#include "editor/wires.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include "view/path.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace ui
{
	static constexpr float handle_tolerance = 6.0f;		// pixels around an edge of the selected widget that grab it
	static const ImU32 selection_color = IM_COL32(90, 160, 255, 255);
	static constexpr float knob_distance = 28.0f;		// pixels from the top edge of the selected widget to its rotation knob
	static constexpr float knob_radius = 5.0f;
	static constexpr float pi = 3.14159265358979f;

	using view::turned;

	// Angle in (-180, 180]
	static float wrapped_degrees(float a)
	{
		a = std::fmod(a + 180.0f, 360.0f);
		return (a <= 0.0f ? a + 360.0f : a) - 180.0f;
	}

	CanvasEditor::CanvasEditor(const Context& context, Wires& wires, Actions actions)
		: EditPart(context), _wires(wires), _actions(std::move(actions))
	{
	}

	bool CanvasEditor::input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		// Delete removes the selected point while the points are edited
		if (_tool == Tool::None && points_input())
			return true;
		if (_stroke.empty() && !edited_points() && _editing && !text_editing() && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
			_actions.delete_selection();
		_editor.drag().guides.clear();

		if (_tool != Tool::None)
			return tool_input();
		if (_actions.other_input())
			return true;
		if (_wires.input())
		{
			if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				_pending_grab = 0;
			return true;
		}
		if (guide_input())
			return true;

		auto set_cursor = [](int edges) {
			if (edges == Move || edges == SlideMove)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
			else if (edges == SlideResize)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
			else if (edges == Rotate || edges == EndGrab)
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			else if (edges == (Left | Top) || edges == (Right | Bottom))
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
			else if (edges == (Right | Top) || edges == (Left | Bottom))
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNESW);
			else if (edges & (Left | Right))
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			else if (edges)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
		};

		// creation mode: a press on a widget becomes a grab once the mouse moves; a press without move stays a click
		if (_pending_grab)
		{
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_pending_grab = 0;
				return false;
			}
			if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left))
				return false;
			if (_pending_grab != Marquee && !(_pending_widget >= 0 && is_selected(_pending_slide, _pending_widget)))
				select(_pending_slide, _pending_widget >= 0 ? std::vector<int>{ _pending_widget } : std::vector<int>());
			_grab = _pending_grab;
			_pending_grab = 0;
			const bool several = selection().size() > 1 && !edited_points();
			const bool slide_grab = _grab == SlideMove || _grab == SlideResize;
			if (_grab != Marquee && (_grab == Move || (several && !slide_grab) ? free_selection().empty() : is_locked(_pending_slide, slide_grab ? -1 : _widget)))
				return _grab = 0, false;
			_grab_mouse = io.MouseClickedPos[ImGuiMouseButton_Left];
			_camera_controller.pressed = _camera_controller.dragged = false;				// not a click on the view
			if (_grab == Marquee)
			{
				if (_pending_slide != _slide)
					select(_pending_slide, {});
			}
			else if (slide_grab)
			{
				if (_slide < 0 || _slide >= (int)_presentation.slides.size())
					return _grab = 0, false;
				_grab_slide = _layout.centers[_slide];
				_grab_slide_scale = _presentation.slides[_slide].scale;
			}
			else if (!selected_widget())
				return _grab = 0, false;
			else
				begin_widget_grab();
		}

		if (_grab == Marquee)
		{
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
				end_marquee(), _grab = 0;
			return true;
		}

		if (_grab == SlideMove || _grab == SlideResize)
		{
			if (_slide < 0 || _slide >= (int)_presentation.slides.size() || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_grab = 0;
				return true;
			}
			model::Slide& s = _presentation.slides[_slide];
			const ImVec2 w0 = _camera.to_world(_grab_mouse), w1 = _camera.to_world(io.MousePos);
			if (_grab == SlideResize)
			{
				const float before = std::hypot(w0.x - _grab_slide.x, w0.y - _grab_slide.y);
				const float after = std::hypot(w1.x - _grab_slide.x, w1.y - _grab_slide.y);
				const float scale = std::clamp(_grab_slide_scale * after / std::max(before, 1e-3f), model::Slide::min_scale, model::Slide::max_scale);
				if (scale != s.scale)
					s.scale = scale, touch();
			}
			else
			{
				const float x = _grab_slide.x + w1.x - w0.x, y = _grab_slide.y + w1.y - w0.y;
				if (!s.placed || x != s.x || y != s.y)
					s.x = x, s.y = y, s.placed = true, touch();
			}
			set_cursor(_grab);
			return true;
		}

		if (_grab == EndGrab)
		{
			drag_end();
			return true;
		}

		if (_grab)
		{
			model::Widget* widget = selected_widget();
			if (!widget || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_grab = 0;
				return true;
			}
			if (_editor.drag().group)
			{
				drag_group(io.MousePos);
				set_cursor(_grab);
				return true;
			}
			const view::Camera cam = slide_camera(_slide);
			const ImVec2 w0 = cam.to_world(_grab_mouse), w1 = cam.to_world(io.MousePos);
			const float dx = w1.x - w0.x, dy = w1.y - w0.y;			// world units, which are slide units
			model::Rect f = _grab_frame;
			float angle = _grab_angle;
			if (_grab == Rotate)
			{
				// the knob points from the centre to the mouse; Shift snaps to 15 degrees
				const ImVec2 c = _layout.widget_center(_slide, f);
				angle = std::atan2(w1.y - c.y, w1.x - c.x) * 180.0f / pi + 90.0f;
				if (io.KeyShift)
					angle = std::round(angle / 15.0f) * 15.0f;
				angle = wrapped_degrees(angle);
			}
			else if (_grab == Move)
			{
				move_grabbed(dx, dy);
				set_cursor(_grab);
				return true;
			}
			else
			{
				// in the axes of the widget, from its centre; the opposite edge stays in place, also at the minimum size
				const ImVec2 d = turned(ImVec2(dx, dy), -_grab_angle);
				float l = -f.w * 0.5f, r = f.w * 0.5f, t = -f.h * 0.5f, b = f.h * 0.5f;
				if (_grab & Left)
					l = std::min(l + d.x, r - min_widget_size);
				if (_grab & Right)
					r = std::max(r + d.x, l + min_widget_size);
				if (_grab & Top)
					t = std::min(t + d.y, b - min_widget_size);
				if (_grab & Bottom)
					b = std::max(b + d.y, t + min_widget_size);
				// the centre moves by the shift of the middle of the edges, turned back to the slide
				const ImVec2 shift = turned(ImVec2((l + r) * 0.5f, (t + b) * 0.5f), _grab_angle);
				const float cx = f.x + f.w * 0.5f + shift.x, cy = f.y + f.h * 0.5f + shift.y;
				f.w = r - l, f.h = b - t;
				f.x = cx - f.w * 0.5f, f.y = cy - f.h * 0.5f;
				// upright: the edge that moves snaps to the lines of the other widgets
				if (_grab_angle == 0.0f)
					for (int axis = 0; axis < 2; axis++)
					{
						const int low = axis == 0 ? Left : Top, high = axis == 0 ? Right : Bottom;
						if (!(_grab & (low | high)))
							continue;
						float& pos = axis == 0 ? f.x : f.y;
						float& len = axis == 0 ? f.w : f.h;
						float edge = _grab & low ? pos : pos + len;
						const float by = snap(axis, &edge, 1);
						if (len + (_grab & low ? -by : by) < min_widget_size)
							continue;
						edge += by;
						if (_grab & low)
							pos += by, len -= by;
						else
							len += by;
						add_guides(axis, &edge, 1, EditorBox{ { f.x, f.y }, { f.x + f.w, f.y + f.h } });
					}
			}
			model::Rect& current = widget->frame;
			if (f.x != current.x || f.y != current.y || f.w != current.w || f.h != current.h || angle != widget->angle)
				current = f, widget->angle = angle, touch();
			set_cursor(_grab);
			return true;
		}

		const bool modifiers = (io.KeyCtrl && io.KeyShift) || _script_grab;
		if ((!modifiers && !_editing) || io.WantCaptureMouse)
			return false;

		// over the selected widget: its knob turns it, its edges resize it, its inside moves it
		int edges = 0, over = _widget;
		const std::vector<int> selected = selection();
		if (selected.size() > 1 && !edited_points())
		{
			// several: the box around them resizes and turns them, any of them moves them all
			edges = group_handle(io.MousePos);
			const ImVec2 world = slide_camera(_slide).to_world(io.MousePos);
			for (int i : edges ? std::vector<int>() : selected)
			{
				ImVec2 k[4];
				_layout.widget_corners(_slide, *_presentation.slides[_slide].widgets[i], k);
				const ImVec2 u(k[1].x - k[0].x, k[1].y - k[0].y), v(k[3].x - k[0].x, k[3].y - k[0].y), m(world.x - k[0].x, world.y - k[0].y);
				const float a = m.x * u.x + m.y * u.y, b = m.x * v.x + m.y * v.y;
				if (a >= 0.0f && b >= 0.0f && a <= u.x * u.x + u.y * u.y && b <= v.x * v.x + v.y * v.y)
					edges = Move, over = i;
			}
		}
		else if (model::Widget* widget = selected_widget(); widget && model::is_connector(*widget))
		{
			const int end = end_handle(static_cast<model::ShapeWidget&>(*widget), io.MousePos);
			if (end >= 0 && !is_locked(_slide, _widget))
				_connector_end = end, edges = EndGrab;
			else if (_layout.widget_at(_presentation, _slide, _camera.to_world(io.MousePos)) == _widget)
				edges = Move;
		}
		else if (widget && !is_locked(_slide, _widget))
		{
			const ImVec2 m = io.MousePos;
			const ImVec2 knob = knob_position(*widget);
			const bool points = edited_points() != nullptr;		// in place of the knob and of the edges
			if (!points && (m.x - knob.x) * (m.x - knob.x) + (m.y - knob.y) * (m.y - knob.y) <= (knob_radius + 3.0f) * (knob_radius + 3.0f))
				edges = Rotate;
			else
			{
				// the mouse in the axes of the widget, in pixels from its centre
				const view::Camera cam = slide_camera(_slide);
				const float s = cam.scale();
				const ImVec2 c = _layout.widget_center(_slide, widget->frame), w = cam.to_world(m);
				const ImVec2 local = turned(ImVec2((w.x - c.x) * s, (w.y - c.y) * s), -widget->angle);
				const float hw = widget->frame.w * 0.5f * s, hh = widget->frame.h * 0.5f * s, t = points ? 0.0f : handle_tolerance;
				if (std::fabs(local.x) <= hw + t && std::fabs(local.y) <= hh + t)
				{
					if (!points)
						edges |= std::fabs(local.x + hw) <= t ? Left : std::fabs(local.x - hw) <= t ? Right : 0;
					if (!points)
						edges |= std::fabs(local.y + hh) <= t ? Top : std::fabs(local.y - hh) <= t ? Bottom : 0;
					if (!edges)
						edges = Move;
				}
			}
		}
		if (!modifiers)
		{
			// Drag the edge of a selected free slide to resize it around its centre.
			if (!edges && _widget < 0 && _slide >= 0 && _slide < (int)_layout.centers.size() &&
				_presentation.slides[_slide].is_free(_presentation.layout) && !is_locked(_slide, -1) && !io.KeyShift)
			{
				const view::Camera cam = slide_camera(_slide);
				const ImVec2 q = cam.to_world(io.MousePos), c = _layout.centers[_slide];
				const float dx = q.x - c.x, dy = q.y - c.y;
				const ImVec2 size = _layout.size(_slide);
				// distance to the edge of the slide
				const float away = _layout.shape_of(_slide) == model::SlideShape::Disc ? std::hypot(dx, dy) - size.x * 0.5f
					: std::max(std::fabs(dx) - size.x * 0.5f, std::fabs(dy) - size.y * 0.5f);
				if (std::fabs(away) * cam.scale() <= handle_tolerance)
					edges = SlideResize;
			}
			set_cursor(edges);
			if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				return false;
			int slide = _slide, widget = over;
			if (!edges)
			{
				const ImVec2 world = _camera.to_world(io.MousePos);
				slide = _layout.slide_at(world);
				widget = slide >= 0 ? _layout.widget_at(_presentation, slide, world) : -1;
				if (widget < 0 && io.KeyShift && (slide >= 0 || _slide >= 0))
				{
					edges = Marquee;
					slide = slide >= 0 ? slide : _slide;
				}
				else if (widget < 0)
				{
					// A free slide can move independently of the layout.
					if (slide < 0 || !_presentation.slides[slide].is_free(_presentation.layout))
						return false;
					edges = SlideMove;
				}
				else
					edges = Move;
			}
			_pending_grab = edges, _pending_slide = slide, _pending_widget = widget;
			return false;
		}
		set_cursor(edges ? edges : Move);
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		{
			if (!edges)
			{
				// another widget: it becomes the selection and moves
				const ImVec2 world = _camera.to_world(io.MousePos);
				const int slide = _layout.slide_at(world);
				const int widget = slide >= 0 ? _layout.widget_at(_presentation, slide, world) : -1;
				if (widget < 0)
					return true;
				select(slide, { widget });
				edges = Move;
			}
			if (edges == Move || (selection().size() > 1 && !edited_points()) ? free_selection().empty() : is_locked(_slide, _widget))
				return true;
			_grab = edges;
			_grab_mouse = io.MousePos;
			begin_widget_grab();
		}
		return true;
	}

	ImVec2 CanvasEditor::knob_position(const model::Widget& widget) const
	{
		ImVec2 k[4];
		_layout.widget_corners(_slide, widget, k);
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 a = cam.to_screen(k[0]), b = cam.to_screen(k[1]), d = cam.to_screen(k[3]);
		// beyond the middle of the top edge, away from the bottom one
		const ImVec2 up(a.x - d.x, a.y - d.y);
		const float len = std::max(std::sqrt(up.x * up.x + up.y * up.y), 1e-3f);
		return ImVec2((a.x + b.x) * 0.5f + up.x / len * knob_distance, (a.y + b.y) * 0.5f + up.y / len * knob_distance);
	}

	void CanvasEditor::draw(ImDrawList* dl)
	{
		draw_stroke(dl);
		draw_guides(dl);
		draw_join_tool(dl);
		draw_targets(dl);
		_wires.draw(dl, _tool != Tool::None);
		const view::Camera cam = slide_camera(_slide);
		model::Widget* widget = selected_widget();
		// the slide: an outline just outside its edge, fainter when the selection is one of its widgets
		if (_editing && _slide >= 0 && _slide < (int)_layout.centers.size())
		{
			const float gap = 4.0f, thickness = 3.0f;			// pixels
			const ImU32 color = widget ? (selection_color & ~IM_COL32_A_MASK) | (ImU32)110 << IM_COL32_A_SHIFT : selection_color;
			const ImVec2 size = _layout.size(_slide);
			const ImVec2 half(size.x * 0.5f * cam.scale() + gap, size.y * 0.5f * cam.scale() + gap);
			const ImVec2 c = cam.to_screen(_layout.centers[_slide]);
			if (_layout.shape_of(_slide) == model::SlideShape::Disc)
				dl->AddCircle(c, half.x, color, 0, thickness);
			else
			{
				// the corners follow the angle of the view
				ImVec2 q[4];
				const ImVec2 signs[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
				for (int i = 0; i < 4; i++)
				{
					const ImVec2 d = turned(ImVec2(signs[i].x * half.x, signs[i].y * half.y), cam.angle() * 180.0f / pi);
					q[i] = ImVec2(c.x + d.x, c.y + d.y);
				}
				dl->AddPolyline(q, 4, color, ImDrawFlags_Closed, thickness);
			}
		}
		if (!widget)
			return;
		if (edited_points())
		{
			draw_points(dl);
			return;
		}
		ImVec2 k[4];
		const std::vector<int> selected = selection();
		if (selected.size() > 1)
		{
			for (int i : selected)
			{
				_layout.widget_corners(_slide, *_presentation.slides[_slide].widgets[i], k);
				for (ImVec2& p : k)
					p = cam.to_screen(p);
				dl->AddPolyline(k, 4, (selection_color & ~IM_COL32_A_MASK) | (ImU32)130 << IM_COL32_A_SHIFT, ImDrawFlags_Closed, 1.0f);
			}
			draw_group(dl, selection_color);
			return;
		}
		if (model::is_connector(*widget))
		{
			draw_connector(dl, static_cast<const model::ShapeWidget&>(*widget));
			return;
		}
		_layout.widget_corners(_slide, *widget, k);
		for (ImVec2& p : k)
			p = cam.to_screen(p);
		dl->AddPolyline(k, 4, selection_color, ImDrawFlags_Closed, 1.5f);
		if (is_locked(_slide, _widget))
			return;											// no handle
		const float h = 3.5f;
		auto mid = [](const ImVec2& p, const ImVec2& q) { return ImVec2((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f); };
		const ImVec2 points[8] = { k[0], mid(k[0], k[1]), k[1], mid(k[1], k[2]), k[2], mid(k[2], k[3]), k[3], mid(k[3], k[0]) };
		for (const ImVec2& p : points)
			dl->AddRectFilled(ImVec2(p.x - h, p.y - h), ImVec2(p.x + h, p.y + h), selection_color);
		const ImVec2 knob = knob_position(*widget);
		dl->AddLine(points[1], knob, selection_color, 1.5f);
		dl->AddCircleFilled(knob, knob_radius, selection_color);
	}
}
