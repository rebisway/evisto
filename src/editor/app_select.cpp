// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode on the view: selection of several widgets, groups, order, alignment, guides, context menu, text edited in place

#include "app/app.h"
#include "app/camera_controller.h"
#include "model/fields.h"
#include "model/rename.h"
#include <map>
#include <set>
#include "app/data_manager.h"
#include "editor/editor.h"
#include "common/i18n.h"
#include "devices/media/pdf_render.h"
#include "model/widgets/content.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <set>

namespace ui
{
	static constexpr float snap_pixels = 6.0f;			// a moved edge closer than that to a guide takes its place
	static constexpr float min_edit_pixels = 10.0f;		// a text smaller than that on screen is framed before its edition

	// User feedback and history stay with the window.
	App::Box App::box_of(const model::Widget& w) { return Editor::box_of(w); }
	App::Box App::box_of(const std::vector<std::unique_ptr<model::Widget>>& widgets, const std::vector<int>& indices) { return Editor::box_of(widgets, indices); }
	std::vector<int> App::selection() const { return _editor->selection(); }
	bool App::is_locked(int slide, int widget) const { return _editor->is_locked(slide, widget); }
	std::vector<int> App::free_selection() const { return _editor->free_selection(); }
	bool App::is_selected(int slide, int widget) const { return _editor->is_selected(slide, widget); }
	void App::select(int slide, const std::vector<int>& widgets) { _editor->select(slide, widgets); }
	void App::toggle_selected(int slide, int widget) { _editor->toggle_selected(slide, widget); }
	void App::select_all() { _editor->select_all(); }

	bool App::refuse_locked(int slide)
	{
		if (is_locked(slide))
			return status(TR("MSG_LOCKED"), true), true;
		return false;
	}

	void App::delete_selection()
	{
		if (free_selection().size() < selection().size())
			status(TR("MSG_LOCKED"), true);
		if (_editor->delete_selection())
			touch();
	}

