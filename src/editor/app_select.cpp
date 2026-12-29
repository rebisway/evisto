// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode: selection of several widgets, groups, order, alignment, slides, context menu

#include "app/app.h"
#include "view/polygon.h"
#include "model/fields.h"
#include "model/rename.h"
#include <map>
#include <set>
#include "app/data_manager.h"
#include "editor/canvas_editor.h"
#include "editor/editor.h"
#include "editor/inline_editor.h"
#include "editor/shape_edit.h"
#include "editor/wires.h"
#include "common/i18n.h"
#include "devices/media/pdf_render.h"
#include "model/widgets/content.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <set>

namespace ui
{
	using Tool = CanvasEditor::Tool;

	// User feedback and history stay with the window.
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
		std::vector<model::Widget*> widgets;
		for (const auto& widget : added)
			widgets.push_back(widget.get());
		own_world(widgets);
		_editor->insert_widgets(std::move(added));
		touch();
	}

	// Widgets about to join the presentation: those which would move the bodies of a widget already there get a world of
	// their own; together, they keep sharing one
	void App::own_world(const std::vector<model::Widget*>& added) const
	{
		std::set<std::string> used;
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Physics)
					used.insert(static_cast<const model::PhysicsWidget&>(*widget).world);
		std::map<std::string, std::string> names;
		for (model::Widget* widget : added)
		{
			if (widget->type() != model::WidgetType::Physics)
				continue;
			std::string& world = static_cast<model::PhysicsWidget&>(*widget).world;
			std::string& name = names[world];
			if (name.empty())
			{
				name = world;
				const std::string stem = world.substr(0, world.find_last_not_of("0123456789") + 1);
				for (int n = 2; used.count(name); n++)
					name = stem + std::to_string(n);
				used.insert(name);
			}
			world = name;
		}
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
		for (const ChannelPort& port : channel_ports(_presentation))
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
		model::Slide copy = slides[_slide].clone();
		std::vector<model::Widget*> widgets;
		for (const auto& widget : copy.widgets)
			widgets.push_back(widget.get());
		own_world(widgets);
		slides.insert(slides.begin() + _slide + 1, std::move(copy));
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
			if (s.size() == 1 && !all_locked && InlineEditor::text_of(*selected_widget()) && ImGui::MenuItem(TR("MENU_EDIT_TEXT"), TR("KEY_ENTER")))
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
					_canvas->set_tool(Tool::Connector);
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
				if (ImGui::MenuItem(TR("WIDGET_PHYSICS")))
					add_widget(model::WidgetType::Physics);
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
				_canvas->start_join();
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
			model::copy_look(from, to);
			to.widget_style = from.widget_style;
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
			_canvas->connect_selection();
			return;
		}
		if (ImGui::BeginMenu(TR("MENU_COMBINE"), _canvas->selected_shapes().size() > 1))
		{
			static const char* keys[] = { "COMBINE_UNION", "COMBINE_DIFFERENCE", "COMBINE_INTERSECTION", "COMBINE_EXCLUSION" };
			for (int i = 0; i < 4; i++)
				if (ImGui::MenuItem(TR(keys[i])))
					_canvas->combine_selection((view::Boolean)i);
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
		if (!_editing || _presenting || !widget || is_locked(_slide, _widget) || _canvas->tool() != Tool::None || edited_points())
			return false;
		return _inline_editor->open();
	}
}
