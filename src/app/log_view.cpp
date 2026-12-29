// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/log_view.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/portable.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <filesystem>

namespace platform = imgui_app::platform;

namespace ui
{
	void LogView::update()
	{
		const double now = ImGui::GetTime();
		if (now - _checked > 1.0)
		{
			_checked = now;
			Logger::flush();
			std::error_code ec;
			const auto time = std::filesystem::last_write_time(portable::utf8_path(Logger::path()), ec);
			const long long stamp = ec ? 0 : (long long)time.time_since_epoch().count();
			if (stamp != _stamp)
			{
				_stamp = stamp;
				std::string text;
				platform::read_text(Logger::path(), text);
				_lines = platform::split_lines(text);
				if (_lines.size() > 3000)
					_lines.erase(_lines.begin(), _lines.end() - 3000);
				_scroll = true;
			}
		}
	}

	void LogView::draw(ImFont* mono, bool light, const std::function<void()>& buttons)
	{
		if (ImGui::Button(TR("LOG_CLEAR")))
		{
			Logger::clear();
			_lines.clear();
			_from = _to = -1;
			_stamp = -1;
			_checked = 0.0;
		}
		ImGui::SameLine();
		_filter.Draw(TR("LOG_FILTER"), ImGui::GetFontSize() * 16.0f);
		ImGui::SameLine();
		ImGui::Checkbox(TR("LOG_ERRORS_ONLY"), &_errors_only);
		ImGui::SameLine();
		if (ImGui::Button(TR("LOG_OPEN")))
		{
			Logger::flush();
			platform::open_with_system(Logger::path());
		}
		buttons();
		ImGui::Separator();

		ImGui::BeginChild("##log_text", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 1.0f));
		ImGui::PushFont(mono, ImGui::GetFontSize());
		const ImVec4 error_col = light ? ImVec4(0.75f, 0.12f, 0.10f, 1.0f) : ImVec4(0.95f, 0.45f, 0.40f, 1.0f);
		const ImVec4 warning_col = light ? ImVec4(0.65f, 0.42f, 0.0f, 1.0f) : ImVec4(0.95f, 0.75f, 0.35f, 1.0f);
		const ImVec4 success_col = light ? ImVec4(0.10f, 0.50f, 0.20f, 1.0f) : ImVec4(0.50f, 0.85f, 0.55f, 1.0f);
		// click selects a line, drag or Shift+click a range; Ctrl+C copies the lines shown in it
		const auto shown = [&](const std::string& line) {
			const bool marked = line.find("[ERROR]") != std::string::npos || line.find("[WARNING]") != std::string::npos;
			return (!_errors_only || marked) && _filter.PassFilter(line.c_str());
		};
		const int count = (int)_lines.size();
		for (int i = 0; i < count; i++)
		{
			const std::string& line = _lines[i];
			const bool error = line.find("[ERROR]") != std::string::npos, warning = line.find("[WARNING]") != std::string::npos;
			if (!shown(line))
				continue;
			ImGui::PushID(i);
			const bool selected = i >= std::min(_from, _to) && i <= std::max(_from, _to);
			ImGui::Selectable("##line", selected);
			if (ImGui::IsItemClicked())
			{
				_to = i;
				if (!ImGui::GetIO().KeyShift || _from < 0)
					_from = i;
			}
			else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left) && ImGui::IsWindowFocused()
				&& ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
				_to = i;
			ImGui::PopID();
			ImGui::SameLine(0.0f, 0.0f);
			if (error || warning || line.find("[SUCCESS]") != std::string::npos)
				ImGui::TextColored(error ? error_col : warning ? warning_col : success_col, "%s", line.c_str());
			else
				ImGui::TextUnformatted(line.c_str());
		}
		bool copy = ImGui::IsWindowFocused() && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C);
		if (ImGui::IsWindowFocused() && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_A))
			_from = 0, _to = count - 1;
		if (ImGui::BeginPopupContextWindow("##log_menu"))
		{
			copy |= ImGui::MenuItem(TR("LOG_COPY"), "Ctrl+C", false, _from >= 0);
			ImGui::EndPopup();
		}
		if (copy && _from >= 0)
		{
			std::string text;
			for (int i = std::min(_from, _to); i <= std::max(_from, _to) && i < count; i++)
				if (shown(_lines[i]))
					text += _lines[i] + "\n";
			ImGui::SetClipboardText(text.c_str());
		}
		if (_scroll && _from < 0)		// a selection stays in place while lines arrive
			ImGui::SetScrollHereY(1.0f);
		_scroll = false;
		ImGui::PopFont();
		ImGui::PopStyleVar();
		ImGui::EndChild();
	}
}
