// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Information about the document: author, copyright, comment, dates...

#include "ui/app.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "ui/fields.h"

namespace w = imgui_widgets;

namespace ui
{
	void App::information_window()
	{
		if (!_show_information || _presenting)
			return;
		const float em = ImGui::GetFontSize();
		const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
		ImGui::SetNextWindowPos(center, ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(em * 36.0f, em * 40.0f), ImGuiCond_FirstUseEver);
		if (ImGui::Begin((std::string(TR("DLG_INFORMATION")) + "###information").c_str(), &_show_information))
		{
			model::Meta& meta = _presentation.meta;
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextDisabled("%s", TR("INFO_NOTE"));
			ImGui::PopTextWrapPos();
			if (w::begin_form("##information_form", label_column()))
			{
				auto line = [&](const char* key, const char* id, std::string& text) {
					label_row(key);
					if (w::input(id, text))
						touch();
				};
				auto block = [&](const char* key, const char* id, std::string& text) {
					label_row(key);
					if (multiline_field(id, text, ImVec2(-FLT_MIN, em * 4.6f)))
						touch();
				};
				line("INFO_AUTHOR", "##author", meta.author);
				line("INFO_ORGANIZATION", "##organization", meta.organization);
				line("INFO_COPYRIGHT", "##copyright", meta.copyright);
				line("INFO_LICENSE", "##license", meta.license);
				line("INFO_VERSION", "##version", meta.version);
				line("INFO_KEYWORDS", "##keywords", meta.keywords);
				block("INFO_DESCRIPTION", "##description", meta.description);
				block("INFO_COMMENT", "##comment", meta.comment);
				block("INFO_SOURCES", "##sources", meta.sources);
				label_row("INFO_DATES");
				if (ImGui::Checkbox("##dates", &meta.dates))
				{
					if (!meta.dates)
						meta.created.clear(), meta.modified.clear();
					touch();
				}
				label_row("INFO_CREATED");
				ImGui::TextUnformatted(meta.created.empty() ? "-" : meta.created.c_str());
				label_row("INFO_MODIFIED");
				ImGui::TextUnformatted(meta.modified.empty() ? "-" : meta.modified.c_str());
				w::end_form();
			}
			if (ImGui::Button(TR("BTN_INFORMATION_CLEAR")))
				meta.clear(), touch();
			ImGui::SetItemTooltip("%s", TR("BTN_INFORMATION_CLEAR_TIP"));
		}
		ImGui::End();
	}
}
