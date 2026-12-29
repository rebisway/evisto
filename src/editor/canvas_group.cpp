// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode: the box around several selected widgets, whose edges and corners resize them together and whose knob
// turns them around its centre

#include "editor/canvas_editor.h"
#include "model/presentation.h"
#include "view/camera.h"
#include "view/layout.h"
#include "editor/editor.h"
#include "view/path.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace ui
{
	static constexpr float edge_tolerance = 6.0f;		// pixels around an edge of the box that grab it
	static constexpr float knob_radius = 6.0f;			// pixels
	static constexpr float knob_distance = 28.0f;		// pixels from the top edge to the knob
	static constexpr float min_size = 10.0f;			// slide units, of a widget
	static constexpr float pi = 3.14159265358979f;

	using Shape = model::ShapeWidget;

	// Crosses its frame from left to right: a stretch turns it instead of thickening it
	static bool is_line(const model::Widget& w)
	{
		if (w.type() != model::WidgetType::Shape)
			return false;
		const Shape::Kind k = static_cast<const Shape&>(w).kind;
		return k == Shape::Kind::Line || k == Shape::Kind::Arrow || k == Shape::Kind::DoubleArrow;
	}

	// A connector counts by its free ends only: the others follow their widgets
	bool CanvasEditor::group_box(EditorBox& box) const
	{
		if (selection().size() < 2)
			return false;
		box = { { FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX } };
		auto add = [&](const EditorBox& b) {
			for (int a = 0; a < 2; a++)
				box.lo[a] = std::min(box.lo[a], b.lo[a]), box.hi[a] = std::max(box.hi[a], b.hi[a]);
		};
		for (int i : free_selection())
		{
			const model::Widget& w = *_presentation.slides[_slide].widgets[i];
			if (!model::is_connector(w))
				add(Editor::box_of(w));
			else
				for (const Shape::End& e : static_cast<const Shape&>(w).ends)
					if (!e.id)
						add({ { e.at.x, e.at.y }, { e.at.x, e.at.y } });
		}
		return box.hi[0] - box.lo[0] >= 1.0f && box.hi[1] - box.lo[1] >= 1.0f;
	}

	bool CanvasEditor::group_corners(ImVec2 out[4], ImVec2& knob) const
	{
		const bool turning = _editor.drag().group && _grab == Rotate;
		EditorBox b;
		if (turning)
			b = _editor.drag().box;
		else if (!group_box(b))
			return false;
		const ImVec2 o = _layout.slide_min(_slide), c((b.lo[0] + b.hi[0]) * 0.5f, (b.lo[1] + b.hi[1]) * 0.5f);
		const float hw = (b.hi[0] - b.lo[0]) * 0.5f, hh = (b.hi[1] - b.lo[1]) * 0.5f;
		const ImVec2 local[4] = { { -hw, -hh }, { hw, -hh }, { hw, hh }, { -hw, hh } };
		for (int k = 0; k < 4; k++)
		{
			const ImVec2 d = view::turned(local[k], turning ? _editor.drag().turn : 0.0f);
			out[k] = slide_camera(_slide).to_screen(ImVec2(o.x + c.x + d.x, o.y + c.y + d.y));
		}
		const ImVec2 up(out[0].x - out[3].x, out[0].y - out[3].y);
		const float len = std::max(std::hypot(up.x, up.y), 1e-3f);
		knob = ImVec2((out[0].x + out[1].x) * 0.5f + up.x / len * knob_distance, (out[0].y + out[1].y) * 0.5f + up.y / len * knob_distance);
		return true;
	}

	int CanvasEditor::group_handle(const ImVec2& screen) const
	{
		ImVec2 k[4], knob;
		EditorBox b;
		if (!group_box(b) || !group_corners(k, knob))
			return 0;
		if (std::hypot(screen.x - knob.x, screen.y - knob.y) <= knob_radius + 3.0f)
			return Rotate;
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 w = cam.to_world(screen), o = _layout.slide_min(_slide);
		const float x = w.x - o.x, y = w.y - o.y, t = edge_tolerance / std::max(cam.scale(), 1e-6f);
		if (x < b.lo[0] - t || x > b.hi[0] + t || y < b.lo[1] - t || y > b.hi[1] + t)
			return 0;
		return (std::fabs(x - b.lo[0]) <= t ? Left : std::fabs(x - b.hi[0]) <= t ? Right : 0)
			| (std::fabs(y - b.lo[1]) <= t ? Top : std::fabs(y - b.hi[1]) <= t ? Bottom : 0);
	}

	void CanvasEditor::begin_group_grab()
	{
		group_box(_editor.drag().box);
		_editor.drag().turn = 0.0f;
		_editor.drag().angles.clear();
		_editor.drag().lengths.clear();
		for (int i : _editor.drag().list)
		{
			model::Widget& w = *_presentation.slides[_slide].widgets[i];
			_editor.drag().angles.push_back(w.angle);
			_editor.drag().lengths.emplace_back();
			for (const float* v : w.lengths())
				_editor.drag().lengths.back().push_back(*v);
		}
	}

	// Everything is computed from the state at the press, so that nothing adds up from one frame to the next
	void CanvasEditor::drag_group(const ImVec2& mouse)
	{
		auto& widgets = _presentation.slides[_slide].widgets;
		for (int i : _editor.drag().list)
			if (i >= (int)widgets.size())
				return;
		const EditorBox& b = _editor.drag().box;
		const float size[2] = { b.hi[0] - b.lo[0], b.hi[1] - b.lo[1] };
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 o = _layout.slide_min(_slide), w0 = cam.to_world(_grab_mouse), w1 = cam.to_world(mouse);
		const bool turning = _grab == Rotate;
		// the point that stays in place: the centre, or the opposite edge or corner
		float fixed[2] = { (b.lo[0] + b.hi[0]) * 0.5f, (b.lo[1] + b.hi[1]) * 0.5f };
		float scale[2] = { 1.0f, 1.0f };
		bool uniform = false;
		if (turning)
		{
			_editor.drag().turn = std::atan2(w1.y - o.y - fixed[1], w1.x - o.x - fixed[0]) * 180.0f / pi + 90.0f;
			if (ImGui::GetIO().KeyShift)
				_editor.drag().turn = std::round(_editor.drag().turn / 15.0f) * 15.0f;
		}
		else
		{
			const float by[2] = { w1.x - w0.x, w1.y - w0.y };
			const int low[2] = { Left, Top }, high[2] = { Right, Bottom };
			bool moves[2];
			float grown[2], least[2] = { 0.01f, 0.01f };
			for (int a = 0; a < 2; a++)
			{
				moves[a] = (_grab & (low[a] | high[a])) != 0;
				if (moves[a])
					fixed[a] = _grab & low[a] ? b.hi[a] : b.lo[a];
				grown[a] = size[a] + (_grab & low[a] ? -by[a] : by[a]);
			}
			uniform = moves[0] && moves[1];
			// no widget gets smaller than the minimum, unless it already was
			for (size_t k = 0; k < _editor.drag().list.size(); k++)
			{
				const model::Widget& w = *widgets[_editor.drag().list[k]];
				if (model::is_connector(w))
					continue;
				const model::Rect& f = _editor.drag().frames[k];
				const float cs = std::fabs(std::cos(_editor.drag().angles[k] * pi / 180.0f)), sn = std::fabs(std::sin(_editor.drag().angles[k] * pi / 180.0f));
				const float extent[2] = { f.w * cs + f.h * sn, f.w * sn + f.h * cs };
				for (int a = 0; a < 2; a++)
					least[a] = std::max(least[a], std::min(1.0f, min_size / std::max(uniform ? std::min(f.w, f.h) : extent[a], 1e-3f)));
			}
			if (uniform)
			{
				// a corner keeps the proportions: the mouse is projected on the diagonal
				const float s = (grown[0] * size[0] + grown[1] * size[1]) / (size[0] * size[0] + size[1] * size[1]);
				scale[0] = scale[1] = std::max({ s, least[0], least[1] });
			}
			else
				for (int a = 0; a < 2; a++)
					if (moves[a])
						scale[a] = std::max(grown[a] / size[a], least[a]);
			// the moved edge snaps to the lines of the other widgets; for a corner, the first of the two that finds one
			auto edge = [&](int a) { return fixed[a] + (_grab & low[a] ? -size[a] : size[a]) * scale[a]; };
			for (int a = 0; a < 2; a++)
			{
				if (!moves[a])
					continue;
				const float e = edge(a), shift = snap(a, &e, 1);
				const float s = scale[a] + (_grab & low[a] ? -shift : shift) / size[a];
				if (shift == 0.0f || s < least[a] || (uniform && s < least[1 - a]))
					continue;
				scale[a] = s;
				if (uniform)
				{
					scale[1 - a] = s;
					break;
				}
			}
			EditorBox now;
			for (int a = 0; a < 2; a++)
			{
				const float p = fixed[a] + (b.lo[a] - fixed[a]) * scale[a], q = fixed[a] + (b.hi[a] - fixed[a]) * scale[a];
				now.lo[a] = p, now.hi[a] = q;
			}
			for (int a = 0; a < 2; a++)
				if (moves[a])
				{
					const float e = edge(a);
					add_guides(a, &e, 1, now);
				}
		}
		auto placed = [&](float x, float y) {
			ImVec2 d((x - fixed[0]) * scale[0], (y - fixed[1]) * scale[1]);
			if (turning)
				d = view::turned(d, _editor.drag().turn);
			return model::Point{ fixed[0] + d.x, fixed[1] + d.y };
		};

		bool changed = false;
		auto set = [&](float& value, float to) { changed |= value != to, value = to; };
		for (size_t k = 0; k < _editor.drag().list.size(); k++)
		{
			model::Widget& w = *widgets[_editor.drag().list[k]];
			// the texts, strokes and other lengths follow a corner only: an edge stretches the frames
			if (!turning)
			{
				const std::vector<float*> lengths = w.lengths();
				for (size_t i = 0; i < lengths.size() && i < _editor.drag().lengths[k].size(); i++)
					set(*lengths[i], uniform ? _editor.drag().lengths[k][i] * scale[0] : _editor.drag().lengths[k][i]);
				// a style would give its own size back
				if (uniform && scale[0] != 1.0f && w.type() == model::WidgetType::Text)
					static_cast<model::TextWidget&>(w).style.clear();
			}
			if (model::is_connector(w))
			{
				auto& ends = static_cast<Shape&>(w).ends;
				for (int i = 0; i < 2; i++)
					if (!ends[i].id)
					{
						const model::Point p = placed(_editor.drag().ends[k][i].x, _editor.drag().ends[k][i].y);
						set(ends[i].at.x, p.x), set(ends[i].at.y, p.y);
					}
				continue;
			}
			const model::Rect& f = _editor.drag().frames[k];
			const model::Point c = placed(f.x + f.w * 0.5f, f.y + f.h * 0.5f);
			float fw = f.w, fh = f.h, angle = _editor.drag().angles[k];
			if (turning)
				angle = std::remainder(angle + _editor.drag().turn, 360.0f);
			else if (uniform)
				fw *= scale[0], fh *= scale[0];
			else
			{
				// along the axes of the widget: exact for a widget turned by quarters, the nearest rectangle otherwise
				const float cs = std::cos(angle * pi / 180.0f), sn = std::sin(angle * pi / 180.0f);
				fw *= std::hypot(cs * scale[0], sn * scale[1]);
				if (is_line(w))
					angle = scale[0] == scale[1] ? angle : std::atan2(sn * scale[1], cs * scale[0]) * 180.0f / pi;
				else
					fh *= std::hypot(sn * scale[0], cs * scale[1]);
				fw = std::max(fw, std::min(f.w, min_size)), fh = std::max(fh, std::min(f.h, min_size));
			}
			set(w.frame.w, fw), set(w.frame.h, fh);
			set(w.frame.x, c.x - fw * 0.5f), set(w.frame.y, c.y - fh * 0.5f);
			set(w.angle, angle);
		}
		if (changed)
			touch();
	}

	void CanvasEditor::draw_group(ImDrawList* dl, unsigned int color) const
	{
		ImVec2 k[4], knob;
		if (!group_corners(k, knob))
			return;
		dl->AddPolyline(k, 4, color, ImDrawFlags_Closed, 1.5f);
		const float h = 3.5f;
		for (int i = 0; i < 4; i++)
		{
			const ImVec2& p = k[i], & q = k[(i + 1) % 4];
			const ImVec2 m((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f);
			for (const ImVec2& c : { p, m })
				dl->AddRectFilled(ImVec2(c.x - h, c.y - h), ImVec2(c.x + h, c.y + h), color);
		}
		dl->AddLine(ImVec2((k[0].x + k[1].x) * 0.5f, (k[0].y + k[1].y) * 0.5f), knob, color, 1.5f);
		dl->AddCircleFilled(knob, knob_radius, color);
	}
}
