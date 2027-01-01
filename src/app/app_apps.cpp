// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Application mode: slides used as programs of their own, each in a tab. A tab shows the widgets of its slide alone,
// as during a talk: nothing of the design can be changed there.

#include "app/app.h"
#include "editor/canvas_editor.h"
#include "app/camera_controller.h"
#include "app/document_manager.h"
#include "app/runtime/channel_manager.h"
#include "app/script_manager.h"
#include "model/widgets/script.h"
#include "script/pyscript.h"
#include "script/pyui.h"
#include "imgui_internal.h"
#include "common/portable.h"
#include "imgui_app_platform.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cfloat>
#include <filesystem>
#include <cstdio>
#include <utility>

namespace platform = imgui_app::platform;

namespace ui
{
	namespace w = imgui_widgets;

	// Before the canvas: follows the loading of a presentation and drops the tabs which lost their slide
	void App::apps_frame()
	{
		if (_camera_controller->fit_pending)
		{
			_app_open.clear();
			_app_slide = _app_select = 0;
			_app_locked = false;
			_apps_start = true;
			return;								// the view of the presentation is fitted first
		}
		auto exists = [&](int slide) {
			return _presentation.slide_of(slide) >= 0 && std::any_of(_presentation.apps.begin(), _presentation.apps.end(),
				[&](const model::Application& a) { return a.slide == slide; });
		};
		if (_app_slide && !exists(_app_slide))
			activate_app(0);
		std::erase_if(_app_open, [&](int slide) { return !exists(slide); });
		if (std::exchange(_apps_start, false))
		{
			_app_locked = _presentation.app_mode && std::any_of(_presentation.apps.begin(), _presentation.apps.end(),
				[&](const model::Application& a) { return exists(a.slide); });
			// in application mode, one tab at least: the first application when none is marked
			const bool marked = std::any_of(_presentation.apps.begin(), _presentation.apps.end(),
				[&](const model::Application& a) { return a.at_start && exists(a.slide); });
			int first = 0;
			for (const model::Application& a : _presentation.apps)
				if ((a.at_start || (_app_locked && !marked && !first)) && exists(a.slide))
				{
					_app_open.push_back(a.slide);
					first = first ? first : a.slide;
				}
			if (first)
				activate_app(first);
		}
	}

	// 0: back to the presentation
	void App::activate_app(int slide)
	{
		if (slide == _app_slide)
			return;
		if (!_app_slide)
		{
			_app_return = { _camera.view(), _slide, _widget, _editing, _overview_shown };
			_editing = false;
			_full_widget = -1;
			_canvas->set_tool(CanvasEditor::Tool::None);
		}
		_app_slide = _app_select = slide;
		if (!slide)
		{
			_camera.set(_app_return.view);
			_slide = _app_return.slide, _widget = _app_return.widget;
			_editing = _app_return.editing, _overview_shown = _app_return.overview;
			return;
		}
		if (std::find(_app_open.begin(), _app_open.end(), slide) == _app_open.end())
			_app_open.push_back(slide);
	}

