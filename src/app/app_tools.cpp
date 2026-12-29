// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Bar of icons under the menu bar, and the window of the log

#include "app/app.h"
#include "common/update_check.h"
#include "model/recording.h"
#include "settings/preferences.h"
#include "common/portable.h"
#include "app/preferences_editor.h"
#include "app/recording_manager.h"
#include "app/script_manager.h"
#include "app/history_manager.h"
#include "common/association.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/version.h"
#include "imgui_app_platform.h"
#include "imgui_internal.h"
#include "script/pyhost.h"
#include <algorithm>
#include <filesystem>

namespace platform = imgui_app::platform;

namespace ui
{
	// A small button showing a glyph of the font (DejaVu holds the symbols), with its text as tooltip; `on` draws it pressed
	static bool icon_button(const char* icon, const char* tooltip, bool on = false, bool enabled = true)
	{
		if (on)
			ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		ImGui::BeginDisabled(!enabled);
		const bool clicked = ImGui::Button(icon, ImVec2(ImGui::GetFrameHeight() * 1.25f, 0.0f));
		ImGui::EndDisabled();
		if (on)
			ImGui::PopStyleColor();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("%s", tooltip);
		return clicked;
	}

	static void separator()
	{
		ImGui::SameLine();
		ImGui::TextDisabled("|");
		ImGui::SameLine();
	}

