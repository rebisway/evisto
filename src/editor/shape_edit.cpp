// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/shape_edit.h"
#include "model/widgets/content.h"
#include "view/path.h"
#include "view/shapes.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace ui
{
	using Shape = model::ShapeWidget;

	void fit_points(model::ShapeWidget& shape, const ImVec2& center, const std::vector<ImVec2>& points)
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

	std::vector<ImVec2> local_points(const model::ShapeWidget& shape)
	{
		std::vector<ImVec2> points;
		for (const model::Point& p : shape.points)
			points.push_back(ImVec2((p.x - 0.5f) * shape.frame.w, (p.y - 0.5f) * shape.frame.h));
		return points;
	}

	bool can_convert(const model::ShapeWidget& shape)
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

	void to_free_shape(model::ShapeWidget& shape)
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
	}

	view::Contours contours_of(const Shape& s)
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

	void set_contours(Shape& shape, const view::Contours& contours)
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

	void shift_widget(model::Widget& w, float dx, float dy)
	{
		w.frame.x += dx, w.frame.y += dy;
		if (model::is_connector(w))
			for (Shape::End& end : static_cast<Shape&>(w).ends)
				end.at.x += dx, end.at.y += dy;
	}
}
