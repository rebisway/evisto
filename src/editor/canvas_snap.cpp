// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode: moves of the selected widgets with their guides, the guides placed by hand and the selection rectangle

#include "editor/canvas_editor.h"
#include "app/camera_controller.h"
#include "editor/editor.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include "settings/preferences.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace ui
{
	static constexpr float snap_pixels = 6.0f;			// a moved edge closer than that to a guide takes its place

	// Boxes on which a move can snap: the other widgets and the slide
	std::vector<EditorBox> CanvasEditor::snap_targets() const
	{
		std::vector<EditorBox> out;
		const auto& widgets = _presentation.slides[_slide].widgets;
		for (int i = 0; i < (int)widgets.size(); i++)
			if (!model::is_connector(*widgets[i]) && std::find(_editor.drag().list.begin(), _editor.drag().list.end(), i) == _editor.drag().list.end())
				out.push_back(Editor::box_of(*widgets[i]));
		// the slide: its centre, and its edges when it is a square
		const ImVec2 d = _layout.size(_slide);
		const bool edged = _layout.shape_of(_slide) == model::SlideShape::Square;
		const ImVec2 m(edged ? 0.0f : d.x * 0.5f, edged ? 0.0f : d.y * 0.5f);
		out.push_back({ { m.x, m.y }, { d.x - m.x, d.y - m.y } });
		return out;
	}

	float CanvasEditor::snap(int axis, const float* edges, int count) const
	{
		if (ImGui::GetIO().KeyCtrl)
			return 0.0f;
		float best = snap_pixels / std::max(slide_camera(_slide).scale(), 1e-6f), by = 0.0f;
		bool found = false;
		// the guides placed by hand
		if (_slide >= 0 && _slide < (int)_presentation.slides.size())
			for (const float line : _presentation.slides[_slide].guides[axis])
				for (int i = 0; i < count; i++)
					if (std::fabs(line - edges[i]) < best)
						best = std::fabs(line - edges[i]), by = line - edges[i], found = true;
		for (const EditorBox& t : _prefs.snap_guides ? snap_targets() : std::vector<EditorBox>())
			for (float line : { t.lo[axis], (t.lo[axis] + t.hi[axis]) * 0.5f, t.hi[axis] })
				for (int i = 0; i < count; i++)
					if (std::fabs(line - edges[i]) < best)
						best = std::fabs(line - edges[i]), by = line - edges[i], found = true;
		// else the nearest line of the grid, however far
		if (!found && _prefs.grid_step >= 1.0f)
		{
			best = _prefs.grid_step;
			for (int i = 0; i < count; i++)
			{
				const float off = std::round(edges[i] / _prefs.grid_step) * _prefs.grid_step - edges[i];
				if (std::fabs(off) < best)
					best = std::fabs(off), by = off;
			}
		}
		return by;
	}

	// Adds the guide lines of the edges that have snapped
	void CanvasEditor::add_guides(int axis, const float* edges, int count, const EditorBox& moved)
	{
		if (!_prefs.snap_guides || ImGui::GetIO().KeyCtrl)
			return;
		const int other = 1 - axis;
		for (const EditorBox& t : snap_targets())
			for (float line : { t.lo[axis], (t.lo[axis] + t.hi[axis]) * 0.5f, t.hi[axis] })
				for (int i = 0; i < count; i++)
					if (std::fabs(line - edges[i]) < 0.01f)
					{
						// from the far end of one to the far end of the other; at the centre of a disc, the whole slide
						Editor::Guide g{ axis, line, std::min(t.lo[other], moved.lo[other]), std::max(t.hi[other], moved.hi[other]) };
						if (t.lo[0] == t.hi[0])
							g.from = 0.0f, g.to = axis == 0 ? _layout.size(_slide).y : _layout.size(_slide).x;
						_editor.drag().guides.push_back(g);
					}
	}

	// Moves the grabbed widgets by a distance since the press, with snapping
	void CanvasEditor::move_grabbed(float dx, float dy)
	{
		auto& widgets = _presentation.slides[_slide].widgets;
		// from the places at the press: the snap of the last frame must not add up
		EditorBox box{ { FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX } };
		bool moved = false;
		for (size_t k = 0; k < _editor.drag().list.size() && k < _editor.drag().frames.size(); k++)
		{
			if (_editor.drag().list[k] >= (int)widgets.size())
				return;
			model::Widget& w = *widgets[_editor.drag().list[k]];
			if (model::is_connector(w))
				continue;
			const model::Rect now = w.frame;
			w.frame = _editor.drag().frames[k];
			const EditorBox b = Editor::box_of(w);
			w.frame = now;
			for (int a = 0; a < 2; a++)
				box.lo[a] = std::min(box.lo[a], b.lo[a]), box.hi[a] = std::max(box.hi[a], b.hi[a]);
		}
		float by[2] = { dx, dy };
		const bool snaps = box.lo[0] <= box.hi[0];				// not for connectors alone
		for (int a = 0; a < 2 && snaps; a++)
		{
			box.lo[a] += by[a], box.hi[a] += by[a];
			const float edges[3] = { box.lo[a], (box.lo[a] + box.hi[a]) * 0.5f, box.hi[a] };
			const float s = snap(a, edges, 3);
			by[a] += s, box.lo[a] += s, box.hi[a] += s;
		}
		for (int a = 0; a < 2 && snaps; a++)
		{
			const float edges[3] = { box.lo[a], (box.lo[a] + box.hi[a]) * 0.5f, box.hi[a] };
			add_guides(a, edges, 3, box);
		}
		for (size_t k = 0; k < _editor.drag().list.size() && k < _editor.drag().frames.size(); k++)
		{
			if (model::is_connector(*widgets[_editor.drag().list[k]]))
			{
				// its free ends only: the others follow their widgets
				auto& ends = static_cast<model::ShapeWidget&>(*widgets[_editor.drag().list[k]]).ends;
				for (int i = 0; i < 2; i++)
				{
					const model::Point p{ _editor.drag().ends[k][i].x + by[0], _editor.drag().ends[k][i].y + by[1] };
					if (!ends[i].id && (p.x != ends[i].at.x || p.y != ends[i].at.y))
						ends[i].at = p, moved = true;
				}
				continue;
			}
			model::Rect& f = widgets[_editor.drag().list[k]]->frame;
			const float x = _editor.drag().frames[k].x + by[0], y = _editor.drag().frames[k].y + by[1];
			moved |= x != f.x || y != f.y;
			f.x = x, f.y = y;
		}
		if (moved)
			touch();
	}

	// Keeps the places of the widgets at the press, from which the move is computed
	void CanvasEditor::begin_widget_grab()
	{
		const model::Widget& w = *selected_widget();
		_grab_frame = w.frame;
		_grab_angle = w.angle;
		_editor.drag().list = _grab == Move && !edited_points() ? free_selection() : std::vector<int>{ _widget };
		_editor.drag().group = (_grab == Rotate || (_grab > 0 && _grab < Move)) && !edited_points() && selection().size() > 1;
		if (_editor.drag().group)
			_editor.drag().list = free_selection();
		_editor.drag().frames.clear();
		_editor.drag().ends.clear();
		for (int i : _editor.drag().list)
		{
			const model::Widget& g = *_presentation.slides[_slide].widgets[i];
			_editor.drag().frames.push_back(g.frame);
			_editor.drag().ends.emplace_back();
			if (model::is_connector(g))
				for (int k = 0; k < 2; k++)
					_editor.drag().ends.back()[k] = static_cast<const model::ShapeWidget&>(g).ends[k].at;
		}
		if (_editor.drag().group)
			begin_group_grab();
	}

	// End of the selection rectangle
	void CanvasEditor::end_marquee()
	{
		if (_slide < 0 || _slide >= (int)_layout.centers.size())
			return;
		// the widgets wholly inside, with the ones already selected
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 o = _layout.slide_min(_slide), p = cam.to_world(_grab_mouse), q = cam.to_world(ImGui::GetIO().MousePos);
		const EditorBox m{ { std::min(p.x, q.x) - o.x, std::min(p.y, q.y) - o.y }, { std::max(p.x, q.x) - o.x, std::max(p.y, q.y) - o.y } };
		std::vector<int> s = selection();
		const auto& widgets = _presentation.slides[_slide].widgets;
		for (int i = 0; i < (int)widgets.size(); i++)
		{
			const EditorBox b = Editor::box_of(*widgets[i]);
			if (b.lo[0] >= m.lo[0] && b.lo[1] >= m.lo[1] && b.hi[0] <= m.hi[0] && b.hi[1] <= m.hi[1])
				s.push_back(i);
		}
		select(_slide, s);
	}

	// Guide lines and selection rectangle
	void CanvasEditor::draw_guides(ImDrawList* dl) const
	{
		static const ImU32 color = IM_COL32(255, 90, 170, 255);
		const bool shown = _slide >= 0 && _slide < (int)_layout.centers.size();
		// the grid, unless its lines would be too close to be told apart
		if (shown && _editing && _prefs.grid_step >= 1.0f && _prefs.grid_step * slide_camera(_slide).scale() >= 6.0f)
		{
			const view::Camera cam = slide_camera(_slide);
			const ImVec2 o = _layout.slide_min(_slide), size = _layout.size(_slide);
			const ImU32 ink = IM_COL32(128, 140, 165, 55);
			for (float x = _prefs.grid_step; x < size.x; x += _prefs.grid_step)
				dl->AddLine(cam.to_screen(ImVec2(o.x + x, o.y)), cam.to_screen(ImVec2(o.x + x, o.y + size.y)), ink);
			for (float y = _prefs.grid_step; y < size.y; y += _prefs.grid_step)
				dl->AddLine(cam.to_screen(ImVec2(o.x, o.y + y)), cam.to_screen(ImVec2(o.x + size.x, o.y + y)), ink);
		}
		if (shown && _editing && _slide < (int)_presentation.slides.size())
		{
			const view::Camera cam = slide_camera(_slide);
			const ImVec2 o = _layout.slide_min(_slide), size = _layout.size(_slide);
			for (int axis = 0; axis < 2; axis++)
				for (const float at : _presentation.slides[_slide].guides[axis])
					dl->AddLine(cam.to_screen(axis == 0 ? ImVec2(o.x + at, o.y) : ImVec2(o.x, o.y + at)),
						cam.to_screen(axis == 0 ? ImVec2(o.x + at, o.y + size.y) : ImVec2(o.x + size.x, o.y + at)), IM_COL32(60, 210, 200, 200), 1.0f);
		}
		if (shown)
			for (const Editor::Guide& g : _editor.drag().guides)
			{
				const ImVec2 o = _layout.slide_min(_slide);
				const ImVec2 a = g.axis == 0 ? ImVec2(o.x + g.at, o.y + g.from) : ImVec2(o.x + g.from, o.y + g.at);
				const ImVec2 b = g.axis == 0 ? ImVec2(o.x + g.at, o.y + g.to) : ImVec2(o.x + g.to, o.y + g.at);
				const view::Camera cam = slide_camera(_slide);
				dl->AddLine(cam.to_screen(a), cam.to_screen(b), color, 1.0f);
			}
		if (_grab == Marquee)
		{
			const ImVec2 p = _grab_mouse, q = ImGui::GetIO().MousePos;
			const ImVec2 a(std::min(p.x, q.x), std::min(p.y, q.y)), b(std::max(p.x, q.x), std::max(p.y, q.y));
			dl->AddRectFilled(a, b, IM_COL32(90, 160, 255, 40));
			dl->AddRect(a, b, IM_COL32(90, 160, 255, 255));
		}
	}

	bool CanvasEditor::guide_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (!_editing || _slide < 0 || _slide >= (int)_presentation.slides.size() || _slide >= (int)_layout.centers.size())
			return _guide_axis = -1, false;
		model::Slide& slide = _presentation.slides[_slide];
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 world = cam.to_world(io.MousePos), o = _layout.slide_min(_slide), size = _layout.size(_slide);
		const ImVec2 at(world.x - o.x, world.y - o.y);
		if (_guide_axis < 0)
		{
			if (io.WantCaptureMouse || slide.locked || at.x < 0.0f || at.y < 0.0f || at.x > size.x || at.y > size.y)
				return false;
			const float reach = 5.0f / std::max(cam.scale(), 1e-6f);
			for (int axis = 0; axis < 2; axis++)
				for (int i = 0; i < (int)slide.guides[axis].size(); i++)
					if (std::fabs(slide.guides[axis][i] - (axis == 0 ? at.x : at.y)) <= reach)
					{
						ImGui::SetMouseCursor(axis == 0 ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
						if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
							return false;
						_guide_axis = axis, _guide_index = i;
						_camera_controller.pressed = _camera_controller.dragged = false;
						return true;
					}
			return false;
		}
		auto& lines = slide.guides[_guide_axis];
		if (_guide_index >= (int)lines.size())
			return _guide_axis = -1, false;
		ImGui::SetMouseCursor(_guide_axis == 0 ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
		const float to = std::round(_guide_axis == 0 ? at.x : at.y);
		lines[_guide_index] = to;
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			if (to < 0.0f || to > (_guide_axis == 0 ? size.x : size.y))
				lines.erase(lines.begin() + _guide_index);
			_guide_axis = -1;
			touch();
		}
		return true;
	}
}
