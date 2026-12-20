// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode on the view: selection of several widgets, groups, order, alignment, guides, context menu, text edited in place

#include "ui/app.h"
#include "common/i18n.h"
#include "media/pdf_render.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace ui
{
	static constexpr float snap_pixels = 6.0f;			// a moved edge closer than that to a guide takes its place
	static constexpr float min_edit_pixels = 10.0f;		// a text smaller than that on screen is framed before its edition
	static constexpr float pi = 3.14159265358979f;

	// ---- Selection ----

	// Box of a widget in slide units, its angle included
	App::Box App::box_of(const model::Widget& w)
	{
		const float a = w.angle * pi / 180.0f, cs = std::fabs(std::cos(a)), sn = std::fabs(std::sin(a));
		const float hw = (w.frame.w * cs + w.frame.h * sn) * 0.5f, hh = (w.frame.w * sn + w.frame.h * cs) * 0.5f;
		const float cx = w.frame.x + w.frame.w * 0.5f, cy = w.frame.y + w.frame.h * 0.5f;
		return { { cx - hw, cy - hh }, { cx + hw, cy + hh } };
	}

	// Box around several widgets
	App::Box App::box_of(const std::vector<std::unique_ptr<model::Widget>>& widgets, const std::vector<int>& indices)
	{
		App::Box all{ { FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX } };
		for (int i : indices)
		{
			const App::Box b = box_of(*widgets[i]);
			for (int k = 0; k < 2; k++)
				all.lo[k] = std::min(all.lo[k], b.lo[k]), all.hi[k] = std::max(all.hi[k], b.hi[k]);
		}
		return all;
	}

	std::vector<int> App::selection() const
	{
		std::vector<int> out;
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return out;
		const auto& widgets = _presentation.slides[_slide].widgets;
		const int n = (int)widgets.size();
		if (_widget < 0 || _widget >= n)
			return out;
		std::vector<char> in(n, 0);
		in[_widget] = 1;
		if (_more_slide == _slide && _more_widget == _widget)
			for (int k : _more)
				if (k >= 0 && k < n)
					in[k] = 1;
		for (int i = 0; i < n; i++)
			if (in[i] && widgets[i]->group)
				for (int k = 0; k < n; k++)
					if (widgets[k]->group == widgets[i]->group)
						in[k] = 1;
		for (int i = 0; i < n; i++)
			if (in[i])
				out.push_back(i);
		return out;
	}

	bool App::is_locked(int slide, int widget) const
	{
		if (slide < 0 || slide >= (int)_presentation.slides.size())
			return false;
		const model::Slide& s = _presentation.slides[slide];
		return s.locked || (widget >= 0 && widget < (int)s.widgets.size() && s.widgets[widget]->locked);
	}

	std::vector<int> App::free_selection() const
	{
		std::vector<int> s = selection();
		s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return is_locked(_slide, i); }), s.end());
		return s;
	}

	bool App::refuse_locked(int slide)
	{
		if (is_locked(slide))
			return status(TR("MSG_LOCKED"), true), true;
		return false;
	}

	bool App::is_selected(int slide, int widget) const
	{
		if (slide != _slide)
			return false;
		const std::vector<int> s = selection();
		return std::find(s.begin(), s.end(), widget) != s.end();
	}

	void App::select(int slide, const std::vector<int>& widgets)
	{
		_slide = _more_slide = slide;
		_widget = _more_widget = widgets.empty() ? -1 : widgets.back();
		_more = widgets;
	}

	// Ctrl+click or Shift+click: adds the widget to the selection or takes it out
	void App::toggle_selected(int slide, int widget)
	{
		std::vector<int> s = slide == _slide ? selection() : std::vector<int>();
		if (std::find(s.begin(), s.end(), widget) == s.end())
			s.push_back(widget);
		else
		{
			// a group leaves whole
			const auto& widgets = _presentation.slides[slide].widgets;
			const int group = widgets[widget]->group;
			s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return i == widget || (group && widgets[i]->group == group); }), s.end());
		}
		select(slide, s);
	}

	void App::select_all()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return;
		std::vector<int> all;
		for (int i = 0; i < (int)_presentation.slides[_slide].widgets.size(); i++)
			all.push_back(i);
		select(_slide, all);
	}

	// The locked widgets stay, with a message
	void App::delete_selection()
	{
		const std::vector<int> s = free_selection();
		if (s.size() < selection().size())
			status(TR("MSG_LOCKED"), true);
		if (s.empty())
			return;
		auto& widgets = _presentation.slides[_slide].widgets;
		for (size_t i = s.size(); i-- > 0; )
			widgets.erase(widgets.begin() + s[i]);
		select(_slide, {});
		touch();
	}

	void App::insert_widgets(std::vector<std::unique_ptr<model::Widget>> added)
	{
		if (refuse_locked(_slide))
			return;
		for (auto& w : added)
			w->locked = false;
		auto& widgets = _presentation.slides[_slide].widgets;
		// the groups of the copies are not the ones of their originals
		int next = 1;
		for (const auto& w : widgets)
			next = std::max(next, w->group + 1);
		std::map<int, int> groups;
		for (auto& w : added)
			if (w->group)
			{
				const auto it = groups.emplace(w->group, next);
				if (it.second)
					next++;
				w->group = it.first->second;
			}
		// so are their numbers: a connector follows the copies, or stays in place when its widgets were not copied
		std::map<int, int> ids;
		next = 1;
		for (const auto& w : widgets)
			next = std::max(next, w->id + 1);
		for (auto& w : added)
			if (w->id)
				w->id = ids[w->id] = next++;
		for (auto& w : added)
			if (model::is_connector(*w))
				for (auto& end : static_cast<model::ShapeWidget&>(*w).ends)
				{
					const auto it = ids.find(end.id);
					end.id = it == ids.end() ? 0 : it->second;
				}
		const std::vector<int> s = selection();
		const int at = s.empty() ? (int)widgets.size() : s.back() + 1;
		std::vector<int> inserted;
		for (int i = 0; i < (int)added.size(); i++)
			inserted.push_back(at + i);
		widgets.insert(widgets.begin() + at, std::make_move_iterator(added.begin()), std::make_move_iterator(added.end()));
		select(_slide, inserted);
		touch();
	}

	// The copies are slightly shifted, to be seen
	void App::duplicate_selection()
	{
		std::vector<std::unique_ptr<model::Widget>> copies;
		for (int i : selection())
		{
			copies.push_back(_presentation.slides[_slide].widgets[i]->clone());
			shift_widget(*copies.back(), 20.0f, 20.0f);
		}
		if (!copies.empty())
			insert_widgets(std::move(copies));
	}

	// Groups the selected widgets, or ungroups them
	void App::group_selection(bool on)
	{
		const std::vector<int> s = selection();
		if (s.empty() || (on && s.size() < 2) || refuse_locked(_slide))
			return;
		auto& widgets = _presentation.slides[_slide].widgets;
		int group = 0;
		if (on)
			for (const auto& w : widgets)
				group = std::max(group, w->group);
		for (int i : s)
			widgets[i]->group = on ? group + 1 : 0;
		select(_slide, s);
		touch();
	}

	// Moves the selected widgets to the front or to the back; their relative order is kept
	void App::order_selection(Order order)
	{
		const std::vector<int> s = selection();
		if (s.empty() || refuse_locked(_slide))
			return;
		auto& widgets = _presentation.slides[_slide].widgets;
		const int n = (int)widgets.size();
		std::vector<int> rank;									// indices in their new order
		std::vector<char> in(n, 0);
		for (int i : s)
			in[i] = 1;
		for (int i = 0; i < n; i++)
			rank.push_back(i);
		if (order == Order::Front || order == Order::Back)
			std::stable_partition(rank.begin(), rank.end(), [&](int i) { return (in[i] != 0) == (order == Order::Back); });
		else if (order == Order::Forward)
		{
			for (int i = n - 2; i >= 0; i--)
				if (in[rank[i]] && !in[rank[i + 1]])
					std::swap(rank[i], rank[i + 1]);
		}
		else
			for (int i = 1; i < n; i++)
				if (in[rank[i]] && !in[rank[i - 1]])
					std::swap(rank[i], rank[i - 1]);
		if (std::is_sorted(rank.begin(), rank.end()))
			return;
		std::vector<std::unique_ptr<model::Widget>> sorted;
		std::vector<int> selected;
		int primary = -1;
		for (int i : rank)
		{
			if (in[i] && i != _widget)
				selected.push_back((int)sorted.size());
			if (i == _widget)
				primary = (int)sorted.size();
			sorted.push_back(std::move(widgets[i]));
		}
		selected.push_back(primary);							// last: it stays the one of the properties
		widgets = std::move(sorted);
		select(_slide, selected);
		touch();
	}

	// Aligns or distributes the selection; a widget alone is aligned on the slide
	void App::align_selection(Align align)
	{
		std::vector<int> s = free_selection();
		if (s.empty())
			return;
		auto& widgets = _presentation.slides[_slide].widgets;
		// the connectors follow
		s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return model::is_connector(*widgets[i]); }), s.end());
		if (s.empty())
			return;
		// a group moves as one
		std::vector<std::vector<int>> units;
		for (int i : s)
		{
			const int group = widgets[i]->group;
			auto it = std::find_if(units.begin(), units.end(), [&](const std::vector<int>& u) { return group && widgets[u[0]]->group == group; });
			if (it == units.end())
				units.push_back({ i });
			else
				it->push_back(i);
		}
		auto move = [&](const std::vector<int>& unit, int axis, float by) {
			for (int i : unit)
				(axis == 0 ? widgets[i]->frame.x : widgets[i]->frame.y) += by;
		};
		if (align == Align::SpreadH || align == Align::SpreadV)
		{
			const int axis = align == Align::SpreadH ? 0 : 1;
			if (units.size() < 3)
				return;
			// the first and the last stay, the gaps between become equal
			std::sort(units.begin(), units.end(), [&](const auto& a, const auto& b) {
				const Box p = box_of(widgets, a), q = box_of(widgets, b);
				return p.lo[axis] + p.hi[axis] < q.lo[axis] + q.hi[axis];
			});
			float sum = 0.0f;
			for (const auto& u : units)
				sum += box_of(widgets, u).hi[axis] - box_of(widgets, u).lo[axis];
			float at = box_of(widgets, units.front()).lo[axis];
			const float gap = (box_of(widgets, units.back()).hi[axis] - at - sum) / (units.size() - 1);
			for (const auto& u : units)
			{
				const Box b = box_of(widgets, u);
				move(u, axis, at - b.lo[axis]);
				at += b.hi[axis] - b.lo[axis] + gap;
			}
		}
		else
		{
			// one alone goes to the edge of the slide, several to the box around them
			const int axis = align >= Align::Top ? 1 : 0, place = ((int)align) % 3;
			const float d = _presentation.slide_diameter;
			const Box all = units.size() == 1 ? Box{ { 0.0f, 0.0f }, { d, d } } : box_of(widgets, s);
			for (const auto& u : units)
			{
				const Box b = box_of(widgets, u);
				move(u, axis, place == 0 ? all.lo[axis] - b.lo[axis] : place == 2 ? all.hi[axis] - b.hi[axis]
					: (all.lo[axis] + all.hi[axis] - b.lo[axis] - b.hi[axis]) * 0.5f);
			}
		}
		touch();
	}

	// ---- Guides ----

	// Boxes on which a move can snap: the other widgets and the slide
	std::vector<App::Box> App::snap_targets() const
	{
		std::vector<Box> out;
		const auto& widgets = _presentation.slides[_slide].widgets;
		for (int i = 0; i < (int)widgets.size(); i++)
			if (!model::is_connector(*widgets[i]) && std::find(_grab_list.begin(), _grab_list.end(), i) == _grab_list.end())
				out.push_back(box_of(*widgets[i]));
		// the slide: its centre, and its edges when it is a square
		const float d = _presentation.slide_diameter, m = _presentation.slide_shape == model::SlideShape::Square ? 0.0f : d * 0.5f;
		out.push_back({ { m, m }, { d - m, d - m } });
		return out;
	}

	float App::snap(int axis, const float* edges, int count) const
	{
		if (!_prefs.snap_guides || ImGui::GetIO().KeyCtrl)
			return 0.0f;
		float best = snap_pixels / std::max(slide_camera(_slide).scale(), 1e-6f), by = 0.0f;
		for (const Box& t : snap_targets())
			for (float line : { t.lo[axis], (t.lo[axis] + t.hi[axis]) * 0.5f, t.hi[axis] })
				for (int i = 0; i < count; i++)
					if (std::fabs(line - edges[i]) < best)
						best = std::fabs(line - edges[i]), by = line - edges[i];
		return by;
	}

	// Adds the guide lines of the edges that have snapped
	void App::add_guides(int axis, const float* edges, int count, const Box& moved)
	{
		if (!_prefs.snap_guides || ImGui::GetIO().KeyCtrl)
			return;
		const int other = 1 - axis;
		for (const Box& t : snap_targets())
			for (float line : { t.lo[axis], (t.lo[axis] + t.hi[axis]) * 0.5f, t.hi[axis] })
				for (int i = 0; i < count; i++)
					if (std::fabs(line - edges[i]) < 0.01f)
					{
						// from the far end of one to the far end of the other; at the centre of a disc, the whole slide
						Guide g{ axis, line, std::min(t.lo[other], moved.lo[other]), std::max(t.hi[other], moved.hi[other]) };
						if (t.lo[0] == t.hi[0])
							g.from = 0.0f, g.to = _presentation.slide_diameter;
						_guides.push_back(g);
					}
	}

	// Moves the grabbed widgets by a distance since the press, with snapping
	void App::move_grabbed(float dx, float dy)
	{
		auto& widgets = _presentation.slides[_slide].widgets;
		// from the places at the press: the snap of the last frame must not add up
		Box box{ { FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX } };
		bool moved = false;
		for (size_t k = 0; k < _grab_list.size() && k < _grab_frames.size(); k++)
		{
			if (_grab_list[k] >= (int)widgets.size())
				return;
			model::Widget& w = *widgets[_grab_list[k]];
			if (model::is_connector(w))
				continue;
			const model::Rect now = w.frame;
			w.frame = _grab_frames[k];
			const Box b = box_of(w);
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
		for (size_t k = 0; k < _grab_list.size() && k < _grab_frames.size(); k++)
		{
			if (model::is_connector(*widgets[_grab_list[k]]))
			{
				// its free ends only: the others follow their widgets
				auto& ends = static_cast<model::ShapeWidget&>(*widgets[_grab_list[k]]).ends;
				for (int i = 0; i < 2; i++)
				{
					const model::Point p{ _grab_ends[k][i].x + by[0], _grab_ends[k][i].y + by[1] };
					if (!ends[i].id && (p.x != ends[i].at.x || p.y != ends[i].at.y))
						ends[i].at = p, moved = true;
				}
				continue;
			}
			model::Rect& f = widgets[_grab_list[k]]->frame;
			const float x = _grab_frames[k].x + by[0], y = _grab_frames[k].y + by[1];
			moved |= x != f.x || y != f.y;
			f.x = x, f.y = y;
		}
		if (moved)
			touch();
	}

	// Keeps the places of the widgets at the press, from which the move is computed
	void App::begin_widget_grab()
	{
		const model::Widget& w = *selected_widget();
		_grab_frame = w.frame;
		_grab_angle = w.angle;
		_grab_list = _grab == Move && !edited_points() ? free_selection() : std::vector<int>{ _widget };
		_grab_group = (_grab == Rotate || (_grab > 0 && _grab < Move)) && !edited_points() && selection().size() > 1;
		if (_grab_group)
			_grab_list = free_selection();
		_grab_frames.clear();
		_grab_ends.clear();
		for (int i : _grab_list)
		{
			const model::Widget& g = *_presentation.slides[_slide].widgets[i];
			_grab_frames.push_back(g.frame);
			_grab_ends.emplace_back();
			if (model::is_connector(g))
				for (int k = 0; k < 2; k++)
					_grab_ends.back()[k] = static_cast<const model::ShapeWidget&>(g).ends[k].at;
		}
		if (_grab_group)
			begin_group_grab();
	}

	// End of the selection rectangle
	void App::end_marquee()
	{
		if (_slide < 0 || _slide >= (int)_layout.centers.size())
			return;
		// the widgets wholly inside, with the ones already selected
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 o = _layout.slide_min(_slide), p = cam.to_world(_grab_mouse), q = cam.to_world(ImGui::GetIO().MousePos);
		const Box m{ { std::min(p.x, q.x) - o.x, std::min(p.y, q.y) - o.y }, { std::max(p.x, q.x) - o.x, std::max(p.y, q.y) - o.y } };
		std::vector<int> s = selection();
		const auto& widgets = _presentation.slides[_slide].widgets;
		for (int i = 0; i < (int)widgets.size(); i++)
		{
			const Box b = box_of(*widgets[i]);
			if (b.lo[0] >= m.lo[0] && b.lo[1] >= m.lo[1] && b.hi[0] <= m.hi[0] && b.hi[1] <= m.hi[1])
				s.push_back(i);
		}
		select(_slide, s);
	}

	// Guide lines and selection rectangle
	void App::draw_guides(ImDrawList* dl) const
	{
		static const ImU32 color = IM_COL32(255, 90, 170, 255);
		if (_slide >= 0 && _slide < (int)_layout.centers.size())
			for (const Guide& g : _guides)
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

	// ---- Slides ----

	void App::add_slide()
	{
		auto& slides = _presentation.slides;
		const int at = _slide >= 0 && _slide < (int)slides.size() ? _slide + 1 : (int)slides.size();
		slides.insert(slides.begin() + at, model::Slide());
		select(at, {});
		touch();
	}

	void App::duplicate_slide()
	{
		auto& slides = _presentation.slides;
		if (_slide < 0 || _slide >= (int)slides.size())
			return;
		slides.insert(slides.begin() + _slide + 1, slides[_slide].clone());
		select(_slide + 1, {});
		touch();
	}

	void App::delete_slide()
	{
		auto& slides = _presentation.slides;
		if (_slide < 0 || _slide >= (int)slides.size() || refuse_locked(_slide))
			return;
		slides.erase(slides.begin() + _slide);
		_presentation.clean_links();
		select(std::min(_slide, (int)slides.size() - 1), {});
		touch();
	}

	// Moves a slide to another place in the list
	void App::move_slide(int from, int to)
	{
		auto& slides = _presentation.slides;
		const int n = (int)slides.size();
		if (from < 0 || from >= n || to < 0 || to >= n || from == to)
			return;
		if (from < to)
			std::rotate(slides.begin() + from, slides.begin() + from + 1, slides.begin() + to + 1);
		else
			std::rotate(slides.begin() + to, slides.begin() + from, slides.begin() + from + 1);
		select(to, {});
		touch();
	}

	// Moves a widget in the list, that is, in the order of drawing
	void App::move_widget(int from, int to)
	{
		if (refuse_locked(_slide))
			return;
		auto& widgets = _presentation.slides[_slide].widgets;
		const int n = (int)widgets.size();
		if (from < 0 || from >= n || to < 0 || to >= n || from == to)
			return;
		if (from < to)
			std::rotate(widgets.begin() + from, widgets.begin() + from + 1, widgets.begin() + to + 1);
		else
			std::rotate(widgets.begin() + to, widgets.begin() + from, widgets.begin() + from + 1);
		select(_slide, { to });
		touch();
	}

	// ---- Context menu ----

	// Right click: selects what is under the mouse, then opens the menu
	void App::context_click(const ImVec2& screen)
	{
		const ImVec2 world = _camera.to_world(screen);
		const int slide = _layout.slide_at(world);
		const int widget = slide >= 0 ? _layout.widget_at(_presentation, slide, world) : -1;
		if (widget < 0)
			select(slide, {});
		else if (!is_selected(slide, widget))
			select(slide, { widget });
		_context_world = world;
		_open_context = true;
	}

	void App::context_menu()
	{
		if (_open_context)
			ImGui::OpenPopup("##context");
		_open_context = false;
		if (!ImGui::BeginPopup("##context"))
			return;
		if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			ImGui::CloseCurrentPopup();
		const std::vector<int> s = selection();
		const bool locked = is_locked(_slide), all_locked = !s.empty() && free_selection().empty();
		const bool slide = _slide >= 0 && _slide < (int)_presentation.slides.size();
		if (!s.empty())
		{
			if (s.size() == 1 && !all_locked && inline_text(*selected_widget()) && ImGui::MenuItem(TR("MENU_EDIT_TEXT"), TR("KEY_ENTER")))
				edit_inline();
			if (s.size() == 1 && selected_widget()->type() == model::WidgetType::Text && ImGui::MenuItem(TR("MENU_MARKDOWN_EDITOR")))
				open_markdown_editor();
			if (s.size() == 1 && selected_widget()->type() == model::WidgetType::Script && ImGui::MenuItem(TR("MENU_EDIT_CODE"), TR("KEY_ENTER")))
				open_script_editor();
			if (s.size() == 1 && !all_locked && selected_widget()->type() == model::WidgetType::Data && ImGui::MenuItem(TR("DATA_EDIT"), TR("KEY_ENTER")))
				_edit_data = true;
			if (ImGui::MenuItem(TR("MENU_FRAME")))
				go_to(_slide, _widget);
			ImGui::Separator();
		}
		else if (slide)
		{
			if (ImGui::BeginMenu(TR("MENU_ADD"), !locked))
			{
				// the new widget comes under the mouse
				const size_t count = _presentation.slides[_slide].widgets.size();
				if (ImGui::MenuItem(TR("BTN_ADD_TEXT")))
					add_widget(model::WidgetType::Text);
				if (ImGui::MenuItem(TR("BTN_ADD_IMAGE")))
					add_widget(model::WidgetType::Image);
				if (ImGui::MenuItem(TR("BTN_ADD_CODE")))
					add_widget(model::WidgetType::Code);
				if (ImGui::MenuItem(TR("BTN_ADD_SCRIPT")))
					add_widget(model::WidgetType::Script);
				if (ImGui::MenuItem(TR("BTN_ADD_FORM")))
					add_widget(model::WidgetType::Form);
				if (ImGui::BeginMenu(TR("BTN_ADD_SHAPE")))
				{
					model::ShapeWidget::Kind kind = model::ShapeWidget::Kind::Freehand;
					if (shape_grid(kind))
					{
						add_widget(model::WidgetType::Shape, kind);
						ImGui::CloseCurrentPopup();
					}
					ImGui::EndMenu();
				}
				if (ImGui::MenuItem(TR("SHAPE_CONNECTOR")))
					set_tool(Tool::Connector);
				if (ImGui::MenuItem(TR("BTN_ADD_MEDIA")))
					add_widget(model::WidgetType::Media);
				if (ImGui::MenuItem(TR("BTN_ADD_DRAWING")))
					add_widget(model::WidgetType::Drawing);
				if (ImGui::BeginMenu(TR("BTN_ADD_DATA")))
				{
					data_menu();
					ImGui::EndMenu();
				}
				if (ImGui::MenuItem(TR("BTN_ADD_QR")))
					add_widget(model::WidgetType::Qr);
				if (ImGui::MenuItem(TR("BTN_ADD_CLOCK")))
					add_widget(model::WidgetType::Clock);
				if (ImGui::MenuItem(TR("BTN_ADD_POLL")))
					add_widget(model::WidgetType::Poll);
				if (ImGui::MenuItem(TR("BTN_ADD_CAMERA")))
					add_widget(model::WidgetType::Camera);
				if (ImGui::MenuItem(TR("BTN_ADD_PRESENTATION")))
					add_presentation_button();
				if (ImGui::MenuItem(TR("BTN_ADD_THUMBNAIL")))
					add_presentation_thumbnail();
				if (media::pdf::available() && ImGui::MenuItem(TR("BTN_ADD_PDF")))
					add_pdf();
				model::Widget* added = selected_widget();
				if (added && _presentation.slides[_slide].widgets.size() > count)
				{
					const ImVec2 o = _layout.slide_min(_slide), at = _layout.to_slide(_slide, _context_world);
					added->frame.x = at.x - o.x - added->frame.w * 0.5f;
					added->frame.y = at.y - o.y - added->frame.h * 0.5f;
				}
				ImGui::EndMenu();
			}
			if (ImGui::MenuItem(TR("MENU_FRAME")))
				go_to(_slide, -1);
			ImGui::Separator();
		}
		if (slide)
		{
			if (ImGui::MenuItem(TR("MENU_CUT"), "Ctrl+X", false, !locked && !all_locked))
				copy_selection(true);
			if (ImGui::MenuItem(TR("MENU_COPY"), "Ctrl+C"))
				copy_selection(false);
			copy_items();
			if (s.empty() && ImGui::MenuItem(TR("MENU_SAVE_MODEL")))
				ask_save_model();
			if (s.empty() && ImGui::MenuItem(TR("BTN_JOIN"), nullptr, false, !locked && _presentation.slides.size() > 1))
				start_join();
		}
		if (ImGui::MenuItem(TR("MENU_PASTE"), "Ctrl+V", false, clipboard_has_content()))
			paste();
		if (!slide && ImGui::MenuItem(TR("BTN_ADD_SLIDE")))
			_open_library = true;
		if (slide)
		{
			if (ImGui::MenuItem(TR("BTN_DUPLICATE"), s.empty() ? nullptr : "Ctrl+D"))
				s.empty() ? duplicate_slide() : duplicate_selection();
			if (ImGui::MenuItem(TR("BTN_DELETE"), s.empty() ? nullptr : TR("KEY_DELETE"), false, !locked && !all_locked))
				s.empty() ? delete_slide() : delete_selection();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_SELECT_ALL"), "Ctrl+A"))
				select_all();
			// the new state is the opposite of the one of the widget of the properties
			model::Slide& shown = _presentation.slides[_slide];
			bool visible = s.empty() ? shown.visible : selected_widget()->visible, lock = s.empty() ? shown.locked : selected_widget()->locked;
			const bool see = ImGui::MenuItem(TR("PROP_VISIBLE"), nullptr, &visible), hold = ImGui::MenuItem(TR("PROP_LOCKED"), nullptr, &lock);
			if (see || hold)
			{
				if (s.empty())
					shown.visible = visible, shown.locked = lock;
				for (int i : s)
					(see ? shown.widgets[i]->visible : shown.widgets[i]->locked) = see ? visible : lock;
				touch();
			}
		}
		if (!s.empty() && !locked && !all_locked)
			arrange_items();
		ImGui::Separator();
		if (slide && ImGui::MenuItem(TR("PANEL_PROPERTIES"), "F4", _show_widget))
			toggle_properties();
		if (s.empty() && ImGui::MenuItem(TR("MENU_PROPERTIES"), nullptr, _show_properties))
			_show_properties = !_show_properties;
		ImGui::EndPopup();
	}

	void App::arrange_items()
	{
		const std::vector<int> s = selection();
		if (s.empty())
			return;
		const auto& widgets = _presentation.slides[_slide].widgets;
		bool grouped = false, one_group = widgets[s[0]]->group != 0;
		for (int i : s)
			grouped |= widgets[i]->group != 0, one_group &= widgets[i]->group == widgets[s[0]]->group;
		if (ImGui::MenuItem(TR("MENU_GROUP"), "Ctrl+G", false, s.size() > 1 && !one_group))
			group_selection(true);
		if (ImGui::MenuItem(TR("MENU_UNGROUP"), "Ctrl+Shift+G", false, grouped))
			group_selection(false);
		const int linkable = (int)std::count_if(s.begin(), s.end(), [&](int i) { return !model::is_connector(*widgets[i]); });
		if (ImGui::MenuItem(TR("MENU_CONNECT"), nullptr, false, linkable > 1))
		{
			connect_selection();
			return;
		}
		if (ImGui::BeginMenu(TR("MENU_COMBINE"), selected_shapes().size() > 1))
		{
			static const char* keys[] = { "COMBINE_UNION", "COMBINE_DIFFERENCE", "COMBINE_INTERSECTION", "COMBINE_EXCLUSION" };
			for (int i = 0; i < 4; i++)
				if (ImGui::MenuItem(TR(keys[i])))
					combine_selection((view::Boolean)i);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(TR("MENU_ORDER")))
		{
			static const char* keys[] = { "ORDER_FRONT", "ORDER_FORWARD", "ORDER_BACKWARD", "ORDER_BACK" };
			for (int i = 0; i < 4; i++)
				if (ImGui::MenuItem(TR(keys[i])))
					order_selection((Order)i);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(TR("MENU_ALIGN")))
		{
			static const char* keys[] = { "OBJ_LEFT", "OBJ_CENTER", "OBJ_RIGHT", "OBJ_TOP", "OBJ_MIDDLE", "OBJ_BOTTOM", "OBJ_SPREAD_H", "OBJ_SPREAD_V" };
			for (int i = 0; i < 8; i++)
			{
				if (i == 3 || i == 6)
					ImGui::Separator();
				if (ImGui::MenuItem(TR(keys[i]), nullptr, false, i < 6 || s.size() > 2))
					align_selection((Align)i);
			}
			ImGui::EndMenu();
		}
	}

	// ---- Text edited in place ----

	std::string* App::inline_text(model::Widget& w, float* size)
	{
		switch (w.type())
		{
		case model::WidgetType::Text:
		{
			auto& t = static_cast<model::TextWidget&>(w);
			if (size)
				*size = t.size;
			return &t.markdown;
		}
		case model::WidgetType::Code:
		{
			auto& c = static_cast<model::CodeWidget&>(w);
			if (size)
				*size = c.size;
			return &c.code;
		}
		case model::WidgetType::Shape:
		{
			auto& s = static_cast<model::ShapeWidget&>(w);
			if (size)
				*size = s.text_size;
			return s.is_closed() ? &s.text : nullptr;
		}
		default:
			return nullptr;
		}
	}

	// Opens the editor of the selected widget: over it for a text, in a window for a script. False if it has none
	bool App::edit_inline()
	{
		model::Widget* widget = selected_widget();
		if (_editing && !_presenting && widget && widget->type() == model::WidgetType::Script)
		{
			open_script_editor();
			return true;
		}
		if (_editing && !_presenting && widget && widget->type() == model::WidgetType::Data && !is_locked(_slide, _widget))
		{
			_edit_data = true;
			return true;
		}
		float size = 0.0f;
		if (!_editing || _presenting || !widget || is_locked(_slide, _widget) || _tool != Tool::None || edited_points() || !inline_text(*widget, &size))
			return false;
		if (size * slide_camera(_slide).scale() < min_edit_pixels)
			go_to(_slide, _widget);
		_in_place = true;
		_inline_focus = 2;
		_inline_frame = ImGui::GetFrameCount();
		_inline_slide = _slide, _inline_widget = _widget;
		return true;
	}

	// Text edited directly on the slide
	void App::inline_editor()
	{
		if (!_in_place || _inline_frame == ImGui::GetFrameCount())
			return;
		model::Widget* widget = selected_widget();
		float size = 0.0f;
		std::string* text = widget ? inline_text(*widget, &size) : nullptr;
		if (!text || !_editing || _presenting || _slide != _inline_slide || _widget != _inline_widget)
		{
			_in_place = false;
			return;
		}
		// over the widget, upright, inside the view and never too small to type in
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 c = cam.to_screen(_layout.widget_center(_slide, widget->frame)), vp = _camera.viewport_pos(), vs = _camera.viewport_size();
		const float scale = cam.scale(), px = std::clamp(size * scale, min_edit_pixels, 160.0f);
		const float ww = std::max(widget->frame.w * scale, px * 8.0f), wh = std::max(widget->frame.h * scale, px * 2.2f);
		const ImVec2 a(std::max(c.x - ww * 0.5f, vp.x), std::max(c.y - wh * 0.5f, vp.y));
		const ImVec2 b(std::min(c.x + ww * 0.5f, vp.x + vs.x), std::min(c.y + wh * 0.5f, vp.y + vs.y));
		if (b.x - a.x < 20.0f || b.y - a.y < 20.0f)
		{
			// out of the view; while the camera flies to the widget, it comes
			if (!_camera.animating())
				_in_place = false;
			return;
		}
		auto rgba = [](uint32_t v) { return IM_COL32(v >> 24 & 0xFF, v >> 16 & 0xFF, v >> 8 & 0xFF, 255); };
		ImFont* font = _window.font("text");
		ImU32 back = rgba(_presentation.slide_shape == model::SlideShape::None ? _prefs.background : _presentation.slide_color);
		ImU32 fore = ImGui::GetColorU32(ImGuiCol_Text);
		const bool light = _prefs.light();
		if (widget->type() == model::WidgetType::Text)
		{
			const auto& t = static_cast<model::TextWidget&>(*widget);
			font = _font_cache.get(t.font, _presentation, font);
			fore = rgba(t.color);
		}
		else if (widget->type() == model::WidgetType::Shape)
			fore = rgba(static_cast<model::ShapeWidget&>(*widget).text_color);
		else
			font = _window.font("mono"), back = IM_COL32(20, 22, 28, 255), fore = IM_COL32(225, 228, 235, 255);
		if (light)													// the renderer swaps the greys: the colours of the fields are as readable
			back = IM_COL32(246, 247, 250, 255), fore = IM_COL32(35, 38, 46, 255);

		ImGui::SetNextWindowPos(a);
		ImGui::SetNextWindowSize(ImVec2(b.x - a.x, b.y - a.y));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, back);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, back);
		ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(90, 160, 255, 255));
		ImGui::Begin("##inline", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);
		_inline_field.menu_size = ImGui::GetStyle().FontSizeBase;
		ImGui::PushFont(font, px);
		ImGui::PushStyleColor(ImGuiCol_Text, fore);
		if (_inline_focus > 0)
			_inline_focus--, ImGui::SetNextWindowFocus();
		const bool code = widget->type() == model::WidgetType::Code;
		_inline_field.set_language(code ? static_cast<model::CodeWidget&>(*widget).language : "");
		if (_inline_field.edit("##inline_text", *text, ImVec2(b.x - a.x, b.y - a.y), code ? nullptr : &_checker, widget->type() == model::WidgetType::Text))
			touch();
		ImGui::PopStyleColor();
		ImGui::PopFont();
		ImGui::End();
		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar(3);

		// Escape or a click elsewhere ends the edition; the menu of a misspelled word belongs to it
		const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
		const bool outside = (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right))
			&& !ImGui::IsMouseHoveringRect(a, b, false);
		if (!popup && !_inline_focus && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || outside))
		{
			_in_place = false;
			ImGui::SetWindowFocus(nullptr);
		}
	}
}
