// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Find and replace window (Ctrl+F)

#include "app/app.h"
#include "common/i18n.h"
#include "model/replace.h"
#include <cstdio>

namespace ui
{
	namespace
	{
		bool field(const char* label, std::string& value)
		{
			char buffer[256];
			std::snprintf(buffer, sizeof buffer, "%s", value.c_str());
			ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 8.0f);
			const bool changed = ImGui::InputText(label, buffer, sizeof buffer);
			if (changed)
				value = buffer;
			return changed;
		}
	}

	void App::find_window()
	{
		if (!_show_find || _presenting)
			return;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 30.0f, vp->WorkPos.y + 60.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
		ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 34.0f, ImGui::GetFontSize() * 26.0f), ImGuiCond_FirstUseEver);
		const std::string title = std::string(TR("DLG_FIND")) + "###find";
		if (ImGui::Begin(title.c_str(), &_show_find))
		{
			if (ImGui::IsWindowAppearing())
				ImGui::SetKeyboardFocusHere();
			field(TR("FIND_TEXT"), _find_text);
			field(TR("FIND_REPLACE"), _replace_text);
			ImGui::Checkbox(TR("FIND_CASE"), &_find_case);
			const auto matches = model::replace_text(_presentation, _find_text, nullptr, _find_case);
			int total = 0;
			for (const auto& match : matches)
				total += match.count;
			ImGui::SameLine();
			ImGui::BeginDisabled(matches.empty());
			if (ImGui::Button(TR("FIND_REPLACE_ALL")))
			{
				model::replace_text(_presentation, _find_text, &_replace_text, _find_case);
				touch();
			}
			ImGui::EndDisabled();
			// a channel is renamed where it is used, which a replacement of texts does not do
			_channels_checked = -1.0;
			refresh_channel_rows();
			if (taken(_find_text))
			{
				ImGui::SameLine();
				if (ImGui::Button(TR("CHANNELS_RENAME")))
					rename_channel(_find_text, _replace_text);
			}
			ImGui::SameLine();
			ImGui::TextDisabled("%d", total);
			ImGui::Separator();
			if (ImGui::BeginChild("##matches"))
				for (int i = 0; i < (int)matches.size(); i++)
				{
					const auto& match = matches[i];
					const auto& slide = _presentation.slides[match.slide];
					const std::string where = std::to_string(match.slide + 1) + " \xC2\xB7 " + (match.widget < 0 ? slide.title : widget_label(*slide.widgets[match.widget]));
					ImGui::PushID(i);
					const ImVec2 at = ImGui::GetCursorScreenPos();
					if (ImGui::Selectable("##match", false, 0, ImVec2(0.0f, ImGui::GetTextLineHeight() * 2.0f)))
						go_to(match.slide, match.widget);
					ImGui::GetWindowDrawList()->AddText(at, ImGui::GetColorU32(ImGuiCol_TextDisabled), where.c_str());
					ImGui::GetWindowDrawList()->AddText(ImVec2(at.x, at.y + ImGui::GetTextLineHeight()), ImGui::GetColorU32(ImGuiCol_Text), match.excerpt.c_str());
					ImGui::PopID();
				}
			ImGui::EndChild();
		}
		ImGui::End();
	}
}
