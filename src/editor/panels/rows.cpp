// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/rows.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <cfloat>
#include <string>

namespace w = imgui_widgets;

namespace ui
{
	float label_column()
	{
		return 150.0f * ImGui::GetFontSize() / 16.0f;
	}

	void label_row(const char* key)
	{
		const char* label = TR(key);
		w::row(label);
		// the label is still the last item
		if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
			return;
		const std::string tip = std::string(key) + "_TIP";
		const char* text = TR(tip.c_str());
		const bool explained = tip != text;					// a missing key answers itself
		if (!explained && ImGui::GetItemRectSize().x <= label_column())
			return;
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
		ImGui::TextUnformatted(explained ? text : label);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
		ImGui::SetNextItemWidth(-FLT_MIN);						// asked by the row, and lost to the tooltip
	}
}
