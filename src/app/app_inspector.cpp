// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Window of the connections of the presentation: state, error, messages counted and the last ones exchanged.

#include "app/app.h"
#include "app/runtime/channel_manager.h"
#include "devices/connection_manager.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/portable.h"
#include "imgui_app_platform.h"
#include "model/widgets/connection.h"
#include <cfloat>
#include <fstream>

namespace platform = imgui_app::platform;

namespace ui
{
	// Records the device into a file of the presentation, and plays such a file in its place
	void App::replay_controls(model::ConnectionWidget& c)
	{
		if (!c.replay.empty())
		{
			ImGui::TextDisabled("%s", i18n::fmt(TR("CONN_REPLAYING"), c.replay.c_str()).c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton(TR("BTN_CONN_DEVICE")))
				c.replay.clear(), touch();
			return;
		}
		// the file goes into the folder of the presentation, which must exist
		auto saved = [this] {
			if (!_presentation.folder().empty())
				return true;
			status(TR("MSG_SAVE_FIRST"));
			return save_as();
		};
		if (!_connection_manager->recording(c))
		{
			if (ImGui::SmallButton(TR("BTN_CONN_RECORD")))
				_connection_manager->record(c);
		}
		else if (ImGui::SmallButton(TR("BTN_CONN_STOP")))
		{
			const std::string lines = _connection_manager->recorded(c);
			if (lines.empty())
				status(TR("CONN_NO_TRAFFIC"), true);
			else if (saved())
			{
				// written aside, then imported under a free name
				const std::string file = platform::combine(new_work_folder(), "replay.csv");
				std::ofstream(portable::utf8_path(file), std::ios::binary) << lines;
				use_replay(c, file);
			}
		}
		ImGui::SameLine();
		if (ImGui::SmallButton(TR("BTN_CONN_FILE")) && saved())
		{
			const std::string filter = std::string("CSV") + '\0' + "*.csv" + '\0' + '\0';
			if (const std::string file = platform::open_file_dialog(filter.c_str()); !file.empty())
				use_replay(c, file);
		}
	}

	void App::use_replay(model::ConnectionWidget& c, const std::string& file)
	{
		std::string error;
		const std::string relative = _presentation.import_asset(file, error);
		if (relative.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), file.c_str()), true);
			return;
		}
		c.replay = relative;
		touch();
	}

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
		static const char* protocols[] = { "MQTT", "Gamepad", "MIDI", "Serial", "Modbus", "HTTP", "UDP", "OSC", "WebSocket", "Modbus RTU", "Serial (binary)", "HID", "Bluetooth LE", "File" };
		static const char* states[] = { "CONN_STOPPED", "CONN_CONNECTING", "CONN_CONNECTED", "CONN_FAILED" };
		const double now = ImGui::GetTime();
		int shown = 0;
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
			for (auto& widget : _presentation.slides[s].widgets)
			{
				if (widget->type() != model::WidgetType::Connection)
					continue;
				auto& c = static_cast<model::ConnectionWidget&>(*widget);
				shown++;
				ImGui::PushID(&c);
				const int status = _connection_manager->status(c);
				const std::string title = std::to_string(s + 1) + "  " + protocols[(int)c.protocol] + (c.label.empty() ? "" : "  " + c.label)
					+ "  -  " + TR(_connection_manager->silent(c) ? "CONN_SILENT" : status < 0 ? "CONN_NOT_ALLOWED" : states[std::clamp(status, 0, 3)]) + "###c";
				if (ImGui::CollapsingHeader(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
				{
					if (const std::string error = _connection_manager->error(c); !error.empty())
					{
						ImGui::PushTextWrapPos(0.0f);
						ImGui::TextColored(ImVec4(0.90f, 0.30f, 0.26f, 1.0f), "%s", error.c_str());
						ImGui::PopTextWrapPos();
					}
					replay_controls(c);
					// the values of the channels of the rows, with their units
					for (const auto& row : c.rows)
						if (double value = 0.0; !row.channel.empty() && _channels->number(row.channel, value))
							ImGui::BulletText("%s %s %g %s", row.channel.c_str(), row.send ? "->" : "=", value, row.unit.c_str());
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
