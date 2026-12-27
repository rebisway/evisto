// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/app.h"
#include "app/camera_controller.h"
#include "view/path.h"
#include "view/shapes.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

// Free shapes: drawn with the pen, or point by point
namespace ui
{
	static constexpr float close_distance = 10.0f;		// pixels around the first point that close the path
	static constexpr float stroke_tolerance = 1.2f;		// pixels between a stroke of the pen and its simplified points
	static constexpr float point_radius = 5.0f;			// pixels

	static float distance(const ImVec2& a, const ImVec2& b)
	{
		return std::hypot(b.x - a.x, b.y - a.y);
	}

	void App::fit_points(model::ShapeWidget& shape, const ImVec2& center, const std::vector<ImVec2>& points)
	{
		// a curve goes beyond its points: the frame holds what is drawn, with the width of the stroke
		const float pad = std::max(shape.stroke_width * 0.5f + view::head_width(shape, shape.stroke_width) * 0.5f, 5.0f);
		ImVec2 lo(FLT_MAX, FLT_MAX), hi(-FLT_MAX, -FLT_MAX);
		if (!shape.closed)
			shape.breaks.clear();
		for (const auto& contour : shape.closed ? view::split_contours(points, shape.breaks, shape.smooth)
			: std::vector<std::vector<ImVec2>>{ shape.smooth ? view::smoothed(points, false) : points })
			for (const ImVec2& p : contour)
				lo = ImVec2(std::min(lo.x, p.x), std::min(lo.y, p.y)), hi = ImVec2(std::max(hi.x, p.x), std::max(hi.y, p.y));
		lo = ImVec2(lo.x - pad, lo.y - pad), hi = ImVec2(hi.x + pad, hi.y + pad);
		const float w = hi.x - lo.x, h = hi.y - lo.y;
		// the frame turns around its own centre, which follows the points
		const ImVec2 shift = view::turned(ImVec2((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f), shape.angle);
		shape.frame = { center.x + shift.x - w * 0.5f, center.y + shift.y - h * 0.5f, w, h };
		shape.points.clear();
		for (const ImVec2& p : points)
			shape.points.push_back({ (p.x - lo.x) / w, (p.y - lo.y) / h });
	}

	std::vector<ImVec2> App::local_points(const model::ShapeWidget& shape)
	{
		std::vector<ImVec2> points;
		for (const model::Point& p : shape.points)
			points.push_back(ImVec2((p.x - 0.5f) * shape.frame.w, (p.y - 0.5f) * shape.frame.h));
		return points;
	}

	bool App::can_convert(const model::ShapeWidget& shape)
	{
		using Kind = model::ShapeWidget::Kind;
		switch (shape.kind)
		{
		case Kind::Rectangle: return shape.radius <= 0.0f;
		case Kind::Ellipse:
		case Kind::Triangle:
		case Kind::Diamond:
		case Kind::Parallelogram:
		case Kind::Trapezoid:
		case Kind::RegularPolygon:
		case Kind::Star:
		case Kind::Cross:
		case Kind::BlockArrow:
		case Kind::BlockDoubleArrow:
		case Kind::Arc:
		case Kind::Sector:
		case Kind::Ring:
		case Kind::CurvedArrow:
		case Kind::CircularArrow:
		case Kind::ElbowArrow:
		case Kind::UTurnArrow:
		case Kind::TArrow:
		case Kind::FourWayArrow:
		case Kind::YArrow:
		case Kind::ThreeWayArrow:
		case Kind::Chevron: return true;
		default: return false;
		}
	}

	void App::convert_to_points(model::ShapeWidget& shape)
	{
		const model::Rect f = shape.frame;
		// along the middle of the stroke, which is drawn inside the frame; from the centre
		const float w = f.w * 0.5f - shape.stroke_width * 0.5f, h = f.h * 0.5f - shape.stroke_width * 0.5f;
		std::vector<ImVec2> points;
		const bool closed = shape.is_closed();
		shape.breaks.clear();
		shape.smooth = shape.kind == model::ShapeWidget::Kind::Ellipse;
		if (shape.smooth)
			for (int i = 0; i < 8; i++)
			{
				const float a = i * 3.14159265f / 4.0f;
				points.push_back(ImVec2(w * std::cos(a), h * std::sin(a)));
			}
		else
			for (const auto& outline : view::shape_outlines(shape, ImVec2(-w, -h), ImVec2(w, h), 1.0f))
			{
				if (closed && !outline.closed)
					continue;
				if (!points.empty())
					shape.breaks.push_back((int)points.size());
				points.insert(points.end(), outline.points.begin(), outline.points.end());
			}
		shape.kind = model::ShapeWidget::Kind::Freehand;
		shape.closed = closed;
		fit_points(shape, ImVec2(f.x + f.w * 0.5f, f.y + f.h * 0.5f), points);
		edit_points(true);
		touch();
	}

	void App::set_tool(Tool tool)
	{
		_tool = tool;
		_stroke.clear();
	}

	bool App::tool_input()
	{
		if (!_editing)
		{
			_stroke.clear();
			return false;
		}
		return _tool == Tool::Pen ? pen_input() : _tool == Tool::Connector ? connector_input() : _tool == Tool::Join ? join_input() : path_input();
	}

	// Freehand stroke, from the press to the release. True while it uses the mouse
	bool App::pen_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (_stroke.empty())
		{
			if (io.WantCaptureMouse || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				return false;
			// a stroke starts on a slide
			const ImVec2 world = _camera.to_world(io.MousePos);
			_stroke_slide = _layout.slide_at(world);
			if (_stroke_slide < 0)
				return false;
			_stroke.push_back(world);
			_camera_controller->pressed = _camera_controller->dragged = false;				// not a click on the view
			return true;
		}
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			// a new point once the mouse has moved by two pixels
			if (distance(io.MousePos, _camera.to_screen(_stroke.back())) >= 2.0f)
				_stroke.push_back(_camera.to_world(io.MousePos));
			ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
			return true;
		}
		// few points, joined by a curve: they can be edited afterwards
		_stroke = view::simplified(_stroke, stroke_tolerance / _camera.scale());
		finish_stroke(true, false);
		return true;
	}

