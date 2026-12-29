// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Window of the time each slide and each of its widgets takes: drawn, on the screen, and simulated by the engine.

#include "app/app.h"
#include "view/renderer.h"
#include "app/runtime/core_simulation.h"
#include "common/i18n.h"
#include <cfloat>

namespace ui
{
	void App::profile_window()
	{
		// measured only while the window is shown
		_renderer->timings = _show_profile ? &_draw_times : nullptr;
		_simulation->profile(_show_profile);
		if (!_show_profile)
		{
			_draw_times.clear();
			return;
		}
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 34.0f, em * 24.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("MENU_PROFILE")) + "###profile").c_str(), &_show_profile))
		{
			ImGui::End();
			return;
		}
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextDisabled("%s", TR("PROFILE_HINT"));
		ImGui::PopTextWrapPos();
		const std::map<std::string, double> simulated = _simulation->costs();		// by "slide/widget" from 1, in milliseconds
		auto cell = [](double ms) {
			ImGui::TableNextColumn();
			if (ms >= 0.0)
				ImGui::Text("%.2f", ms);
			else
				ImGui::TextDisabled("-");
		};
		auto drawn = [&](const void* key) {
			const auto it = _draw_times.find(key);
			return it == _draw_times.end() ? -1.0 : it->second;
		};
		if (ImGui::BeginTable("##profile", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn(TR("PROFILE_ITEM"), ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn(TR("PROFILE_DRAW"), ImGuiTableColumnFlags_WidthFixed, em * 7.0f);
			ImGui::TableSetupColumn(TR("PROFILE_SIMULATION"), ImGuiTableColumnFlags_WidthFixed, em * 7.0f);
			ImGui::TableHeadersRow();
			for (int s = 0; s < (int)_presentation.slides.size(); s++)
			{
				const model::Slide& slide = _presentation.slides[s];
				const std::string at = std::to_string(s + 1) + "/";
				double total = -1.0;
				for (int w = 0; w < (int)slide.widgets.size(); w++)
					if (const auto it = simulated.find(at + std::to_string(w + 1)); it != simulated.end())
						total = std::max(total, 0.0) + it->second;
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::PushID(s);
				const bool open = ImGui::TreeNodeEx((std::to_string(s + 1) + "  " + slide.title).c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
				cell(drawn(&slide));
				cell(total);
				if (open)
				{
					for (int w = 0; w < (int)slide.widgets.size(); w++)
					{
						const auto it = simulated.find(at + std::to_string(w + 1));
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImGui::TextUnformatted(widget_label(*slide.widgets[w]).c_str());
						cell(drawn(slide.widgets[w].get()));
						cell(it == simulated.end() ? -1.0 : it->second);
					}
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		ImGui::End();
	}
}
