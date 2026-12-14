// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <GLFW/glfw3.h>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	static constexpr const char* app_name = "Rondo";
	static constexpr double status_duration = 6.0;		// seconds a message stays in the status bar
	static constexpr double wheel_zoom_duration = 0.12;	// seconds of the move of one zoom notch: smooth but immediate

	static ImU32 to_imgui(uint32_t rgba)
	{
		return IM_COL32(rgba >> 24 & 0xFF, rgba >> 16 & 0xFF, rgba >> 8 & 0xFF, rgba & 0xFF);
	}

	// Colour picker on a 0xRRGGBBAA value
	static bool color_edit(const char* id, uint32_t& rgba)
	{
		float c[4] = { (rgba >> 24 & 0xFF) / 255.0f, (rgba >> 16 & 0xFF) / 255.0f, (rgba >> 8 & 0xFF) / 255.0f, (rgba & 0xFF) / 255.0f };
		if (!ImGui::ColorEdit4(id, c, ImGuiColorEditFlags_AlphaBar))
			return false;
		auto byte = [](float v) { return (uint32_t)(v < 0.0f ? 0 : v > 1.0f ? 255 : (int)(v * 255.0f + 0.5f)); };
		rgba = byte(c[0]) << 24 | byte(c[1]) << 16 | byte(c[2]) << 8 | byte(c[3]);
		return true;
	}

	App::App(imgui_app::Window& window, Preferences& prefs, const std::string& prefs_path, const std::string& folder)
		: _window(window), _prefs(prefs), _prefs_path(prefs_path), _renderer(view::Fonts{ window.font("text"), window.font("mono"), &_font_cache })
	{
		set_icon(_window.handle());
		apply_theme();
		if (!folder.empty())
			open(folder);
		_editing = _presentation.folder().empty();	// a new document opens in creation mode
		reset_history();
		update_title();
	}

	void App::frame()
	{
		// closing the window with unsaved changes: ask first
		if (glfwWindowShouldClose(_window.handle()) && _modified && !_quit_confirmed)
		{
			glfwSetWindowShouldClose(_window.handle(), GLFW_FALSE);
			request(Pending::Quit);
		}

		shortcuts();
		canvas();
		menu_bar();
		toolbar();
		if (_editing)
		{
			_checker.configure(_presentation.language, _prefs.spell_check, _prefs.grammar_check, _prefs.grammar_ignored, i18n::current());
			editor_panel();
			widget_window();
			// a grammar rule ignored from a menu of a field
			if (_checker.ignored_rules() != _prefs.grammar_ignored)
			{
				_prefs.grammar_ignored = _checker.ignored_rules();
				save_preferences();
			}
		}
		status_bar();
		properties_window();
		const bool light = _prefs.light_theme;
		if (preferences_window(_prefs, _show_preferences))
		{
			if (_prefs.light_theme != light)
			{
				_prefs.light_theme = light;
				set_light_theme(!light);
			}
			save_preferences();
		}
		unsaved_popup();
		log_window();
		links_ui();
		about_window();
		presenter();
		// a change is recorded once it is finished: no field being edited, no widget being dragged
		if (_changed && !ImGui::IsAnyItemActive() && !text_editing() && _grab == 0)
			commit();
		update_title();
	}

	// ---- Interface ----

	void App::shortcuts()
	{
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_N))
			request(Pending::New);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
			ask_open();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
			save();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S))
			save_as();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Comma))
			_show_preferences = !_show_preferences;
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_E))
			_editing = !_editing;
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_P))
			toggle_presenter();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_L))
			_show_log = !_show_log;
		// a text field being edited has its own undo
		if (!text_editing())
		{
			if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z))
				undo();
			if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z))
				redo();
		}
	}

	void App::menu_bar()
	{
		if (!ImGui::BeginMainMenuBar())
			return;
		if (ImGui::BeginMenu(TR("MENU_FILE")))
		{
			if (ImGui::MenuItem(TR("MENU_NEW"), "Ctrl+N"))
				request(Pending::New);
			if (ImGui::MenuItem(TR("MENU_OPEN"), "Ctrl+O"))
				ask_open();
			if (ImGui::BeginMenu(TR("MENU_RECENT"), !_prefs.recent.empty()))
			{
				const std::vector<std::string> recent = _prefs.recent;	// opening reorders the list
				for (const std::string& folder : recent)
					if (ImGui::MenuItem(folder.c_str()))
						request(Pending::Open, folder);
				ImGui::EndMenu();
			}
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_SAVE"), "Ctrl+S"))
				save();
			if (ImGui::MenuItem(TR("MENU_SAVE_AS"), "Ctrl+Shift+S"))
				save_as();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_QUIT")))
				glfwSetWindowShouldClose(_window.handle(), GLFW_TRUE);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(TR("MENU_EDIT")))
		{
			if (ImGui::MenuItem(TR("MENU_UNDO"), "Ctrl+Z", false, !_undo.empty()))
				undo();
			if (ImGui::MenuItem(TR("MENU_REDO"), "Ctrl+Y", false, !_redo.empty()))
				redo();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_CREATION_MODE"), "Ctrl+E", _editing))
				_editing = !_editing;
			if (ImGui::MenuItem(TR("MENU_PROPERTIES"), nullptr, _show_properties))
				_show_properties = !_show_properties;
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_PREFERENCES"), "Ctrl+,", _show_preferences))
				_show_preferences = !_show_preferences;
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(TR("MENU_VIEW")))
		{
			if (ImGui::MenuItem(TR("MENU_OVERVIEW"), TR("KEY_HOME")))
				overview(true);
			if (ImGui::MenuItem(TR("MENU_PRESENTER"), "Ctrl+P", _presenter.is_open()))
				toggle_presenter();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_TOOLBAR"), nullptr, _prefs.show_toolbar))
			{
				_prefs.show_toolbar = !_prefs.show_toolbar;
				save_preferences();
			}
			if (ImGui::MenuItem(TR("MENU_LOG"), "Ctrl+L", _show_log))
				_show_log = !_show_log;
			if (ImGui::MenuItem(TR("MENU_LIGHT_THEME"), nullptr, _prefs.light_theme))
			{
				set_light_theme(!_prefs.light_theme);
				save_preferences();
			}
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(TR("MENU_HELP")))
		{
			if (ImGui::MenuItem(TR("MENU_ABOUT")))
				_open_about = true;
			ImGui::EndMenu();
		}
		ImGui::EndMainMenuBar();
	}

	// The wheel of slides, under every window
	void App::canvas()
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImDrawList* dl = ImGui::GetBackgroundDrawList();
		dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), to_imgui(_prefs.background));

		// below the menu bar, right of the panel of the creation mode
		const float panel = _editing ? std::min(_panel_width, vp->WorkSize.x * 0.5f) : 0.0f;
		_camera.set_viewport(ImVec2(vp->WorkPos.x + panel, vp->WorkPos.y), ImVec2(vp->WorkSize.x - panel, vp->WorkSize.y));
		_wheel = view::Wheel::compute(_presentation);
		if (_fit_pending)
		{
			overview(false);
			_fit_pending = false;
		}
		canvas_input();
		_camera.update(ImGui::GetTime());

		dl->PushClipRect(vp->WorkPos, ImVec2(vp->WorkPos.x + vp->WorkSize.x, vp->WorkPos.y + vp->WorkSize.y));
		_renderer.set_light(_prefs.light_theme);
		_renderer.set_focus(_slide, _widget);
		_renderer.draw(dl, _camera, _wheel, _presentation, _textures, _prefs.background);
		if (_editing || _grab)
			draw_selection(dl);
		dl->PopClipRect();
	}

	// Mouse and keys on the wheel, when no window of the interface takes them
	void App::canvas_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		const bool grabbing = edit_input();
		if (!io.WantCaptureMouse)
		{
			if (io.MouseWheel != 0.0f)
				_camera.move_to(_camera.zoomed_at(io.MousePos, std::pow((float)_prefs.zoom_step, io.MouseWheel)), wheel_zoom_duration);
			if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !grabbing)
				_pressed = true, _dragged = false;
		}
		if (_pressed)
		{
			if (!_dragged && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			{
				_dragged = true;
				_camera.pan(ImGui::GetMouseDragDelta(ImGuiMouseButton_Left));	// the move below the threshold too
			}
			else if (_dragged && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f))
				_camera.pan(io.MouseDelta);
			if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
			{
				if (!_dragged)
					click(io.MousePos);
				_pressed = _dragged = false;
			}
		}
		if (!io.WantCaptureKeyboard && !io.KeyCtrl)
		{
			const ImVec2 center = ImGui::GetMainViewport()->GetWorkCenter();
			float factor = 1.0f;
			if (ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd))
				factor = (float)_prefs.zoom_step;
			if (ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract))
				factor = 1.0f / (float)_prefs.zoom_step;
			if (factor != 1.0f)
				_camera.move_to(_camera.zoomed_at(center, factor), wheel_zoom_duration);
			if (ImGui::IsKeyPressed(ImGuiKey_Home, false))
				overview(true);
			// remote controls send Page Down / Page Up
			if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_PageDown) || ImGui::IsKeyPressed(ImGuiKey_Space))
				step(1);
			if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_PageUp))
				step(-1);
		}
	}

	void App::click(const ImVec2& screen)
	{
		const ImVec2 world = _camera.to_world(screen);
		const int slide = _wheel.slide_at(world);
		if (slide < 0)
			return;
		// Alt+click (AltGr too) on a linked widget follows its link instead of framing it
		int link_slide, link_widget;
		if (ImGui::GetIO().KeyAlt && widget_under(screen, &link_slide, &link_widget) && activate(link_slide, link_widget))
			return;
		const bool large = _wheel.diameter * _camera.scale() >= (float)_prefs.slide_click_threshold;
		go_to(slide, large ? _wheel.widget_at(_presentation, slide, world) : -1);
	}

	void App::go_to(int slide, int widget)
	{
		if (slide < 0 || slide >= (int)_presentation.slides.size())
			return;
		const auto& widgets = _presentation.slides[slide].widgets;
		if (widget >= (int)widgets.size())
			widget = -1;
		_slide = slide;
		_widget = widget;
		ImVec2 lo = _wheel.slide_min(slide), hi = _wheel.slide_max(slide);
		if (widget >= 0)
		{
			lo = _wheel.widget_min(slide, widgets[widget]->frame);
			hi = _wheel.widget_max(slide, widgets[widget]->frame);
		}
		_camera.move_to(_camera.fit(lo, hi, (float)_prefs.frame_margin), _prefs.animation_duration);
	}

	bool App::neighbour(int dir, int& slide, int& widget) const
	{
		const int count = (int)_presentation.slides.size();
		if (count == 0)
			return false;
		slide = _slide;
		widget = _widget;
		if (slide < 0 || slide >= count)
		{
			// first step: the first slide, or the last one going back
			slide = dir > 0 ? 0 : count - 1;
			widget = -1;
			return true;
		}
		if (dir > 0)
		{
			if (widget + 1 < (int)_presentation.slides[slide].widgets.size())
				widget++;
			else if (slide + 1 < count)
				slide++, widget = -1;
			else
				return false;									// end of the presentation
		}
		else
		{
			if (widget >= 0)
				widget--;										// back to the previous widget, or to the whole slide
			else if (slide > 0)
				slide--, widget = (int)_presentation.slides[slide].widgets.size() - 1;
			else
				return false;
		}
		return true;
	}

	void App::step(int dir)
	{
		int slide, widget;
		if (neighbour(dir, slide, widget))
			go_to(slide, widget);
	}

	// Light and dark backgrounds of the wheel: the default of one theme becomes the default of the other, a chosen colour stays
	static constexpr uint32_t dark_background = 0x1A1C22FF, light_background = 0xDDE1E8FF;

	void App::set_light_theme(bool light)
	{
		if (light && _prefs.background == dark_background)
			_prefs.background = light_background;
		else if (!light && _prefs.background == light_background)
			_prefs.background = dark_background;
		_prefs.light_theme = light;
		apply_theme();
	}

	void App::apply_theme()
	{
		imgui_app::apply_theme(_prefs.light_theme ? imgui_app::Theme::light_theme() : imgui_app::Theme());
		_presenter.set_style(ImGui::GetStyle());
	}

	void App::overview(bool animated)
	{
		_camera.move_to(_camera.fit(_wheel.bounds_min, _wheel.bounds_max, (float)_prefs.frame_margin), animated ? _prefs.animation_duration : 0.0);
	}

	void App::status_bar()
	{
		if (_status.empty() || ImGui::GetTime() - _status_time > status_duration)
			return;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const ImVec2 pos(vp->Pos.x + 12.0f, vp->Pos.y + vp->Size.y - ImGui::GetTextLineHeight() - 10.0f);
		ImGui::GetForegroundDrawList()->AddText(pos, _status_error ? (_prefs.light_theme ? IM_COL32(190, 40, 30, 255) : IM_COL32(240, 110, 100, 255)) : ImGui::GetColorU32(ImGuiCol_Text, 0.8f), _status.c_str());
	}

	// Title, size of the slides and list of the slides (the creation mode will replace it)
	void App::properties_window()
	{
		if (!_show_properties)
			return;
		ImGui::SetNextWindowPos(ImVec2(20, 40), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(520, 420), ImGuiCond_FirstUseEver);
		if (ImGui::Begin((std::string(TR("DLG_PROPERTIES")) + "###properties").c_str(), &_show_properties))
		{
			if (w::begin_form("##presentation", 200.0f))
			{
				w::row(TR("PROP_TITLE"));
				if (w::input("##title", _presentation.title))
					touch();
				double diameter = _presentation.slide_diameter;
				w::row(TR("PROP_LANGUAGE_TEXT"));
				static std::vector<std::string> languages;
				if (ImGui::IsWindowAppearing() || languages.empty())
					languages = Spell::languages();
				if (w::combo("##language", languages, _presentation.language))
					touch();
				w::row(TR("PROP_SLIDE_DIAMETER"));
				if (w::number("##diameter", diameter, 1.0f, 100.0, 10000.0, "%.0f"))
					_presentation.slide_diameter = (float)diameter, touch();
				double radius = _presentation.wheel_radius;
				w::row(TR("PROP_WHEEL_RADIUS"));
				if (w::number("##radius", radius, 10.0f, 0.0, 1e6, radius > 0.0 ? "%.0f" : TR("PROP_AUTOMATIC")))
					_presentation.wheel_radius = (float)radius, touch();
				w::row(TR("PROP_SLIDE_COLOR"));
				if (color_edit("##slide_color", _presentation.slide_color))
					touch();
				w::row(TR("PROP_TITLE_COLOR"));
				if (color_edit("##title_color", _presentation.title_color))
					touch();
				double border = _presentation.slide_border;
				w::row(TR("PROP_SLIDE_BORDER"));
				if (w::number("##border", border, 0.2f, 0.0, 500.0, border > 0.0 ? "%.0f" : TR("PROP_NONE")))
					_presentation.slide_border = (float)border, touch();
				w::row(TR("PROP_SLIDE_BORDER_COLOR"));
				if (color_edit("##border_color", _presentation.slide_border_color))
					touch();
				double ring = _presentation.ring;
				w::row(TR("PROP_RING"));
				if (w::number("##ring", ring, 0.2f, 0.0, 1000.0, ring > 0.0 ? "%.0f" : TR("PROP_NONE")))
					_presentation.ring = (float)ring, touch();
				w::row(TR("PROP_RING_COLOR"));
				if (color_edit("##ring_color", _presentation.ring_color))
					touch();
				w::end_form();
			}
			ImGui::SeparatorText(TR("PROP_SLIDES"));
			auto& slides = _presentation.slides;
			for (int i = 0; i < (int)slides.size(); i++)
			{
				ImGui::PushID(i);
				ImGui::Text("%d", i + 1);
				ImGui::SameLine(40.0f);
				ImGui::SetNextItemWidth(-110.0f);
				if (w::input("##slide_title", slides[i].title, TR("PROP_SLIDE_TITLE_HINT")))
					touch();
				ImGui::SameLine();
				const w::RowAction action = w::row_actions(i, (int)slides.size());
				ImGui::PopID();
				if (w::apply(slides, i, action))
				{
					touch();
					break;										// the rows moved: draw again next frame
				}
			}
			if (ImGui::Button(TR("BTN_ADD_SLIDE")))
			{
				slides.emplace_back();
				touch();
			}
		}
		ImGui::End();
	}

	void App::unsaved_popup()
	{
		const char* id = "###unsaved";
		if (_show_unsaved)
		{
			ImGui::OpenPopup(id);
			_show_unsaved = false;
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal((std::string(TR("DLG_UNSAVED")) + id).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			return;
		ImGui::TextUnformatted(TR("MSG_UNSAVED"));
		ImGui::Spacing();
		if (ImGui::Button(TR("BTN_SAVE")))
		{
			ImGui::CloseCurrentPopup();
			if (save())
				run_pending();
			else
				_pending = Pending::None;
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DISCARD")))
		{
			ImGui::CloseCurrentPopup();
			run_pending();
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
		{
			ImGui::CloseCurrentPopup();
			_pending = Pending::None;
		}
		ImGui::EndPopup();
	}

	// ---- Files ----

	void App::request(Pending action, const std::string& folder)
	{
		_pending = action;
		_pending_folder = folder;
		if (_modified)
			_show_unsaved = true;
		else
			run_pending();
	}

	void App::run_pending()
	{
		const Pending action = _pending;
		_pending = Pending::None;
		switch (action)
		{
		case Pending::New: new_presentation(); break;
		case Pending::Open: open(_pending_folder); break;
		case Pending::Quit:
			_quit_confirmed = true;
			glfwSetWindowShouldClose(_window.handle(), GLFW_TRUE);
			break;
		case Pending::None: break;
		}
	}

	void App::new_presentation()
	{
		_presentation = model::Presentation();
		_editing = true;
		_textures.clear();
		_fit_pending = true;
		_slide = _widget = -1;
		_links_trusted = _trust_choice = false;
		reset_history();
		_modified = false;
		status(TR("MSG_NEW"));
	}

	void App::ask_open()
	{
		const std::string folder = platform::open_folder_dialog();
		if (!folder.empty())
			request(Pending::Open, folder);
	}

	bool App::open(const std::string& folder)
	{
		std::string error;
		if (!_presentation.load(folder, error))
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_OPEN_FAILED"), folder.c_str()), true);
			return false;
		}
		_textures.clear();
		_fit_pending = true;
		_slide = _widget = -1;
		_links_trusted = _trust_choice = false;
		reset_history();
		_modified = false;
		_prefs.add_recent(folder);
		save_preferences();
		Logger::log("Opened " + folder);
		status(i18n::fmt(TR("MSG_OPENED"), folder.c_str()));
		return true;
	}

	bool App::save()
	{
		if (_presentation.folder().empty())
			return save_as();
		std::string error;
		if (!_presentation.save(_presentation.folder(), error))
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_SAVE_FAILED"), _presentation.folder().c_str()), true);
			return false;
		}
		_modified = false;
		status(i18n::fmt(TR("MSG_SAVED"), _presentation.folder().c_str()));
		return true;
	}

	bool App::save_as()
	{
		const std::string folder = platform::open_folder_dialog();
		if (folder.empty())
			return false;
		// never overwrite another presentation
		if (folder != _presentation.folder() && platform::exists(platform::combine(folder, model::Presentation::file_name)))
		{
			status(i18n::fmt(TR("MSG_FOLDER_HAS_PRESENTATION"), folder.c_str()), true);
			return false;
		}
		std::string error;
		if (!_presentation.save(folder, error))
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_SAVE_FAILED"), folder.c_str()), true);
			return false;
		}
		_modified = false;
		_prefs.add_recent(folder);
		save_preferences();
		status(i18n::fmt(TR("MSG_SAVED"), folder.c_str()));
		return true;
	}

	// ---- State ----

	void App::touch()
	{
		_modified = true;
		_changed = true;
	}

	void App::status(const std::string& text, bool error)
	{
		_status = text;
		_status_error = error;
		_status_time = ImGui::GetTime();
	}

	void App::update_title()
	{
		std::string title = app_name;
		if (!_presentation.title.empty())
			title += " - " + _presentation.title;
		else if (!_presentation.folder().empty())
			title += " - " + platform::file_name(_presentation.folder());
		if (_modified)
			title += " *";
		if (title != _shown_title)
		{
			glfwSetWindowTitle(_window.handle(), title.c_str());
			_shown_title = title;
		}
	}

	void App::save_preferences()
	{
		if (!_prefs.save(_prefs_path))
			Logger::error("cannot write " + _prefs_path);
	}

	// ---- Script ----

	bool App::command(const std::vector<std::string>& args)
	{
		const std::string& name = args[0];
		const std::string arg = args.size() > 1 ? args[1] : std::string();
		if (name == "new")
			new_presentation();
		else if (name == "open" && !arg.empty())
			open(arg);
		else if (name == "save")
		{
			std::string error;
			const std::string folder = arg.empty() ? _presentation.folder() : arg;
			if (folder.empty() || !_presentation.save(folder, error))
				std::printf("save failed: %s\n", error.c_str());
			else
				_modified = false;
		}
		else if (name == "title")
			_presentation.title = arg, touch();
		else if (name == "add_slide")
		{
			_presentation.slides.emplace_back();
			_presentation.slides.back().title = arg;
			touch();
		}
		else if (name == "add_widget" && args.size() > 2)
		{
			const int slide = std::atoi(arg.c_str()) - 1;			// slides are numbered from 1 as on screen
			if (slide < 0 || slide >= (int)_presentation.slides.size())
				return std::printf("no slide %s\n", arg.c_str()), true;
			for (int t = 0; t <= (int)model::WidgetType::Code; t++)
				if (args[2] == model::type_name((model::WidgetType)t))
				{
					_presentation.slides[slide].widgets.push_back(model::Widget::create((model::WidgetType)t));
					touch();
				}
		}
		else if (name == "prefs")
			_show_preferences = !_show_preferences;
		else if (name == "properties")
			_show_properties = !_show_properties;
		else if (name == "lang")
			i18n::load(arg);
		else if (name == "overview")
			overview(true);
		else if (name == "view" && args.size() > 3)
			_camera.set(view::View{ ImVec2((float)std::atof(args[1].c_str()), (float)std::atof(args[2].c_str())), (float)std::atof(args[3].c_str()) });
		else if (name == "zoom" && !arg.empty())
			_camera.move_to(_camera.zoomed_at(ImGui::GetMainViewport()->GetWorkCenter(), (float)std::atof(arg.c_str())), _prefs.animation_duration);
		else if (name == "next")
			step(1);
		else if (name == "prev")
			step(-1);
		else if (name == "goto" && !arg.empty())
			go_to(std::atoi(arg.c_str()) - 1, args.size() > 2 ? std::atoi(args[2].c_str()) - 1 : -1);	// numbered from 1
		else if (name == "edit")
			_editing = !_editing;
		else if (name == "activate" && args.size() > 2)
			activate(std::atoi(args[1].c_str()) - 1, std::atoi(args[2].c_str()) - 1);
		else if (name == "logwindow")
			_show_log = !_show_log;
		else if (name == "theme" && !arg.empty())
			set_light_theme(arg == "light");
		else if (name == "about")
			_open_about = true;
		else if (name == "presenter")
			toggle_presenter();
		else if (name == "presentershot" && !arg.empty())
			_presenter.screenshot(arg);
		else if (name == "select" && !arg.empty())
		{
			_slide = std::atoi(arg.c_str()) - 1;
			_widget = args.size() > 2 ? std::atoi(args[2].c_str()) - 1 : -1;
		}
		else if (name == "widget")
			_show_widget = !_show_widget;
		else if (name == "undo")
			undo();
		else if (name == "redo")
			redo();
		else if (name == "editgrab")
			_script_grab = !_script_grab;
		else if (name == "dump")
		{
			std::printf("%s\n", json::dump(_presentation.to_json()).c_str());
			std::fflush(stdout);
		}
		else
			return false;
		return true;
	}
}