	// Line or curve placed click by click. True when it uses the mouse
	bool App::path_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		const bool smooth = _tool == Tool::Curve;
		if (!text_editing())
		{
			if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			{
				// first the path, then the tool
				if (_stroke.empty())
					_tool = Tool::None;
				_stroke.clear();
				return false;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_Backspace) && !_stroke.empty())
				_stroke.pop_back();
			if ((ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) && _stroke.size() >= 2)
			{
				finish_stroke(smooth, false);
				_tool = Tool::None;
				return false;
			}
		}
		if (io.WantCaptureMouse || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			return false;
		const ImVec2 world = _camera.to_world(io.MousePos);
		if (_stroke.empty())
		{
			_stroke_slide = _layout.slide_at(world);
			if (_stroke_slide < 0)
				return false;
		}
		_camera_controller->pressed = _camera_controller->dragged = false;
		const bool closes = closes_path(io.MousePos);
		// the first press of a double click has placed the last point
		if (closes || (_stroke.size() >= 2 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)))
		{
			finish_stroke(smooth, closes);
			_tool = Tool::None;
		}
		else if (_stroke.empty() || distance(io.MousePos, _camera.to_screen(_stroke.back())) >= 2.0f)
			_stroke.push_back(world);
		return true;
	}

	bool App::closes_path(const ImVec2& screen) const
	{
		return _stroke.size() >= 3 && distance(screen, _camera.to_screen(_stroke.front())) <= close_distance;
	}

	void App::finish_stroke(bool smooth, bool closed)
	{
		std::vector<ImVec2> stroke;
		stroke.swap(_stroke);
		if (stroke.size() < 2 || _stroke_slide < 0 || _stroke_slide >= (int)_presentation.slides.size())
			return;
		if (refuse_locked(_stroke_slide))
			return;
		auto shape = std::make_unique<model::ShapeWidget>();
		shape->kind = model::ShapeWidget::Kind::Freehand;
		shape->smooth = smooth;
		shape->closed = closed;
		shape->stroke = _pen_color;
		shape->stroke_width = _pen_width;
		shape->fill = (_pen_color & 0xFFFFFF00) | 0x40;		// seen once the shape is closed
		const ImVec2 origin = _layout.slide_min(_stroke_slide);
		for (ImVec2& p : stroke)
			p = _layout.to_slide(_stroke_slide, p), p = ImVec2(p.x - origin.x, p.y - origin.y);
		fit_points(*shape, ImVec2(0.0f, 0.0f), stroke);
		auto& widgets = _presentation.slides[_stroke_slide].widgets;
		widgets.push_back(std::move(shape));
		_slide = _stroke_slide;
		_widget = (int)widgets.size() - 1;
		if (_tool != Tool::Pen)
			_show_widget = true;
		touch();
	}

	// Preview of the stroke or of the path being drawn
	void App::draw_stroke(ImDrawList* dl) const
	{
		if (_stroke.empty())
			return;
		std::vector<ImVec2> points;
		for (const ImVec2& p : _stroke)
			points.push_back(_camera.to_screen(p));
		const std::vector<ImVec2> placed = points;
		const ImU32 color = IM_COL32(_pen_color >> 24 & 0xFF, _pen_color >> 16 & 0xFF, _pen_color >> 8 & 0xFF, _pen_color & 0xFF);
		const float width = std::max(_pen_width * slide_camera(_stroke_slide).scale(), 1.0f);
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		const bool closes = _tool != Tool::Pen && closes_path(mouse);
		if (_tool != Tool::Pen && !closes)
			points.push_back(mouse);						// where the next point would go
		if (_tool == Tool::Curve)
			points = view::smoothed(points, closes);
		dl->AddPolyline(points.data(), (int)points.size(), color, closes ? ImDrawFlags_Closed : ImDrawFlags_None, width);
		if (_tool == Tool::Pen)
			return;
		for (size_t i = 0; i < placed.size(); i++)
		{
			const float r = i == 0 && closes ? 7.0f : 4.0f;
			dl->AddCircleFilled(placed[i], r, IM_COL32_WHITE);
			dl->AddCircle(placed[i], r, IM_COL32(90, 160, 255, 255), 0, 1.5f);
		}
	}

	// ---- Edition of the points ----

	model::ShapeWidget* App::edited_points()
	{
		model::Widget* widget = _edit_points && _editing && _slide == _points_slide && _widget == _points_widget ? selected_widget() : nullptr;
		if (!widget || widget->type() != model::WidgetType::Shape || static_cast<model::ShapeWidget*>(widget)->kind != model::ShapeWidget::Kind::Freehand || is_locked(_slide, _widget))
		{
			_edit_points = false;
			if (_grab == PointGrab)
				_grab = 0;
			return nullptr;
		}
		auto* shape = static_cast<model::ShapeWidget*>(widget);
		if (_point >= (int)shape->points.size())			// after an undo
			_point = -1, _grab = _grab == PointGrab ? 0 : _grab;
		return shape;
	}

	void App::edit_points(bool on)
	{
		_edit_points = on;
		_points_slide = _slide, _points_widget = _widget;
		_point = -1;
	}

	void App::point_handles(const model::ShapeWidget& shape, std::vector<ImVec2>& points, std::vector<ImVec2>& middles) const
	{
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 c = _layout.widget_center(_slide, shape.frame);
		auto screen = [&](const ImVec2& p) {
			const ImVec2 d = view::turned(p, shape.angle);
			return cam.to_screen(ImVec2(c.x + d.x, c.y + d.y));
		};
		const std::vector<ImVec2> local = local_points(shape);
		points.clear(), middles.clear();
		for (const ImVec2& p : local)
			points.push_back(screen(p));
		for (const auto& contour : shape.closed ? view::split_contours(local, shape.breaks, false) : std::vector<std::vector<ImVec2>>{ local })
		{
			const int n = (int)contour.size(), segments = shape.closed ? n : n - 1;
			std::vector<int> starts;
			const std::vector<ImVec2> curve = shape.smooth ? view::smoothed(contour, shape.closed, &starts) : std::vector<ImVec2>();
			for (int i = 0; i < segments; i++)
			{
				const ImVec2 a = contour[i], b = contour[(i + 1) % n];
				if (!shape.smooth)
					middles.push_back(screen(ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f)));
				else
					middles.push_back(screen(curve[(starts[i] + (i + 1 < (int)starts.size() ? starts[i + 1] : (int)curve.size())) / 2]));
			}
		}
	}

	// A new point is offered between two points far enough from each other on the screen
	static bool has_middle(const std::vector<ImVec2>& points, const std::vector<int>& breaks, size_t i)
	{
		const auto after = std::upper_bound(breaks.begin(), breaks.end(), (int)i);
		const size_t start = after == breaks.begin() ? 0 : (size_t)*(after - 1), end = after == breaks.end() ? points.size() : (size_t)*after;
		return distance(points[i], points[i + 1 < end ? i + 1 : start]) >= 36.0f;
	}

	// Number of points of the contour of a point
	static size_t contour_size(const model::ShapeWidget& shape, int point)
	{
		const auto after = std::upper_bound(shape.breaks.begin(), shape.breaks.end(), point);
		return (after == shape.breaks.end() ? shape.points.size() : (size_t)*after) - (after == shape.breaks.begin() ? 0 : (size_t)*(after - 1));
	}


	bool App::points_input()
	{
		model::ShapeWidget* shape = edited_points();
		if (!shape)
			return false;
		const ImGuiIO& io = ImGui::GetIO();
		const ImVec2 origin = _layout.slide_min(_slide);
		const model::Rect f = shape->frame;
		const ImVec2 center(f.x + f.w * 0.5f, f.y + f.h * 0.5f);		// in the slide
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 world = cam.to_world(io.MousePos);
		const ImVec2 mouse = view::turned(ImVec2(world.x - origin.x - center.x, world.y - origin.y - center.y), -shape->angle);
		std::vector<ImVec2> local = local_points(*shape);

		if (_grab == PointGrab)
		{
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || _point < 0)
			{
				_grab = 0;
				return true;
			}
			const ImVec2 p(mouse.x + _point_offset.x, mouse.y + _point_offset.y);
			// under half a pixel: the mouse has not moved
			if (distance(p, local[_point]) * cam.scale() > 0.5f)
			{
				local[_point] = p;
				fit_points(*shape, center, local);
				touch();
			}
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
			return true;
		}

		if (!text_editing())
		{
			if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			{
				_edit_points = false;
				return false;
			}
			// a shape keeps what it needs to be seen
			if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) && _point >= 0 && contour_size(*shape, _point) > (shape->closed ? 3u : 2u))
			{
				for (int& b : shape->breaks)
					b -= b > _point;
				local.erase(local.begin() + _point);
				_point = -1;
				fit_points(*shape, center, local);
				touch();
				return false;
			}
		}
		if (io.WantCaptureMouse)
			return false;

		std::vector<ImVec2> points, middles;
		point_handles(*shape, points, middles);
		// the nearest handle; a point wins over the middle of a segment
		int point = -1, middle = -1;
		float best = point_radius + 4.0f;
		for (size_t i = 0; i < points.size(); i++)
			if (const float d = distance(points[i], io.MousePos); d <= best)
				best = d, point = (int)i;
		if (point < 0)
			for (size_t i = 0; i < middles.size(); i++)
				if (const float d = distance(middles[i], io.MousePos); d <= best && has_middle(points, shape->breaks, i))
					best = d, middle = (int)i;
		if (point < 0 && middle < 0)
			return false;
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			return false;
		if (point < 0)
		{
			point = middle + 1;
			// the last segment of a contour: the point goes at its end, before the next contour
			for (int& b : shape->breaks)
				b += b >= point;
			local.insert(local.begin() + point, mouse);
			fit_points(*shape, center, local);
			touch();
			_point_offset = ImVec2(0.0f, 0.0f);
		}
		else
			_point_offset = ImVec2(local[point].x - mouse.x, local[point].y - mouse.y);
		_point = point;
		_grab = PointGrab;
		_camera_controller->pressed = _camera_controller->dragged = false;
		return true;
	}

	// Handles of the points being edited, with the smaller ones that insert a point
	void App::draw_points(ImDrawList* dl)
	{
		std::vector<ImVec2> points, middles;
		point_handles(*edited_points(), points, middles);
		const ImU32 color = IM_COL32(90, 160, 255, 255);
		for (size_t i = 0; i < middles.size(); i++)
			if (has_middle(points, edited_points()->breaks, i))
			{
				dl->AddCircleFilled(middles[i], 3.5f, IM_COL32(20, 24, 32, 200));
				dl->AddCircle(middles[i], 3.5f, color, 0, 1.5f);
			}
		for (int i = 0; i < (int)points.size(); i++)
		{
			dl->AddCircleFilled(points[i], point_radius, i == _point ? color : IM_COL32_WHITE);
			dl->AddCircle(points[i], point_radius, i == _point ? IM_COL32_WHITE : color, 0, 1.5f);
		}
	}
}
