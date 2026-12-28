// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The translations of the texts of a widget: a text made translatable is replaced by "@KEY", and the presentation
// keeps what each language shows for it.

#include <algorithm>
#include "editor/panels/translation_popup.h"
#include "editor/panels/rows.h"
#include "common/i18n.h"
#include "imgui.h"
#include "imgui_widgets.h"

namespace w = imgui_widgets;

namespace ui
{
	namespace
	{
		bool field(const char* id, std::string& text, bool multiline)
		{
			if (multiline)
				return multiline_field(id, text, ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 3.5f));
			ImGui::SetNextItemWidth(-FLT_MIN);
			return w::input(id, text);
		}

		// The first TEXT_n which no language uses
		std::string free_key(const i18n::Texts& texts)
		{
			for (int n = 1;; n++)
			{
				const std::string key = "TEXT_" + std::to_string(n);
				bool used = false;
				for (const auto& [language, values] : texts)
					used |= values.count(key) != 0;
				if (!used)
					return key;
			}
		}
	}

	void translations_button(PanelHost& host, const std::vector<Translatable>& items)
	{
		// nothing to translate with a single language; a text already replaced by its key stays editable
		const bool keyed = std::any_of(items.begin(), items.end(), [](const Translatable& item) { return item.text->starts_with('@'); });
		if (host.presentation().text_languages.size() < 2 && !keyed)
			return;
		if (ImGui::SmallButton(TR("BTN_TRANSLATIONS")))
			ImGui::OpenPopup("##translations");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 34.0f, ImGui::GetMainViewport()->WorkSize.y * 0.7f), ImGuiCond_Appearing);
		if (!ImGui::BeginPopupModal("##translations", nullptr, ImGuiWindowFlags_NoTitleBar))
			return;
		ImGui::SeparatorText(TR("BTN_TRANSLATIONS"));
		i18n::Texts& texts = host.presentation().translations;
		const auto& languages = host.presentation().text_languages;
		if (ImGui::BeginChild("##texts", ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing())))
			for (int i = 0; i < (int)items.size(); i++)
			{
				const Translatable& item = items[i];
				std::string& source = *item.text;
				const std::string shown = source.empty() ? item.fallback : source;
				if (shown.empty())
					continue;
				ImGui::PushID(i);
				ImGui::SeparatorText(item.title.c_str());
				if (source.size() < 2 || source[0] != '@')
				{
					ImGui::TextWrapped("%s", shown.c_str());
					if (!languages.empty() && ImGui::Button(TR("BTN_TRANSLATE")))
					{
						const std::string key = free_key(texts);
						// (the text stays in the language of the interface when declared, else in the first one)
						std::string code = languages.front().first;
						for (const auto& [declared, name] : languages)
							if (declared == i18n::current())
								code = declared;
						texts[code][key] = shown;
						source = "@" + key;
						host.touch();
					}
				}
				else if (ImGui::BeginTable("##languages", 2))
				{
					const std::string key = source.substr(1);
					ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthFixed);
					ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch);
					for (const auto& [code, name] : languages)
					{
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImGui::TextUnformatted(name.empty() ? code.c_str() : name.c_str());
						ImGui::TableNextColumn();
						ImGui::PushID(code.c_str());
						const auto found = texts.find(code);
						std::string value = found != texts.end() && found->second.count(key) ? found->second.at(key) : std::string();
						if (field("##value", value, item.multiline))
						{
							// an empty text is left to English
							if (!value.empty())
								texts[code][key] = value;
							else if (found != texts.end())
							{
								found->second.erase(key);
								if (found->second.empty())
									texts.erase(found);
							}
							host.touch();
						}
						ImGui::PopID();
					}
					ImGui::EndTable();
				}
				ImGui::PopID();
			}
		ImGui::EndChild();
		if (ImGui::Button(TR("BTN_CLOSE")))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}
