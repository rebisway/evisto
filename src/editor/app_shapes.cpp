// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode: operations on closed shapes, connectors between widgets

#include "app/app.h"
#include "app/camera_controller.h"
#include "common/i18n.h"
#include "view/connector.h"
#include "view/path.h"
#include "view/shapes.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cmath>

namespace ui
{
	using Shape = model::ShapeWidget;

	static constexpr float end_radius = 6.0f;			// pixels, handles of the ends of a connector
	static constexpr float side_distance = 12.0f;		// pixels around the middle of a side that attach an end to it
	static const ImU32 handle_color = IM_COL32(90, 160, 255, 255);

	static float distance(const ImVec2& a, const ImVec2& b)
	{
		return std::hypot(b.x - a.x, b.y - a.y);
	}

	// ---- Operations on shapes ----

	// Contours of a closed shape along the middle of its stroke, in slide units
	static view::Contours contours_of(const Shape& s)
	{
		static constexpr float fine = 8.0f;				// the arcs are cut for a drawing that much larger
		const float w = s.frame.w * 0.5f, h = s.frame.h * 0.5f, cx = s.frame.x + w, cy = s.frame.y + h;
		view::Contours out;
		if (s.kind == Shape::Kind::Freehand)
		{
			std::vector<ImVec2> points;
			for (const model::Point& p : s.points)
				points.push_back(ImVec2((p.x * 2.0f - 1.0f) * w, (p.y * 2.0f - 1.0f) * h));
			out = view::split_contours(points, s.breaks, s.smooth);
		}
		else
		{
			const float inset = std::min(s.stroke_width * 0.5f, std::min(w, h) * 0.9f), x = (w - inset) * fine, y = (h - inset) * fine;
			for (auto& outline : view::shape_outlines(s, ImVec2(-x, -y), ImVec2(x, y), fine))
				if (outline.closed)
				{
					for (ImVec2& p : outline.points)
						p = ImVec2(p.x / fine, p.y / fine);
					out.push_back(std::move(outline.points));
				}
		}
		for (auto& contour : out)
			for (ImVec2& p : contour)
			{
				const ImVec2 t = view::turned(p, s.angle);
				p = ImVec2(cx + t.x, cy + t.y);
			}
		return out;
	}

	void App::set_contours(Shape& shape, const view::Contours& contours)
	{
		std::vector<ImVec2> points;
		shape.breaks.clear();
		for (const auto& contour : contours)
		{
			if (!points.empty())
				shape.breaks.push_back((int)points.size());
			points.insert(points.end(), contour.begin(), contour.end());
		}
		shape.kind = Shape::Kind::Freehand;
		shape.closed = true;
		shape.smooth = false;
		shape.radius = 0.0f;
		shape.angle = 0.0f;
		fit_points(shape, ImVec2(0.0f, 0.0f), points);
	}

	std::vector<int> App::selected_shapes() const
	{
		std::vector<int> out;
		for (int i : selection())
		{
			const model::Widget& w = *_presentation.slides[_slide].widgets[i];
			if (w.type() == model::WidgetType::Shape && static_cast<const Shape&>(w).is_closed())
				out.push_back(i);
		}
		return out;
	}

	void App::combine_selection(view::Boolean operation)
	{
		const std::vector<int> s = selected_shapes();
		if (s.size() < 2 || refuse_locked(_slide))
			return;
		auto& widgets = _presentation.slides[_slide].widgets;
		if (std::any_of(s.begin(), s.end(), [&](int i) { return widgets[i]->locked; }))
			return status(TR("MSG_LOCKED"), true);
		std::vector<view::Contours> shapes;
		for (int i : s)
			shapes.push_back(contours_of(static_cast<const Shape&>(*widgets[i])));
		const view::Contours result = view::combined(shapes, operation);
		if (result.empty())
		{
			status(TR("MSG_SHAPES_EMPTY"), true);
			return;
		}
		// the result takes the place and the look of the lowest one
		set_contours(static_cast<Shape&>(*widgets[s[0]]), result);
		for (size_t i = s.size(); i-- > 1; )
			widgets.erase(widgets.begin() + s[i]);
		select(_slide, { s[0] });
		touch();
	}

	void App::grow_shape(Shape& shape, float by)
	{
		const view::Contours result = view::grown(contours_of(shape), by);
		if (result.empty())
		{
			status(TR("MSG_SHAPES_EMPTY"), true);
			return;
		}
		set_contours(shape, result);
		touch();
	}

	// ---- Connectors ----

	int App::widget_id(int slide, int widget)
	{
		const auto& widgets = _presentation.slides[slide].widgets;
		if (!widgets[widget]->id)
			for (const auto& w : widgets)
				widgets[widget]->id = std::max(widgets[widget]->id, w->id + 1);
		return widgets[widget]->id;
	}

	static std::unique_ptr<Shape> new_connector()
	{
		auto c = std::make_unique<Shape>();
		c->set_kind(Shape::Kind::Connector);
		c->stroke_width = 6.0f;
		c->focusable = false;							// a step of the talk is one of the widgets it links
		return c;
	}

