// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Window of the connections of the presentation: state, error, messages counted and the last ones exchanged.

#include "app/app.h"
#include "devices/connection_manager.h"
#include "common/i18n.h"
#include <cfloat>

namespace ui
{
	void App::connections_window()
	{
		if (!_show_connections)
			return;
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 40.0f, em * 28.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("MENU_CONNECTIONS")) + "###connections").c_str(), &_show_connections))
		{
			ImGui::End();
			return;
		}
		static const char* protocols[] = { "MQTT", "Gamepad", "MIDI", "Serial", "Modbus", "HTTP" };
		static const char* states[] = { "CONN_STOPPED", "CONN_CONNECTING", "CONN_CONNECTED", "CONN_FAILED" };
		const double now = ImGui::GetTime();
		int shown = 0;
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
			for (const auto& widget : _presentation.slides[s].widgets)
			{
				if (widget->type() != model::WidgetType::Connection)
					continue;
				const auto& c = static_cast<const model::ConnectionWidget&>(*widget);
				shown++;
				ImGui::PushID(&c);
				const int status = _connection_manager->status(c);
				const std::string title = std::to_string(s + 1) + "  " + protocols[(int)c.protocol] + (c.label.empty() ? "" : "  " + c.label)
					+ "  -  " + TR(status < 0 ? "CONN_NOT_ALLOWED" : states[std::clamp(status, 0, 3)]) + "###c";
				if (ImGui::CollapsingHeader(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
				{
					if (const std::string error = _connection_manager->error(c); !error.empty())
					{
						ImGui::PushTextWrapPos(0.0f);
						ImGui::TextColored(ImVec4(0.90f, 0.30f, 0.26f, 1.0f), "%s", error.c_str());
						ImGui::PopTextWrapPos();
					}
					const ConnectionManager::Traffic* traffic = _connection_manager->traffic(c);
					if (!traffic || (!traffic->received && !traffic->sent))
						ImGui::TextDisabled("%s", TR("CONN_NO_TRAFFIC"));
					else
					{
						ImGui::Text("%s : %llu    %s : %llu", TR("CONN_RECEIVED"), (unsigned long long)traffic->received, TR("CONN_SENT"), (unsigned long long)traffic->sent);
						if (traffic->received)
						{
							char age[32], every[32];
							std::snprintf(age, sizeof age, "%.1f", now - traffic->last_received);
							std::snprintf(every, sizeof every, "%.2f", traffic->interval);
							ImGui::TextDisabled("%s", i18n::fmt(TR("CONN_TIMING"), age, every).c_str());
						}
						if (ImGui::BeginChild("##frames", ImVec2(0.0f, em * 9.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
						{
							ImGui::PushFont(_window.font("mono"), em);
							// the newest first
							for (auto it = traffic->frames.rbegin(); it != traffic->frames.rend(); ++it)
								ImGui::Text("%8.2f s  %s  %s", it->time, it->sent ? "->" : "<-", it->text.c_str());
							ImGui::PopFont();
						}
						ImGui::EndChild();
					}
				}
				ImGui::PopID();
			}
		if (!shown)
			ImGui::TextDisabled("%s", TR("CONN_NONE"));
		ImGui::End();
	}
}