	void App::toolbar()
	{
		if (!_prefs.show_toolbar)
			return;
		const float height = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y * 2.0f - 4.0f;
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 3.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 4.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, ImGui::GetStyle().FramePadding.y));
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;
		// the bar takes its height from the work area: the wheel and the panels start below it
		if (ImGui::BeginViewportSideBar("##toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, height, flags))
		{
			if (icon_button("+", TR("TIP_NEW")))
				request(Pending::New);
			ImGui::SameLine();
			if (icon_button("\xE2\x8F\x8F", TR("TIP_OPEN")))									// eject
				ask_open();
			ImGui::SameLine();
			if (icon_button("\xE2\x87\xA9", TR("TIP_SAVE"), false, _modified || _script_manager->talk_changed || _presentation.folder().empty()))	// down arrow
				save();
			separator();
			if (icon_button("\xE2\x86\xB6", TR("TIP_UNDO"), false, _history->undo_count() != 0))			// anticlockwise arrow
				undo();
			ImGui::SameLine();
			if (icon_button("\xE2\x86\xB7", TR("TIP_REDO"), false, _history->redo_count() != 0))			// clockwise arrow
				redo();
			ImGui::SameLine();
			if (icon_button("\xE2\x9C\x8E", TR("TIP_CREATION_MODE"), _editing))				// pencil
				_editing = !_editing;
			ImGui::SameLine();
			const model::WireMode wires = wire_display();
			const std::string wire_tip = std::string(TR("TIP_CHANNEL_WIRES")) + " - " + wire_mode_label(wires);
			if (icon_button(wires == model::WireMode::Activity ? "\xE2\x9A\xA1" : "\xE2\x86\x9D", wire_tip.c_str(), wires != model::WireMode::Hidden))
				toggle_wires();
			separator();
			if (icon_button("\xE2\x97\x8E", TR("TIP_OVERVIEW")))								// bullseye
				overview(true);
			ImGui::SameLine();
			if (icon_button("\xE2\x97\x80", TR("TIP_PREVIOUS")))								// left triangle
				step(-1);
			ImGui::SameLine();
			if (icon_button("\xE2\x96\xB6", TR("TIP_NEXT")))									// right triangle
				step(1);
			ImGui::SameLine();
			const ImVec2 center = view_center();
			if (icon_button("\xE2\x8A\x96", TR("TIP_ZOOM_OUT")))								// circled minus
				_camera.move_to(_camera.zoomed_at(center, 1.0f / (float)_prefs.zoom_step), _prefs.animation_duration * 0.3);
			ImGui::SameLine();
			if (icon_button("\xE2\x8A\x95", TR("TIP_ZOOM_IN")))									// circled plus
				_camera.move_to(_camera.zoomed_at(center, (float)_prefs.zoom_step), _prefs.animation_duration * 0.3);
			separator();
			if (icon_button("\xE2\x96\xA3", TR("TIP_PRESENT")))									// square holding a square
				start_presenting(true);
			ImGui::SameLine();
			if (icon_button("\xE2\x97\xAB", TR("TIP_PRESENTER"), _presenter.is_open()))			// square with a vertical bisector
				toggle_presenter();
			ImGui::SameLine();
			if (icon_button("\xE2\x97\x89", TR("TIP_RECORDER"), _recording_manager->show_recorder))					// fisheye
				_recording_manager->show_recorder = !_recording_manager->show_recorder;
			ImGui::SameLine();
			// the glyph of the theme shown (moon, half disc, sun); a click goes to the next one
			static const char* glyphs[] = { "\xE2\x98\xBE", "\xE2\x97\x90", "\xE2\x98\x80" };
			if (icon_button(glyphs[std::clamp(_prefs.theme, 0, 2)], TR("TIP_THEME")))
			{
				set_theme((_prefs.theme + 1) % 3);
				save_preferences();
			}
			ImGui::SameLine();
			if (icon_button("\xE2\x98\xB0", TR("TIP_LOG"), _show_log))							// trigram
				toggle_panel(Panel::Log);
			ImGui::SameLine();
			if (icon_button("\xE2\x87\x84", TR("TIP_CHANNELS"), _show_channels))				// two arrows
				toggle_panel(Panel::Channels);
			ImGui::SameLine();
			if (icon_button("\xE2\x9A\x99", TR("TIP_PREFERENCES"), _preferences_editor->open))			// gear
				_preferences_editor->open = !_preferences_editor->open;
			language_combo();
		}
		ImGui::End();
		ImGui::PopStyleVar(3);
	}

	void App::toggle_panel(Panel panel)
	{
		bool& show = panel == Panel::Log ? _show_log : _show_channels;
		const bool docked = panel == Panel::Log ? _prefs.log_docked : _prefs.channels_docked;
		// a docked panel behind the other tab comes to the front instead of closing
		if (show && docked && _panel_tab != panel && _panel_tab != Panel::None)
			_panel_select = panel;
		else if ((show = !show))
			_panel_select = panel;
	}

	// Simulation controls of the channel inspector, as icons like those of the toolbar
	void App::simulation_row()
	{
		const bool paused = _clock.paused();
		if (icon_button(paused ? "\xE2\x96\xB6" : "\xE2\x80\x96", TR(paused ? "SIM_RESUME" : "SIM_PAUSE"), paused))	// triangle or two bars
			_clock.pause(!paused);
		ImGui::SameLine();
		if (icon_button("\xE2\x96\xB6|", TR("SIM_STEP"), false, paused))											// triangle and bar
			_clock.single_step();
		ImGui::SameLine();
		if (icon_button("\xE2\x86\xBA", TR("SIM_RESTART")))															// open circle arrow
			_restart_simulation = true;
		ImGui::SameLine();
		float speed = (float)_clock.speed();
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
		if (ImGui::SliderFloat("##speed", &speed, 0.1f, (float)core::Clock::max_speed, "x %.2f", ImGuiSliderFlags_Logarithmic))
			_clock.set_speed(speed);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("SIM_SPEED"));
		ImGui::SameLine();
		ImGui::Text("t = %.2f s", _clock.time());
	}

	void App::bottom_panel()
	{
		sample_recorder();
		if (_show_log)
		{
			// the file is read again when it changed, at most once per second
			const double now = ImGui::GetTime();
			if (now - _log_checked > 1.0)
			{
				_log_checked = now;
				Logger::flush();
				std::error_code ec;
				const auto time = std::filesystem::last_write_time(portable::utf8_path(Logger::path()), ec);
				const long long stamp = ec ? 0 : (long long)time.time_since_epoch().count();
				if (stamp != _log_stamp)
				{
					_log_stamp = stamp;
					std::string text;
					platform::read_text(Logger::path(), text);
					_log_lines = platform::split_lines(text);
					if (_log_lines.size() > 3000)
						_log_lines.erase(_log_lines.begin(), _log_lines.end() - 3000);
					_log_scroll = true;
				}
			}
		}

		// smaller than the interface by default: more lines and rows to debug with
		ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * (float)_prefs.panel_text / 100.0f);
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const bool log = _show_log && _prefs.log_docked, channels = _show_channels && _prefs.channels_docked;
		if (log || channels)
		{
			// a panel along the bottom of the window, in front of the others, whose top edge resizes it
			const float h = log_dock_height();
			ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - h));
			ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, h));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
			ImGui::Begin("###log_dock", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
				| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse);
			ImGui::PopStyleVar();
			// not while a popup is open: it would be hidden behind
			if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
				ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
			const ImVec2 top = ImGui::GetCursorScreenPos();
			ImGui::SetCursorScreenPos(ImVec2(top.x, ImGui::GetWindowPos().y));
			ImGui::InvisibleButton("##splitter", ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetStyle().WindowPadding.y));
			if (ImGui::IsItemHovered() || ImGui::IsItemActive())
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
			if (ImGui::IsItemActive())
				_prefs.log_height = std::clamp(_prefs.log_height - ImGui::GetIO().MouseDelta.y, ImGui::GetFrameHeight() * 3.0f, vp->WorkSize.y * 0.8f);
			if (ImGui::IsItemDeactivated())
				save_preferences();
			ImGui::SetCursorScreenPos(top);
			if (ImGui::BeginTabBar("##panel_tabs"))
			{
				auto tab = [&](Panel panel, const char* label, auto contents) {
					if (!ImGui::BeginTabItem(label, nullptr, _panel_select == panel ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
						return;
					_panel_tab = panel;
					contents();
					ImGui::EndTabItem();
				};
				if (log)
					tab(Panel::Log, TR("MENU_LOG"), [&] { log_contents(true); });
				if (channels)
					tab(Panel::Channels, TR("MENU_CHANNELS"), [&] { channels_contents(true); });
				// the selection waits for the tab to exist
				if (_panel_tab == _panel_select)
					_panel_select = Panel::None;
				ImGui::EndTabBar();
			}
			ImGui::End();
		}
		else
			_panel_tab = Panel::None;

		auto free_window = [&](const std::string& title, bool& show, auto contents) {
			ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y - 20.0f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 1.0f));
			ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x * 0.7f, vp->WorkSize.y * 0.35f), ImGuiCond_FirstUseEver);
			if (ImGui::Begin(title.c_str(), &show))
				contents();
			ImGui::End();
		};
		if (_show_log && !_prefs.log_docked)
			free_window(std::string(TR("DLG_LOG")) + "###log", _show_log, [&] { log_contents(false); });
		if (_show_channels && !_prefs.channels_docked)
			free_window(std::string(TR("MENU_CHANNELS")) + "###channels", _show_channels, [&] { channels_contents(false); });
		ImGui::PopFont();
	}

	float App::log_dock_height() const
	{
		if (!((_show_log && _prefs.log_docked) || (_show_channels && _prefs.channels_docked)))
			return 0.0f;
		return std::min(_prefs.log_height, ImGui::GetMainViewport()->WorkSize.y * 0.8f);
	}

	// Right of the first line: the arrow docks at the bottom (down) or frees (up); the docked panel has its close button
	void App::panel_buttons(bool docked, bool& keep_docked, bool& show)
	{
		const float arrow = ImGui::GetFrameHeight();
		const char* close = TR("BTN_CLOSE");
		const float right = arrow + (docked ? ImGui::CalcTextSize(close).x + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().ItemSpacing.x : 0.0f);
		ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - right));
		if (ImGui::ArrowButton("##dock", docked ? ImGuiDir_Up : ImGuiDir_Down))
		{
			keep_docked = !docked;
			_panel_select = &show == &_show_log ? Panel::Log : Panel::Channels;
			save_preferences();
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR(docked ? "LOG_FREE" : "LOG_DOCK"));
		if (docked)
		{
			ImGui::SameLine();
			if (ImGui::Button(close))
			{
				// the whole panel closes, with the tabs it holds
				_show_log &= !_prefs.log_docked;
				_show_channels &= !_prefs.channels_docked;
			}
		}
	}

	// Buttons, filter and lines of the log, in the free window or the docked panel
	void App::log_contents(bool docked)
	{
		if (ImGui::Button(TR("LOG_CLEAR")))
		{
			Logger::clear();
			_log_lines.clear();
			_log_from = _log_to = -1;
			_log_stamp = -1;
			_log_checked = 0.0;
		}
		ImGui::SameLine();
		_log_filter.Draw(TR("LOG_FILTER"), ImGui::GetFontSize() * 16.0f);
		ImGui::SameLine();
		ImGui::Checkbox(TR("LOG_ERRORS_ONLY"), &_log_errors_only);
		ImGui::SameLine();
		if (ImGui::Button(TR("LOG_OPEN")))
		{
			Logger::flush();
			platform::open_with_system(Logger::path());
		}
		panel_buttons(docked, _prefs.log_docked, _show_log);
		ImGui::Separator();

		ImGui::BeginChild("##log_text", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 1.0f));
		ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
		const bool light = _prefs.light();
		const ImVec4 error_col = light ? ImVec4(0.75f, 0.12f, 0.10f, 1.0f) : ImVec4(0.95f, 0.45f, 0.40f, 1.0f);
		const ImVec4 warning_col = light ? ImVec4(0.65f, 0.42f, 0.0f, 1.0f) : ImVec4(0.95f, 0.75f, 0.35f, 1.0f);
		const ImVec4 success_col = light ? ImVec4(0.10f, 0.50f, 0.20f, 1.0f) : ImVec4(0.50f, 0.85f, 0.55f, 1.0f);
		// click selects a line, drag or Shift+click a range; Ctrl+C copies the lines shown in it
		const auto shown = [&](const std::string& line) {
			const bool marked = line.find("[ERROR]") != std::string::npos || line.find("[WARNING]") != std::string::npos;
			return (!_log_errors_only || marked) && _log_filter.PassFilter(line.c_str());
		};
		const int count = (int)_log_lines.size();
		for (int i = 0; i < count; i++)
		{
			const std::string& line = _log_lines[i];
			const bool error = line.find("[ERROR]") != std::string::npos, warning = line.find("[WARNING]") != std::string::npos;
			if (!shown(line))
				continue;
			ImGui::PushID(i);
			const bool selected = i >= std::min(_log_from, _log_to) && i <= std::max(_log_from, _log_to);
			ImGui::Selectable("##line", selected);
			if (ImGui::IsItemClicked())
			{
				_log_to = i;
				if (!ImGui::GetIO().KeyShift || _log_from < 0)
					_log_from = i;
			}
			else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left) && ImGui::IsWindowFocused()
				&& ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
				_log_to = i;
			ImGui::PopID();
			ImGui::SameLine(0.0f, 0.0f);
			if (error || warning || line.find("[SUCCESS]") != std::string::npos)
				ImGui::TextColored(error ? error_col : warning ? warning_col : success_col, "%s", line.c_str());
			else
				ImGui::TextUnformatted(line.c_str());
		}
		bool copy = ImGui::IsWindowFocused() && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C);
		if (ImGui::IsWindowFocused() && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_A))
			_log_from = 0, _log_to = count - 1;
		if (ImGui::BeginPopupContextWindow("##log_menu"))
		{
			copy |= ImGui::MenuItem(TR("LOG_COPY"), "Ctrl+C", false, _log_from >= 0);
			ImGui::EndPopup();
		}
		if (copy && _log_from >= 0)
		{
			std::string text;
			for (int i = std::min(_log_from, _log_to); i <= std::max(_log_from, _log_to) && i < count; i++)
				if (shown(_log_lines[i]))
					text += _log_lines[i] + "\n";
			ImGui::SetClipboardText(text.c_str());
		}
		if (_log_scroll && _log_from < 0)		// a selection stays in place while lines arrive
			ImGui::SetScrollHereY(1.0f);
		_log_scroll = false;
		ImGui::PopFont();
		ImGui::PopStyleVar();
		ImGui::EndChild();
	}

	void App::welcome_window()
	{
		if (_prefs.welcome_done)
			return;
		if (!ImGui::IsPopupOpen("###welcome"))
			ImGui::OpenPopup("###welcome");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("WELCOME_TITLE")) + "###welcome";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			return;
		const float wrap = ImGui::GetFontSize() * 34.0f;
		ImGui::PushTextWrapPos(wrap);
		ImGui::TextUnformatted(TR("WELCOME_TEXT"));
		ImGui::Spacing();
		ImGui::SeparatorText(TR("PREF_LANGUAGE"));
		const auto languages = i18n::languages();
		const auto current = std::find_if(languages.begin(), languages.end(), [](const auto& l) { return l.first == i18n::current(); });
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
		if (ImGui::BeginCombo("##language", current != languages.end() ? current->second.c_str() : "", ImGuiComboFlags_HeightLargest))
		{
			for (const auto& lang : languages)
			{
				const bool chosen = i18n::current() == lang.first;
				if (ImGui::Selectable(lang.second.c_str(), chosen))
				{
					_prefs.language = lang.first;
					i18n::load(lang.first);
				}
				if (chosen)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}

		// Python, looked for once: the scripts of the slides and the grammar engine need it
		ImGui::SeparatorText("Python");
		static int found = -1;
		static std::string reason;
		if (found < 0)
			found = pyhost::initialize(reason) ? 1 : 0;
		if (found)
			ImGui::TextColored(_prefs.light() ? ImVec4(0.10f, 0.45f, 0.18f, 1.0f) : ImVec4(0.45f, 0.8f, 0.5f, 1.0f), "%s", i18n::fmt(TR("WELCOME_PYTHON_FOUND"), pyhost::version().c_str()).c_str());
		else
		{
			ImGui::TextColored(_prefs.light() ? ImVec4(0.60f, 0.35f, 0.0f, 1.0f) : ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", TR("WELCOME_PYTHON_MISSING"));
			ImGui::TextDisabled("%s", reason.c_str());
			if (ImGui::Button(TR("WELCOME_PYTHON_DOWNLOAD")))
				platform::open_with_system("https://www.python.org/downloads/");
		}

		ImGui::SeparatorText(TR("WELCOME_START"));
		ImGui::Checkbox(TR("PREF_REOPEN_LAST"), &_prefs.reopen_last);
		ImGui::Checkbox(TR("PREF_CHECK_UPDATES"), &_prefs.check_updates);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PREF_CHECK_UPDATES_TIP"));
		static bool associate = true;
		if (association::available())
		{
			ImGui::Checkbox(TR("PREF_ASSOCIATE"), &associate);
			ImGui::SetItemTooltip("%s", TR("PREF_ASSOCIATE_TIP"));
		}
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		const float width = ImGui::GetFontSize() * 7.0f;
		ImGui::SetCursorPosX((ImGui::GetWindowContentRegionMax().x - width) * 0.5f);
		if (ImGui::Button("OK", ImVec2(width, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter))
		{
			_prefs.welcome_done = true;
			if (associate && association::available() && !association::active() && !association::set(true))
				status(TR("MSG_ASSOCIATE_FAILED"), true);
			save_preferences();
			ImGui::CloseCurrentPopup();
			if (_updates_allowed)
				ask_for_updates();
		}
		ImGui::EndPopup();
	}

	// The latest version is asked in the background: the application never waits for the network
	void App::ask_for_updates()
	{
		_updates_allowed = true;
		if (_prefs.check_updates && _prefs.welcome_done)	// at the first start the preference is chosen in the welcome window
			_update->start();
	}

	// Answer of the update check that runs in the background
	void App::update_tick()
	{
		std::string version, error;
		if (!_update->finished(version, error))
			return;
		// without a network nothing is shown: the log tells why
		if (version.empty())
			Logger::log("Update check: " + error);
		else if (update::newer(version, EVISTO_VERSION))
		{
			_new_version = version;
			Logger::log("Update check: version " + version + " is available");
		}
		else
			Logger::log(std::string("Update check: version ") + EVISTO_VERSION + " is up to date (latest release " + version + ")");
	}

	void App::new_version_window()
	{
		if (_new_version.empty())
			return;
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		bool open = true;
		const std::string title = std::string(TR("UPDATE_TITLE")) + "###new_version";
		if (ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize
			| ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::Text("%s %s", TR("UPDATE_AVAILABLE"), _new_version.c_str());
			ImGui::Text("%s %s", TR("UPDATE_CURRENT"), EVISTO_VERSION);
			ImGui::Spacing();
			if (ImGui::Button(TR("UPDATE_DOWNLOAD")))
			{
				platform::open_with_system(update::latest_release);
				open = false;
			}
			ImGui::SameLine();
			if (ImGui::Button(TR("UPDATE_LATER")))
				open = false;
		}
		ImGui::End();
		if (!open)
			_new_version.clear();
	}
}
