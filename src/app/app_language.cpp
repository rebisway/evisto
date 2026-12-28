// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The language of the texts of a presentation which carries several.

#include "app/app.h"
#include "common/i18n.h"

namespace ui
{
	// A list at the right end of the current bar, shown when there is a choice to make
	void App::language_combo()
	{
		const auto& texts = _presentation.translations;
		if (texts.size() < 2)
			return;
		const auto languages = i18n::languages();
		const std::string current = i18n::text_language();
		std::string shown = current;
		for (const auto& [code, name] : languages)
			if (code == current)
				shown = name;
		const float width = ImGui::GetFontSize() * 9.0f;
		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetWindowWidth() - width - ImGui::GetStyle().WindowPadding.x);
		ImGui::SetNextItemWidth(width);
		if (ImGui::BeginCombo("##text_language", shown.c_str()))
		{
			for (const auto& [code, name] : languages)
				if (texts.count(code) && ImGui::Selectable(name.c_str(), code == current))
					i18n::set_text_language(code);
			ImGui::EndCombo();
		}
	}
}
