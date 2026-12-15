#include "ui/app.h"
#include "view/path.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

// Free shapes: drawn with the pen, or point by point
namespace ui
{
	static constexpr float close_distance = 10.0f;		// pixels around the first point that close the path
	static constexpr float stroke_tolerance = 1.2f;		// pixels between a stroke of the pen and its simplified points

	static float distance(const ImVec2& a, const ImVec2& b)
	{
		return std::hypot(b.x - a.x, b.y - a.y);
	}

	void App::fit_points(model::ShapeWidget& shape, const ImVec2& center, const std::vector<ImVec2>& points)
	{
		// a curve goes beyond its points: the frame holds what is drawn, with the width of the stroke
		const float pad = std::max(shape.stroke_width * 0.5f, 5.0f);
		ImVec2 lo(FLT_MAX, FLT_MAX), hi(-FLT_MAX, -FLT_MAX);
		for (const ImVec2& p : shape.smooth ? view::smoothed(points, shape.closed) : points)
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
		return _tool == Tool::Pen ? pen_input() : path_input();
	}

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
			_pressed = _dragged = false;				// not a click on the view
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
		_pressed = _dragged = false;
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
		auto shape = std::make_unique<model::ShapeWidget>();
		shape->kind = model::ShapeWidget::Kind::Freehand;
		shape->smooth = smooth;
		shape->closed = closed;
		shape->stroke = _pen_color;
		shape->stroke_width = _pen_width;
		shape->fill = (_pen_color & 0xFFFFFF00) | 0x40;		// seen once the shape is closed
		const ImVec2 origin = _layout.slide_min(_stroke_slide);
		for (ImVec2& p : stroke)
			p = ImVec2(p.x - origin.x, p.y - origin.y);
		fit_points(*shape, ImVec2(0.0f, 0.0f), stroke);
		auto& widgets = _presentation.slides[_stroke_slide].widgets;
		widgets.push_back(std::move(shape));
		_slide = _stroke_slide;
		_widget = (int)widgets.size() - 1;
		if (_tool != Tool::Pen)
			_show_widget = true;
		touch();
	}

	void App::draw_stroke(ImDrawList* dl) const
	{
		if (_stroke.empty())
			return;
		std::vector<ImVec2> points;
		for (const ImVec2& p : _stroke)
			points.push_back(_camera.to_screen(p));
		const std::vector<ImVec2> placed = points;
		const ImU32 color = IM_COL32(_pen_color >> 24 & 0xFF, _pen_color >> 16 & 0xFF, _pen_color >> 8 & 0xFF, _pen_color & 0xFF);
		const float width = std::max(_pen_width * _camera.scale(), 1.0f);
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
}