	// Once the layout is computed: the slide of the tab alone, its widgets as large as the tab
	void App::app_view()
	{
		const int index = _presentation.slide_of(_app_slide);
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
			_presentation.slides[i].hidden = i != index;
		_slide = index, _widget = -1, _overview_shown = false, _whole = true;

		ImVec2 lo(FLT_MAX, FLT_MAX), hi(-FLT_MAX, -FLT_MAX);
		auto& widgets = _presentation.slides[index].widgets;
		if (std::any_of(widgets.begin(), widgets.end(), [](const auto& item) { return item->anchors != 0; }))
		{
			// the slide grows to the shape of the tab, and its widgets follow the sides they are anchored to
			const ImVec2 slide = _layout.size(index), tab = _camera.viewport_size();
			const auto& apps = _presentation.apps;
			const bool fixed = std::any_of(apps.begin(), apps.end(), [&](const auto& app) { return app.slide == _app_slide && app.fixed; });
			// fixed: a slide unit is always as large on screen; what a small window cannot hold is cut off
			const float scale = std::max(fixed ? 0.75f * ImGui::GetStyle().FontScaleDpi : std::min(tab.x / slide.x, tab.y / slide.y), 1e-3f) * _app_zoom / 100.0f;
			const ImVec2 view(tab.x / scale, tab.y / scale);
			ImVec2 extra(view.x - slide.x, view.y - slide.y);
			if (fixed)
			{
				// the layout stops shrinking before widgets run into each other
				const ImVec2 least = app_least_extra(widgets);
				extra = ImVec2(std::max(extra.x, least.x), std::max(extra.y, least.y));
			}
			auto follow = [](float& at, float& size, float more, bool near_side, bool far_side) {
				if (near_side && far_side)
					size = std::max(size + more, 40.0f);
				else if (far_side)
					at += more;
				else if (!near_side)
					at += more * 0.5f;
			};
			for (auto& item : widgets)
			{
				if (model::is_connector(*item))
					continue;
				_app_frames.emplace_back(item.get(), item->frame);
				follow(item->frame.x, item->frame.w, extra.x, item->anchors & model::Widget::AnchorLeft, item->anchors & model::Widget::AnchorRight);
				follow(item->frame.y, item->frame.h, extra.y, item->anchors & model::Widget::AnchorTop, item->anchors & model::Widget::AnchorBottom);
			}
			lo = _layout.slide_min(index), hi = ImVec2(lo.x + view.x, lo.y + view.y);
			_camera.set(_layout.real_view(index, _camera.fit(lo, hi, 0.0f)));
			return;
		}
		for (const auto& item : widgets)
		{
			if (item->hidden)
				continue;
			const ImVec2 a = _layout.widget_min(index, item->frame), b = _layout.widget_max(index, item->frame);
			lo = ImVec2(std::min(lo.x, a.x), std::min(lo.y, a.y)), hi = ImVec2(std::max(hi.x, b.x), std::max(hi.y, b.y));
		}
		if (lo.x > hi.x)
			lo = _layout.slide_min(index), hi = _layout.slide_max(index);
		// zoomed about the centre
		const ImVec2 middle((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f), half((hi.x - lo.x) * 50.0f / _app_zoom, (hi.y - lo.y) * 50.0f / _app_zoom);
		lo = ImVec2(middle.x - half.x, middle.y - half.y), hi = ImVec2(middle.x + half.x, middle.y + half.y);
		_camera.set(_layout.real_view(index, _camera.fit(lo, hi, 0.02f)));
	}

	// How much the anchored widgets of a slide may lose: a stretched widget keeps a usable size, and a widget which
	// follows the far side stops against those which stay on the near one
	ImVec2 App::app_least_extra(const std::vector<std::unique_ptr<model::Widget>>& widgets)
	{
		ImVec2 least(-FLT_MAX, -FLT_MAX);
		for (const auto& far : widgets)
		{
			const bool left = far->anchors & model::Widget::AnchorLeft, right = far->anchors & model::Widget::AnchorRight;
			const bool top = far->anchors & model::Widget::AnchorTop, bottom = far->anchors & model::Widget::AnchorBottom;
			const auto& f = far->frame;
			if (left && right)
				least.x = std::max(least.x, std::min(240.0f - f.w, 0.0f));
			if (top && bottom)
				least.y = std::max(least.y, std::min(240.0f - f.h, 0.0f));
			for (const auto& near : widgets)
			{
				const auto& n = near->frame;
				const bool beside = n.y < f.y + f.h && f.y < n.y + n.h, under = n.x < f.x + f.w && f.x < n.x + n.w;
				if (right && !left && beside && !(near->anchors & model::Widget::AnchorRight) && n.x + n.w <= f.x)
					least.x = std::max(least.x, n.x + n.w + 8.0f - f.x);
				if (bottom && !top && under && !(near->anchors & (model::Widget::AnchorBottom)) && n.y + n.h <= f.y)
					least.y = std::max(least.y, std::min(n.y + n.h + 8.0f - f.y, 0.0f));
			}
		}
		return ImVec2(std::min(least.x, 0.0f), std::min(least.y, 0.0f));
	}

	// The frames moved by the anchors are those of the tab only: the presentation keeps its own
	void App::app_restore_frames()
	{
		for (const auto& [item, frame] : _app_frames)
			item->frame = frame;
		_app_frames.clear();
	}

	// The widget with controls which fills the tab: the only widget of its slide; -1 when the slide is shown as laid out
	int App::app_filling_widget() const
	{
		const int index = _app_slide ? _presentation.slide_of(_app_slide) : -1;
		if (index < 0)
			return -1;
		int found = -1;
		const auto& widgets = _presentation.slides[index].widgets;
		for (int k = 0; k < (int)widgets.size(); k++)
		{
			if (widgets[k]->hidden)
				continue;
			if (found >= 0)
				return -1;
			found = k;
		}
		if (found < 0)
			return -1;
		const model::WidgetType type = widgets[found]->type();
		return type == model::WidgetType::Gantt || type == model::WidgetType::Kanban || type == model::WidgetType::Script
			|| type == model::WidgetType::Form ? found : -1;
	}

	// The first save of data entered in an application: a file of its own, a copy of the presentation which knows its model
	bool App::save_data_file()
	{
		const std::string model = document();
		std::string name = platform::file_name(model);
		if (DocumentManager::has_extension(name))
			name.resize(name.size() - std::string(DocumentManager::extension).size());
		name += std::string("-data") + DocumentManager::extension;
		const std::string filter = std::string("Evisto (*") + DocumentManager::extension + ")" + '\0' + "*" + DocumentManager::extension + '\0' + '\0';
		std::string file = platform::save_file_dialog(filter.c_str(), name);
		if (file.empty())
			return false;
		if (!DocumentManager::has_extension(file))
			file += DocumentManager::extension;
		std::error_code ec;
		if (std::filesystem::equivalent(portable::utf8_path(file), portable::utf8_path(model), ec))
		{
			status(TR("MSG_DATA_NOT_MODEL"), true);
			return false;
		}
		// from the folder of the data file, so that both can move together; absolute across drives
		std::filesystem::path relative = std::filesystem::relative(portable::utf8_path(model), portable::utf8_path(file).parent_path(), ec);
		const std::u8string text = (ec || relative.empty() ? portable::utf8_path(model) : relative).generic_u8string();
		_presentation.model_file.assign(text.begin(), text.end());
		if (save_to(file))
			return true;
		_presentation.model_file.clear();
		return false;
	}

	// The scripts of the other open tabs go on, unseen: what they compute reaches the widgets they are linked to
	void App::run_background_apps()
	{
		if (!_app_slide || !_script_manager->scripts_allowed)
			return;
		pyscript::set_muted(true);
		pyscript::set_active(false);
		for (const int id : _app_open)
		{
			const int i = _presentation.slide_of(id);
			if (id == _app_slide || i < 0)
				continue;
			for (const auto& item : _presentation.slides[i].widgets)
			{
				if (item->type() != model::WidgetType::Script || item->hidden || !_channels->active(*item))
					continue;
				const auto& script = static_cast<const model::ScriptWidget&>(*item);
				char window_id[48];
				std::snprintf(window_id, sizeof(window_id), "##background%p", (const void*)&script);
				ImGui::SetNextWindowPos(ImGui::GetMainViewport()->Pos);
				ImGui::SetNextWindowSize(ImVec2(script.frame.w, script.frame.h));
				const bool open = ImGui::Begin(window_id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings
					| ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav);
				ImGuiWindow* window = ImGui::GetCurrentWindow();
				if (open)
				{
					ImGui::PushFont(_window.font("text"), script.size);
					json::Value kept = json::Value::object();
					for (const auto& [property, value] : script.properties)
						kept.set(property, value);
					pyscript::set_properties(&script, json::dump(kept, false));
					std::string error;				// shown when its tab comes back
					pyscript::draw(&script, "background", script.code, error);
					ImGui::PopFont();
					_channels->sync();
				}
				ImGui::End();
				window->Hidden = true;
			}
		}
		pyscript::set_muted(false);
	}

	void App::apps_menu()
	{
		if (!ImGui::BeginMenu(TR("MENU_APPS")))
			return;
		for (const model::Application& a : _presentation.apps)
		{
			ImGui::PushID(a.slide);
			if (ImGui::MenuItem(i18n::local(a.name), nullptr, a.slide == _app_slide, _presentation.slide_of(a.slide) >= 0))
				activate_app(a.slide), _app_select = a.slide;
			ImGui::PopID();
		}
		if (!_presentation.apps.empty())
			ImGui::Separator();
		if (_app_locked)
		{
			// the way back to the design
			if (ImGui::MenuItem(TR("MENU_APPS_NORMAL")))
				_app_locked = false, activate_app(0), _app_left = ImGui::GetFrameCount() + 1;
		}
		else if (ImGui::MenuItem(TR("MENU_APPS_CONFIG"), nullptr, _show_apps, !_app_slide && !_presenting))
			_show_apps = !_show_apps;
		// the applications delivered with Evisto
		static const std::vector<std::string> models = delivered_folders("applications");
		if (!models.empty() && ImGui::BeginMenu(TR("MENU_APPS_MODELS")))
		{
			for (const std::string& folder : models)
				if (ImGui::MenuItem(platform::file_name(folder).c_str()))
					request(Pending::Open, folder);
			ImGui::EndMenu();
		}
		ImGui::EndMenu();
	}

	// Under the menus, as soon as an application is open
	void App::apps_tabs()
	{
		if (_app_open.empty() || _presenting)
			return;
		const float height = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y;
		if (ImGui::BeginViewportSideBar("##apps", ImGui::GetMainViewport(), ImGuiDir_Up, height,
			ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings) && ImGui::BeginTabBar("##tabs"))
		{
			const int select = std::exchange(_app_select, 0);
			int clicked = -1, closed = 0;
			auto tab = [&](const char* label, int slide, bool* open) {
				const bool wanted = select ? slide == select : !_app_slide && slide == 0 && ImGui::GetFrameCount() == _app_left;
				if (ImGui::BeginTabItem(label, open, wanted ? ImGuiTabItemFlags_SetSelected : 0))
				{
					if (!select && slide != _app_slide)
						clicked = slide;
					ImGui::EndTabItem();
				}
			};
			if (!_app_locked)
				tab(TR("APP_PRESENTATION"), 0, nullptr);
			for (int slide : _app_open)
				for (const model::Application& a : _presentation.apps)
					if (a.slide == slide)
					{
						bool open = true;
						ImGui::PushID(slide);
						tab(i18n::local(a.name), slide, _app_locked && _app_open.size() == 1 ? nullptr : &open);
						ImGui::PopID();
						if (!open)
							closed = slide;
						break;
					}
			ImGui::EndTabBar();
			if (_app_slide || _app_locked)
			{
				ImGui::SetCursorPos(ImVec2(0.0f, ImGui::GetStyle().WindowPadding.y * 0.5f));
				ImGui::Dummy(ImVec2(0.0f, 0.0f));
				zoom_combo();
				ImGui::SetCursorPos(ImVec2(0.0f, ImGui::GetStyle().WindowPadding.y * 0.5f));
				ImGui::Dummy(ImVec2(0.0f, 0.0f));
				language_combo();
			}
			if (closed)
			{
				std::erase(_app_open, closed);
				if (closed == _app_slide)
				{
					if (_app_locked)
						activate_app(_app_open.front());
					else
						activate_app(0), _app_left = ImGui::GetFrameCount() + 1;
				}
			}
			else if (clicked >= 0)
				activate_app(clicked), _app_select = 0;
		}
		ImGui::End();
	}

	// The applications of the presentation: name, slide, opened with it
	void App::apps_window()
	{
		if (!_show_apps || _app_slide || _presenting)
			return;
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 36.0f, em * 18.0f), ImGuiCond_FirstUseEver);
		if (ImGui::Begin(TR("APP_CONFIG"), &_show_apps))
		{
			std::vector<model::Application>& apps = _presentation.apps;
			auto title = [&](int index) {
				const std::string& text = _presentation.slides[index].title;
				return std::to_string(index + 1) + (text.empty() ? "" : " - " + text);
			};
			int removed = -1, moved = -1, by = 0;
			bool changed = false;
			if (ImGui::BeginTable("##apps", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingStretchProp))
			{
				ImGui::TableSetupColumn(TR("APP_NAME"), 0, 3.0f);
				ImGui::TableSetupColumn(TR("APP_SLIDE"), 0, 3.0f);
				ImGui::TableSetupColumn(TR("APP_AT_START"), ImGuiTableColumnFlags_WidthFixed);
				ImGui::TableSetupColumn(TR("APP_FIXED"), ImGuiTableColumnFlags_WidthFixed);
				ImGui::TableSetupColumn("##order", ImGuiTableColumnFlags_WidthFixed);
				ImGui::TableHeadersRow();
				for (int i = 0; i < (int)apps.size(); i++)
				{
					model::Application& a = apps[i];
					const int index = _presentation.slide_of(a.slide);
					ImGui::PushID(i);
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::SetNextItemWidth(-FLT_MIN);
					changed |= w::input("##name", a.name);
					ImGui::TableNextColumn();
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::BeginCombo("##slide", index >= 0 ? title(index).c_str() : "?"))
					{
						// a slide serves one application: it cannot run in two places
						for (int k = 0; k < (int)_presentation.slides.size(); k++)
						{
							const int id = _presentation.slides[k].id;
							const bool taken = id && std::any_of(apps.begin(), apps.end(), [&](const auto& other) { return other.slide == id; });
							if (ImGui::Selectable(title(k).c_str(), k == index, taken && k != index ? ImGuiSelectableFlags_Disabled : 0))
								a.slide = _presentation.identify(k), changed = true;
						}
						ImGui::EndCombo();
					}
					ImGui::TableNextColumn();
					changed |= ImGui::Checkbox("##start", &a.at_start);
					ImGui::TableNextColumn();
					changed |= ImGui::Checkbox("##fixed", &a.fixed);
					ImGui::TableNextColumn();
					if (ImGui::ArrowButton("##up", ImGuiDir_Up) && i > 0)
						moved = i, by = -1;
					ImGui::SameLine();
					if (ImGui::ArrowButton("##down", ImGuiDir_Down) && i + 1 < (int)apps.size())
						moved = i, by = 1;
					ImGui::SameLine();
					if (ImGui::SmallButton("X"))
						removed = i;
					ImGui::PopID();
				}
				ImGui::EndTable();
			}
			// the current slide, or else the first one which serves no application yet
			int free = -1;
			for (int k = 0; k < (int)_presentation.slides.size(); k++)
			{
				const int id = _presentation.slides[k].id;
				if ((free < 0 || k == _slide) && std::none_of(apps.begin(), apps.end(), [&](const auto& a) { return id && a.slide == id; }))
					free = k;
			}
			ImGui::BeginDisabled(free < 0);
			if (ImGui::Button(TR("APP_ADD")))
			{
				const std::string& name = _presentation.slides[free].title;
				apps.push_back({ name.empty() ? title(free) : name, _presentation.identify(free), false });
				changed = true;
			}
			ImGui::EndDisabled();
			changed |= ImGui::Checkbox(TR("APP_MODE"), &_presentation.app_mode);
			if (moved >= 0)
				std::swap(apps[moved], apps[moved + by]), changed = true;
			if (removed >= 0)
				apps.erase(apps.begin() + removed), changed = true;
			if (changed)
				mark_used();
		}
		ImGui::End();
	}
}