	void App::insert_widgets(std::vector<std::unique_ptr<model::Widget>> added)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || refuse_locked(_slide))
			return;
		// Saved function groups keep their internal execution links when reused on a slide.
		using Algo = model::AlgorithmWidget;
		// A function-only group imported while a program node is selected joins that program.
		const auto* selected = selected_widget();
		if (selected && selected->type() == model::WidgetType::Algorithm)
		{
			bool function = false, standalone = false;
			for (const auto& widget : added)
				if (widget->type() == model::WidgetType::Algorithm)
				{
					const auto kind = static_cast<const Algo&>(*widget).kind;
					function |= kind == Algo::Kind::Function;
					standalone |= kind == Algo::Kind::Start || kind == Algo::Kind::Controller;
				}
			if (function && !standalone)
				for (auto& widget : added)
					if (widget->type() == model::WidgetType::Algorithm)
						static_cast<Algo&>(*widget).program = static_cast<const Algo&>(*selected).program;
		}
		using Name = std::pair<std::string,std::string>;
		std::set<Name> used;
		std::map<Name,std::string> renamed;
		for (const auto& widget : _presentation.slides[_slide].widgets)
			if (widget->type() == model::WidgetType::Algorithm)
			{
				const auto& node = static_cast<const Algo&>(*widget);
				used.emplace(node.program,node.name);
			}
		for (auto& widget : added)
			if (widget->type() == model::WidgetType::Algorithm)
			{
				auto& node = static_cast<Algo&>(*widget);
				const std::string original = node.name;
				for (int suffix=2; node.name.empty() || used.count({node.program,node.name}); ++suffix)
					node.name = (original.empty() ? "node" : original) + "_" + std::to_string(suffix);
				used.emplace(node.program,node.name);
				renamed.emplace(Name{node.program,original},node.name);
			}
		for (auto& widget : added)
			if (widget->type() == model::WidgetType::Algorithm)
			{
				auto& node = static_cast<Algo&>(*widget);
				for (int slot=0; slot<node.flow_outputs(); ++slot)
				{
					auto& target = node.flow_target(slot);
					if (!target.empty()) if (auto match = renamed.find({node.program,target}); match != renamed.end()) target = match->second;
				}
			}
		_editor->insert_widgets(std::move(added));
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

	std::set<std::string> App::channel_names()
	{
		_channels_checked = -1.0;
		refresh_channel_rows();
		std::set<std::string> names;
		for (const auto& row : _channel_rows)
			names.insert(row.first);
		return names;
	}

	std::map<std::string, std::string> App::fresh_names(const std::vector<int>& widgets, const std::set<std::string>& used) const
	{
		std::map<std::string, std::string> names;
		std::set<std::string> given;
		for (const ChannelPort& port : channel_ports())
		{
			if (!port.output || port.type != model::PortType::Control || port.slide != _slide || !used.count(port.name) || names.count(port.name)
				|| std::find(widgets.begin(), widgets.end(), port.widget) == widgets.end() || !model::channel_name(port.name) || model::Fields::constant(port.name))
				continue;
			// speed, speed_2, speed_3...
			std::string stem = port.name, name;
			const size_t mark = stem.rfind('_');
			if (mark != std::string::npos && mark + 1 < stem.size() && stem.find_first_not_of("0123456789", mark + 1) == std::string::npos)
				stem.resize(mark);
			for (int n = 2; name.empty() || used.count(name) || given.count(name); n++)
				name = stem + "_" + std::to_string(n);
			names[port.name] = name;
			given.insert(name);
		}
		return names;
	}

	void App::duplicate_with_channels()
	{
		const std::vector<int> selected = selection();
		if (selected.empty() || refuse_locked(_slide))
			return;
		const std::map<std::string, std::string> names = fresh_names(selected, channel_names());
		std::vector<std::unique_ptr<model::Widget>> copies;
		for (int i : selected)
		{
			copies.push_back(_presentation.slides[_slide].widgets[i]->clone());
			shift_widget(*copies.back(), 20.0f, 20.0f);
			// the new names are free: one renaming cannot catch the result of another
			for (const auto& [from, to] : names)
				model::rename_channel(*copies.back(), from, to);
		}
		insert_widgets(std::move(copies));
		_channels_checked = -1.0;
	}

	void App::group_selection(bool on)
	{
		const auto selected = selection();
		if (selected.empty() || (on && selected.size() < 2) || refuse_locked(_slide))
			return;
		if (_editor->group_selection(on))
			touch();
	}

	void App::order_selection(Order order)
	{
		if (selection().empty() || refuse_locked(_slide))
			return;
		if (_editor->order_selection(order))
			touch();
	}

	void App::align_selection(Align align)
	{
		if (_editor->align_selection(align))
			touch();
	}

	// ---- Guides ----

	// Boxes on which a move can snap: the other widgets and the slide
	std::vector<App::Box> App::snap_targets() const
	{
		std::vector<Box> out;
		const auto& widgets = _presentation.slides[_slide].widgets;
		for (int i = 0; i < (int)widgets.size(); i++)
			if (!model::is_connector(*widgets[i]) && std::find(_editor->drag().list.begin(), _editor->drag().list.end(), i) == _editor->drag().list.end())
				out.push_back(box_of(*widgets[i]));
		// the slide: its centre, and its edges when it is a square
		const ImVec2 d = _layout.size(_slide);
		const bool edged = _layout.shape_of(_slide) == model::SlideShape::Square;
		const ImVec2 m(edged ? 0.0f : d.x * 0.5f, edged ? 0.0f : d.y * 0.5f);
		out.push_back({ { m.x, m.y }, { d.x - m.x, d.y - m.y } });
		return out;
	}

	float App::snap(int axis, const float* edges, int count) const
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
		for (const Box& t : _prefs.snap_guides ? snap_targets() : std::vector<Box>())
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
						Editor::Guide g{ axis, line, std::min(t.lo[other], moved.lo[other]), std::max(t.hi[other], moved.hi[other]) };
						if (t.lo[0] == t.hi[0])
							g.from = 0.0f, g.to = axis == 0 ? _layout.size(_slide).y : _layout.size(_slide).x;
						_editor->drag().guides.push_back(g);
					}
	}

	// Moves the grabbed widgets by a distance since the press, with snapping
	void App::move_grabbed(float dx, float dy)
	{
		auto& widgets = _presentation.slides[_slide].widgets;
		// from the places at the press: the snap of the last frame must not add up
		Box box{ { FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX } };
		bool moved = false;
		for (size_t k = 0; k < _editor->drag().list.size() && k < _editor->drag().frames.size(); k++)
		{
			if (_editor->drag().list[k] >= (int)widgets.size())
				return;
			model::Widget& w = *widgets[_editor->drag().list[k]];
			if (model::is_connector(w))
				continue;
			const model::Rect now = w.frame;
			w.frame = _editor->drag().frames[k];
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
		for (size_t k = 0; k < _editor->drag().list.size() && k < _editor->drag().frames.size(); k++)
		{
			if (model::is_connector(*widgets[_editor->drag().list[k]]))
			{
				// its free ends only: the others follow their widgets
				auto& ends = static_cast<model::ShapeWidget&>(*widgets[_editor->drag().list[k]]).ends;
				for (int i = 0; i < 2; i++)
				{
					const model::Point p{ _editor->drag().ends[k][i].x + by[0], _editor->drag().ends[k][i].y + by[1] };
					if (!ends[i].id && (p.x != ends[i].at.x || p.y != ends[i].at.y))
						ends[i].at = p, moved = true;
				}
				continue;
			}
			model::Rect& f = widgets[_editor->drag().list[k]]->frame;
			const float x = _editor->drag().frames[k].x + by[0], y = _editor->drag().frames[k].y + by[1];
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
		_editor->drag().list = _grab == Move && !edited_points() ? free_selection() : std::vector<int>{ _widget };
		_editor->drag().group = (_grab == Rotate || (_grab > 0 && _grab < Move)) && !edited_points() && selection().size() > 1;
		if (_editor->drag().group)
			_editor->drag().list = free_selection();
		_editor->drag().frames.clear();
		_editor->drag().ends.clear();
		for (int i : _editor->drag().list)
		{
			const model::Widget& g = *_presentation.slides[_slide].widgets[i];
			_editor->drag().frames.push_back(g.frame);
			_editor->drag().ends.emplace_back();
			if (model::is_connector(g))
				for (int k = 0; k < 2; k++)
					_editor->drag().ends.back()[k] = static_cast<const model::ShapeWidget&>(g).ends[k].at;
		}
		if (_editor->drag().group)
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
			for (const Editor::Guide& g : _editor->drag().guides)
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
				_data_manager->edit_data = true;
			if (s.size() == 1 && selected_widget()->type() == model::WidgetType::Data)
			{
				const auto& d = static_cast<const model::DataWidget&>(*selected_widget());
				if (ImGui::MenuItem(TR("DATA_EXPORT_PNG")))
					_picture_pending = d.clone();
				if (ImGui::MenuItem(TR("DATA_EXPORT_CSV")))
					export_data_csv(d);
			}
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
				if (ImGui::MenuItem(TR("WIDGET_GENERATIVE")))
					add_widget(model::WidgetType::Generative);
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
		if (slide)
		{
			const ImVec2 o = _layout.slide_min(_slide), at = _layout.to_slide(_slide, _context_world);
			for (int axis = 0; axis < 2; axis++)
				if (ImGui::MenuItem(TR(axis == 0 ? "MENU_GUIDE_VERTICAL" : "MENU_GUIDE_HORIZONTAL"), nullptr, false, !locked))
				{
					_presentation.slides[_slide].guides[axis].push_back(std::round(axis == 0 ? at.x - o.x : at.y - o.y));
					touch();
				}
		}
		if (!s.empty() && ImGui::MenuItem(TR("MENU_COPY_STYLE"), nullptr, false, selected_widget() != nullptr))
			_style_source = selected_widget()->clone();
		if (!s.empty() && ImGui::MenuItem(TR("MENU_PASTE_STYLE"), nullptr, false, _style_source && !locked && !all_locked))
			paste_style();
		if (!slide && ImGui::MenuItem(TR("BTN_ADD_SLIDE")))
			_open_library = true;
		if (slide)
		{
			if (ImGui::MenuItem(TR("BTN_DUPLICATE"), s.empty() ? nullptr : "Ctrl+D"))
				s.empty() ? duplicate_slide() : duplicate_selection();
			if (!s.empty() && ImGui::MenuItem(TR("MENU_DUPLICATE_CHANNELS"), "Ctrl+Shift+D", false, !locked && !all_locked))
				duplicate_with_channels();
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
					if (see) shown.widgets[i]->set_visibility(visible);
					else shown.widgets[i]->locked = lock;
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

	bool App::guide_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (!_editing || _tool != Tool::None || _slide < 0 || _slide >= (int)_presentation.slides.size() || _slide >= (int)_layout.centers.size())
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
						_camera_controller->pressed = _camera_controller->dragged = false;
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

	void App::paste_style()
	{
		using namespace model;
		for (int i : free_selection())
		{
			Widget& to = *_presentation.slides[_slide].widgets[i];
			const Widget& from = *_style_source;
			to.transition = from.transition;
			to.appear = from.appear, to.appear_duration = from.appear_duration, to.appear_delay = from.appear_delay;
			to.own_highlight = from.own_highlight, to.highlight = from.highlight;
			if (to.type() != from.type())
				continue;
			// copies the members named, from a source of the same class
			auto give = [&](auto& target, auto... member) { ((target.*member = static_cast<const std::remove_reference_t<decltype(target)>&>(from).*member), ...); };
			switch (to.type())
			{
			case WidgetType::Text:
				give(static_cast<TextWidget&>(to), &TextWidget::style, &TextWidget::font, &TextWidget::size, &TextWidget::color, &TextWidget::align);
				break;
			case WidgetType::Shape:
				give(static_cast<ShapeWidget&>(to), &ShapeWidget::fill, &ShapeWidget::stroke, &ShapeWidget::stroke_width, &ShapeWidget::dash,
					&ShapeWidget::radius, &ShapeWidget::text_size, &ShapeWidget::text_color, &ShapeWidget::head_size);
				break;
			case WidgetType::Instrument:
				give(static_cast<InstrumentWidget&>(to), &InstrumentWidget::color, &InstrumentWidget::accent, &InstrumentWidget::background);
				break;
			case WidgetType::Control:
				give(static_cast<ControlWidget&>(to), &ControlWidget::color, &ControlWidget::accent, &ControlWidget::background);
				break;
			case WidgetType::Block:
				give(static_cast<BlockWidget&>(to), &BlockWidget::accent);
				break;
			case WidgetType::Code:
				give(static_cast<CodeWidget&>(to), &CodeWidget::size);
				break;
			default:
				break;
			}
			touch();
		}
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
			_data_manager->edit_data = true;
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
