// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The language of the texts of a presentation which carries several.

#include "app/app.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cfloat>

namespace w = imgui_widgets;

namespace ui
{
	namespace
	{
		// The languages offered when one is added; any other code may be typed
		const std::pair<const char*, const char*> known[] = {
			{ "de-de", "Deutsch" }, { "en-us", "English" }, { "es-es", "Espa\xc3\xb1ol" }, { "fr-fr", "Fran\xc3\xa7" "ais" },
			{ "it-it", "Italiano" }, { "nl-nl", "Nederlands" }, { "pl-pl", "Polski" }, { "pt-br", "Portugu\xc3\xaas (Brasil)" },
			{ "pt-pt", "Portugu\xc3\xaas" }, { "sv-se", "Svenska" }, { "da-dk", "Dansk" }, { "ru-ru", "\xd0\xa0\xd1\x83\xd1\x81\xd1\x81\xd0\xba\xd0\xb8\xd0\xb9" } };

		std::string name_of(const std::pair<std::string, std::string>& language)
		{
			for (const auto& [code, name] : known)
				if (language.first == code && (language.second.empty() || language.second == language.first))
					return name;
			return language.second.empty() ? language.first : language.second;
		}
	}

	// The properties of the presentation: the languages its texts are translated into
	void App::language_rows()
	{
		auto& languages = _presentation.text_languages;
		auto has = [&](const std::string& code) {
			return std::any_of(languages.begin(), languages.end(), [&](const auto& l) { return l.first == code; });
		};
		w::row(TR("PROP_TEXT_LANGUAGES"));
		// none declared: the presentation is in the language of the interface, which joins the list with a second one
		auto declare = [&](const std::string& code, const std::string& name) {
			if (languages.empty() && code != i18n::current())
				languages.push_back({ i18n::current(), name_of({ i18n::current(), "" }) });
			languages.push_back({ code, name });
			touch();
		};
		if (languages.empty())
			ImGui::Text("%s (%s)", name_of({ i18n::current(), "" }).c_str(), i18n::current().c_str());
		for (int i = 0; i < (int)languages.size(); i++)
		{
			ImGui::PushID(i);
			// the last language stays: without it the translated texts would show their keys
			ImGui::BeginDisabled(languages.size() < 2);
			const bool removed = ImGui::SmallButton("x");
			ImGui::EndDisabled();
			if (removed)
			{
				// its translations go with it
				_presentation.translations.erase(languages[i].first);
				languages.erase(languages.begin() + i);
				touch();
				ImGui::PopID();
				break;
			}
			ImGui::SameLine();
			ImGui::Text("%s (%s)", name_of(languages[i]).c_str(), languages[i].first.c_str());
			ImGui::PopID();
		}
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::BeginCombo("##add_language", TR("BTN_ADD_LANGUAGE")))
		{
			for (const auto& [code, name] : known)
				if (!has(code) && !(languages.empty() && code == i18n::current()) && ImGui::Selectable(name))
					declare(code, name);
			ImGui::Separator();
			static std::string code, name;
			w::input("##code", code, "ja-jp");
			w::input("##name", name, TR("APP_NAME"));
			if (ImGui::Button(TR("BTN_ADD_LANGUAGE")) && !code.empty() && !has(code))
			{
				declare(code, name.empty() ? code : name);
				code.clear(), name.clear();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndCombo();
		}
	}

	// The display size of the applications, just left of the list of languages
	void App::zoom_combo()
	{
		const int sizes[] = { 50, 75, 100, 125, 150, 200 };
		const float width = ImGui::GetFontSize() * 5.0f;
		float right = ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
		if (_presentation.text_languages.size() > 1)
			right -= ImGui::GetFontSize() * 9.0f + ImGui::GetStyle().ItemSpacing.x;
		ImGui::SameLine();
		ImGui::SetCursorPosX(right - width);
		// a field to type any size in, and a button which lists the usual ones
		const float arrow = ImGui::GetFrameHeight();
		ImGui::SetNextItemWidth(width - arrow);
		int typed = _app_zoom;
		// taken when Enter is pressed or the field is left, so that "150" does not pass through 1 %
		ImGui::InputScalar("##app_zoom", ImGuiDataType_S32, &typed, nullptr, nullptr, "%d %%");
		if (ImGui::IsItemDeactivatedAfterEdit())
			_app_zoom = std::clamp(typed, 10, 400);
		ImGui::SameLine(0.0f, 0.0f);
		if (ImGui::BeginCombo("##app_zoom_sizes", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft))
		{
			for (int size : sizes)
				if (ImGui::Selectable((std::to_string(size) + " %").c_str(), size == _app_zoom))
					_app_zoom = size;
			ImGui::EndCombo();
		}
	}

	// A list at the right end of the current bar, shown when there is a choice to make
	void App::language_combo()
	{
		const auto& languages = _presentation.text_languages;
		if (languages.size() < 2)
			return;
		// the one shown: the language asked for, else English, else the first declared
		std::string current = i18n::text_language();
		std::string shown;
		for (const std::string& wanted : { current, std::string("en-us"), languages.front().first })
			for (const auto& language : languages)
				if (shown.empty() && language.first == wanted)
					current = wanted, shown = name_of(language);
		const float width = ImGui::GetFontSize() * 9.0f;
		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetWindowWidth() - width - ImGui::GetStyle().WindowPadding.x);
		ImGui::SetNextItemWidth(width);
		if (ImGui::BeginCombo("##text_language", shown.c_str()))
		{
			for (const auto& language : languages)
				if (ImGui::Selectable(name_of(language).c_str(), language.first == current))
					i18n::set_text_language(language.first);
			ImGui::EndCombo();
		}
	}
}
