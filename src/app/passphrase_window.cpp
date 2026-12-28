// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/passphrase_window.h"
#include "common/i18n.h"
#include "common/secret.h"
#include "model/presentation.h"
#include "model/widgets/connection.h"
#include <imgui.h>
#include <string>
#include <vector>

namespace ui
{
	void passphrase_window(model::Presentation& presentation)
	{
		static std::string asked;						// the sealed data already asked for, answered or not
		static char phrase[128] = "";
		static bool wrong = false;

		std::vector<model::ConnectionWidget*> locked;
		for (auto& slide : presentation.slides)
			for (auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Connection)
					if (auto& c = static_cast<model::ConnectionWidget&>(*widget); c.locked)
						locked.push_back(&c);

		// after the other questions of an opening
		if (!locked.empty() && locked.front()->secret != asked && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
		{
			asked = locked.front()->secret;
			wrong = false, phrase[0] = 0;
			ImGui::OpenPopup("###passphrase");
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("PASSPHRASE_TITLE")) + "###passphrase";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize))
			return;
		ImGui::TextUnformatted(TR("CONNECTION_LOCKED"));
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		bool enter = ImGui::InputText("##phrase", phrase, sizeof(phrase), ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
		if (wrong)
			ImGui::TextUnformatted(TR("PASSPHRASE_WRONG"));
		if (ImGui::Button(TR("BTN_UNLOCK")) || enter)
		{
			secret::set_passphrase(phrase);
			bool any = false;
			for (model::ConnectionWidget* c : locked)
				any = c->unlock() || any;
			phrase[0] = 0;
			wrong = !any;
			if (wrong)
				secret::forget();
			else
				ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_LATER")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}
