// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Radio controls shown as a drop-down list or as a button which opens a selection window.

#include "app/app.h"
#include "view/renderer.h"
#include "common/i18n.h"
#include "model/widgets/control.h"
#include <cfloat>

namespace ui
{
	// Called right after the invisible button of the control, which covers lo to hi
	void App::use_choice(const model::ControlWidget& c, ImVec2 lo, ImVec2 hi)
	{
		const bool window = c.style == "window";
		if (ImGui::IsItemActivated())
			ImGui::OpenPopup("##choice");
		if (window)
			ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		else
			ImGui::SetNextWindowPos(ImVec2(lo.x, hi.y));
		ImGui::SetNextWindowSizeConstraints(ImVec2(window ? 320.0f : hi.x - lo.x, 0.0f), ImVec2(FLT_MAX, ImGui::GetMainViewport()->WorkSize.y * 0.7f));
		const bool open = window ? ImGui::BeginPopupModal("##choice", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)
			: ImGui::BeginPopup("##choice");
		if (!open)
			return;
		ImGui::PushFont(nullptr, (hi.y - lo.y) * 0.42f);
		const int chosen = (int)_renderer->control_value(c);
		if (window && !c.label.empty())
			ImGui::SeparatorText(i18n::local(c.label));
		for (int i = 0; i < (int)c.options.size(); i++)
		{
			ImGui::PushID(i);
			if (ImGui::Selectable(i18n::local(c.options[i]), i == chosen) && !c.channel.empty())
				form_set(c.channel, json::Value::of((double)i), true);
			ImGui::PopID();
		}
		if (window)
		{
			ImGui::Separator();
			if (ImGui::Button(TR("BTN_CLOSE")))
				ImGui::CloseCurrentPopup();
		}
		ImGui::PopFont();
		ImGui::EndPopup();
	}
}