	void App::connect_selection()
	{
		if (refuse_locked(_slide))
			return;
		auto& widgets = _presentation.slides[_slide].widgets;
		std::vector<int> s = selection(), added;
		s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return model::is_connector(*widgets[i]); }), s.end());
		for (size_t k = 1; k < s.size(); k++)
		{
			auto c = new_connector();
			c->ends[0].id = widget_id(_slide, s[k - 1]);
			c->ends[1].id = widget_id(_slide, s[k]);
			added.push_back((int)widgets.size());
			widgets.push_back(std::move(c));
		}
		if (added.empty())
			return;
		select(_slide, added);
		touch();
	}

	// What an end dropped at a point of the world would be attached to
	Shape::End App::end_at(int slide, const ImVec2& world)
	{
		const ImVec2 o = _layout.slide_min(slide), at = _layout.to_slide(slide, world), p(at.x - o.x, at.y - o.y);
		Shape::End end;
		end.at = { p.x, p.y };
		const int hit = _layout.widget_at(_presentation, slide, world, false);
		if (hit < 0)
			return end;
		end.id = widget_id(slide, hit);
		for (int k = (int)Shape::Side::Left; k <= (int)Shape::Side::Bottom; k++)
		{
			const model::Widget& w = *_presentation.slides[slide].widgets[hit];
			const ImVec2 q = view::border_point(w, view::side_direction((Shape::Side)k, w.angle));
			if (distance(p, q) * slide_camera(slide).scale() <= side_distance)
				end.side = (Shape::Side)k;
		}
		return end;
	}

	bool App::connector_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (!text_editing() && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
		{
			_tool = Tool::None;
			return false;
		}
		if (io.WantCaptureMouse)
			return false;
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			return false;
		const ImVec2 world = _camera.to_world(io.MousePos);
		const int slide = _layout.slide_at(world);
		if (slide < 0 || refuse_locked(slide))
			return false;
		// its second end follows the mouse until the button is released
		auto c = new_connector();
		c->ends[0] = end_at(slide, world);
		c->ends[1].at = c->ends[0].at;
		auto& widgets = _presentation.slides[slide].widgets;
		widgets.push_back(std::move(c));
		select(slide, { (int)widgets.size() - 1 });
		_tool = Tool::None;
		_grab = EndGrab;
		_grab_mouse = io.MousePos;
		_connector_end = 1;
		_connector_new = true;
		_camera_controller->pressed = _camera_controller->dragged = false;
		touch();
		return true;
	}

	// Moves an end of a connector: it sticks to the widget under the mouse, otherwise it stays free
	void App::drag_end()
	{
		model::Widget* widget = selected_widget();
		if (!widget || !model::is_connector(*widget))
		{
			_grab = 0;
			return;
		}
		auto& c = static_cast<Shape&>(*widget);
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		Shape::End end = end_at(_slide, _camera.to_world(mouse));
		if (end.id && end.id == c.ends[1 - _connector_end].id)
			end.id = 0;									// not from a widget to itself
		Shape::End& now = c.ends[_connector_end];
		if (end.id != now.id || (end.id ? end.side != now.side : end.at.x != now.at.x || end.at.y != now.at.y))
			now = end, touch();
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
			return;
		_grab = 0;
		// a click without a move makes nothing
		if (_connector_new && distance(mouse, _grab_mouse) < 6.0f)
			delete_selection();
		else if (_connector_new)
			_show_widget = true;							// not before: the panel moves the view
		_connector_new = false;
	}

	int App::end_handle(const Shape& c, const ImVec2& screen) const
	{
		const ImVec2 o = _layout.slide_min(_slide);
		for (int i = 1; i >= 0; i--)
			if (distance(screen, slide_camera(_slide).to_screen(ImVec2(o.x + c.ends[i].at.x, o.y + c.ends[i].at.y))) <= end_radius + 3.0f)
				return i;
		return -1;
	}

	// Handles of the two ends, filled when attached to a widget
	void App::draw_connector(ImDrawList* dl, const Shape& c) const
	{
		const ImVec2 o = _layout.slide_min(_slide);
		for (const Shape::End& end : c.ends)
		{
			const ImVec2 p = slide_camera(_slide).to_screen(ImVec2(o.x + end.at.x, o.y + end.at.y));
			dl->AddCircleFilled(p, end_radius, end.id ? handle_color : IM_COL32_WHITE);
			dl->AddCircle(p, end_radius, end.id ? IM_COL32_WHITE : handle_color, 0, 1.5f);
		}
	}

	void App::draw_targets(ImDrawList* dl) const
	{
		if (_tool != Tool::Connector && _grab != EndGrab)
			return;
		const ImVec2 world = _camera.to_world(ImGui::GetIO().MousePos);
		const int slide = _layout.slide_at(world), hit = slide < 0 ? -1 : _layout.widget_at(_presentation, slide, world, false);
		if (hit < 0)
			return;
		const model::Widget& w = *_presentation.slides[slide].widgets[hit];
		ImVec2 k[4];
		const view::Camera cam = slide_camera(slide);
		_layout.widget_corners(slide, w, k);
		for (ImVec2& p : k)
			p = cam.to_screen(p);
		dl->AddPolyline(k, 4, handle_color, ImDrawFlags_Closed, 2.0f);
		const ImVec2 o = _layout.slide_min(slide);
		for (int s = (int)Shape::Side::Left; s <= (int)Shape::Side::Bottom; s++)
		{
			const ImVec2 p = view::border_point(w, view::side_direction((Shape::Side)s, w.angle));
			const ImVec2 q = cam.to_screen(ImVec2(o.x + p.x, o.y + p.y));
			dl->AddCircleFilled(q, 4.0f, IM_COL32_WHITE);
			dl->AddCircle(q, 4.0f, handle_color, 0, 1.5f);
		}
	}

	void App::shift_widget(model::Widget& w, float dx, float dy)
	{
		w.frame.x += dx, w.frame.y += dy;
		if (model::is_connector(w))
			for (Shape::End& end : static_cast<Shape&>(w).ends)
				end.at.x += dx, end.at.y += dy;
	}
}
