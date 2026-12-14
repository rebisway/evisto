// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Bar of icons under the menu bar, and the window of the log

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_internal.h"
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
			if (icon_button("\xE2\x87\xA9", TR("TIP_SAVE"), false, _modified || _presentation.folder().empty()))	// down arrow
				save();
			separator();
			if (icon_button("\xE2\x86\xB6", TR("TIP_UNDO"), false, !_undo.empty()))			// anticlockwise arrow
				undo();
			ImGui::SameLine();
			if (icon_button("\xE2\x86\xB7", TR("TIP_REDO"), false, !_redo.empty()))			// clockwise arrow
				redo();
			ImGui::SameLine();
			if (icon_button("\xE2\x9C\x8E", TR("TIP_CREATION_MODE"), _editing))				// pencil
				_editing = !_editing;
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
			const ImVec2 center = ImGui::GetMainViewport()->GetWorkCenter();
			if (icon_button("\xE2\x8A\x96", TR("TIP_ZOOM_OUT")))								// circled minus
				_camera.move_to(_camera.zoomed_at(center, 1.0f / (float)_prefs.zoom_step), _prefs.animation_duration * 0.3);
			ImGui::SameLine();
			if (icon_button("\xE2\x8A\x95", TR("TIP_ZOOM_IN")))									// circled plus
				_camera.move_to(_camera.zoomed_at(center, (float)_prefs.zoom_step), _prefs.animation_duration * 0.3);
			separator();
			if (icon_button("\xE2\x97\xAB", TR("TIP_PRESENTER"), _presenter.is_open()))			// square with a vertical bisector
				toggle_presenter();
			ImGui::SameLine();
			if (icon_button(_prefs.light_theme ? "\xE2\x98\xBE" : "\xE2\x98\x80", TR("TIP_THEME"), _prefs.light_theme))	// moon / sun
			{
				set_light_theme(!_prefs.light_theme);
				save_preferences();
			}
			ImGui::SameLine();
			if (icon_button("\xE2\x98\xB0", TR("TIP_LOG"), _show_log))							// trigram
				_show_log = !_show_log;
			ImGui::SameLine();
			if (icon_button("\xE2\x9A\x99", TR("TIP_PREFERENCES"), _show_preferences))			// gear
				_show_preferences = !_show_preferences;
		}
		ImGui::End();
		ImGui::PopStyleVar(3);
	}

	void App::log_window()
	{
		if (!_show_log)
			return;
		// the file is read again when it changed, at most once per second
		const double now = ImGui::GetTime();
		if (now - _log_checked > 1.0)
		{
			_log_checked = now;
			Logger::flush();
			std::error_code ec;
			const auto time = std::filesystem::last_write_time(std::filesystem::u8path(Logger::path()), ec);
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

		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y - 20.0f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 1.0f));
		ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x * 0.7f, vp->WorkSize.y * 0.35f), ImGuiCond_FirstUseEver);
		const std::string title = std::string(TR("DLG_LOG")) + "###log";
		if (!ImGui::Begin(title.c_str(), &_show_log))
		{
			ImGui::End();
			return;
		}
		if (ImGui::Button(TR("LOG_CLEAR")))
		{
			Logger::clear();
			_log_lines.clear();
			_log_stamp = -1;
			_log_checked = 0.0;
		}
		ImGui::SameLine();
		_log_filter.Draw(TR("LOG_FILTER"), ImGui::GetFontSize() * 16.0f);
		ImGui::SameLine();
		ImGui::Checkbox(TR("LOG_ERRORS_ONLY"), &_log_errors_only);
		ImGui::Separator();

		ImGui::BeginChild("##log_text", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 1.0f));
		ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
		const bool light = _prefs.light_theme;
		const ImVec4 error_col = light ? ImVec4(0.75f, 0.12f, 0.10f, 1.0f) : ImVec4(0.95f, 0.45f, 0.40f, 1.0f);
		const ImVec4 warning_col = light ? ImVec4(0.65f, 0.42f, 0.0f, 1.0f) : ImVec4(0.95f, 0.75f, 0.35f, 1.0f);
		const ImVec4 success_col = light ? ImVec4(0.10f, 0.50f, 0.20f, 1.0f) : ImVec4(0.50f, 0.85f, 0.55f, 1.0f);
		for (const std::string& line : _log_lines)
		{
			const bool error = line.find("[ERROR]") != std::string::npos, warning = line.find("[WARNING]") != std::string::npos;
			if ((_log_errors_only && !error && !warning) || !_log_filter.PassFilter(line.c_str()))
				continue;
			if (error || warning || line.find("[SUCCESS]") != std::string::npos)
				ImGui::TextColored(error ? error_col : warning ? warning_col : success_col, "%s", line.c_str());
			else
				ImGui::TextUnformatted(line.c_str());
		}
		if (_log_scroll)
			ImGui::SetScrollHereY(1.0f);
		_log_scroll = false;
		ImGui::PopFont();
		ImGui::PopStyleVar();
		ImGui::EndChild();
		ImGui::End();
	}
}
