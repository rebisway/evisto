// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Inspector of the channels: their value, their declaration, the widgets which write and read them and what looks wrong.

#include "app/app.h"
#include "app/runtime/channel_manager.h"
#include "common/i18n.h"
#include "common/json.h"
#include "core/load.h"
#include "model/fields.h"
#include <algorithm>
#include <cstdio>

namespace ui
{
	namespace
	{
		std::string shown(const core::Value& value)
		{
			char text[32];
			if (const bool* b = std::get_if<bool>(&value))
				return *b ? "true" : "false";
			if (const double* d = std::get_if<double>(&value))
			{
				std::snprintf(text, sizeof text, "%.6g", *d);
				return text;
			}
			if (const std::string* s = std::get_if<std::string>(&value))
				return s->substr(0, std::min(s->find('\n'), size_t(80)));
			if (const core::Level* level = std::get_if<core::Level>(&value))
				return *level == core::Level::HighZ ? "Z" : "X";
			if (const std::vector<double>* v = std::get_if<std::vector<double>>(&value))
			{
				std::string list = "[" + std::to_string(v->size()) + "]";
				for (size_t i = 0; i < v->size() && i < 6; i++)
				{
					std::snprintf(text, sizeof text, " %.4g", (*v)[i]);
					list += text;
				}
				return list;
			}
			return "";
		}

		const char* type_key(const core::Value& value, core::ChannelInfo::Type declared)
		{
			using T = core::ChannelInfo::Type;
			if (declared == T::Switch || (declared == T::Any && std::holds_alternative<bool>(value)))
				return "CHANNELS_SWITCH";
			if (declared == T::Number || (declared == T::Any && std::holds_alternative<double>(value)))
				return "CHANNELS_NUMBER";
			if (declared == T::Text || (declared == T::Any && std::holds_alternative<std::string>(value)))
				return "CHANNELS_TEXT";
			if (std::holds_alternative<std::vector<double>>(value))
				return "CHANNELS_VECTOR";
			return nullptr;
		}
	}

	// Ports of the widgets and declarations of the core, read again twice a second
	void App::refresh_channel_rows()
	{
		const double now = ImGui::GetTime();
		if (now - _channels_checked < 0.5)
			return;
		_channels_checked = now;

		json::Value slides = json::Value::array();
		for (const auto& slide : _presentation.slides)
		{
			json::Value widgets = json::Value::array();
			for (const auto& widget : slide.widgets)
				widgets.add(widget->to_json());
			slides.add(json::Value::object().set("widgets", std::move(widgets)));
		}
		std::string source = json::dump(json::Value::object().set("slides", std::move(slides)), false);
		if (source != _channels_source)
		{
			_channels_source = std::move(source);
			core::Loaded loaded;
			core::load(_channels_source, loaded);
			_channel_infos = std::move(loaded.channels);
		}

		std::map<std::string, ChannelRow> rows;
		for (const ChannelPort& port : channel_ports())
		{
			if (port.name.empty() || model::Fields::constant(port.name))
				continue;
			ChannelRow& row = rows[port.name];
			row.port = port.type;
			auto& list = port.output ? row.writers : row.readers;
			const auto& widget = *_presentation.slides[port.slide].widgets[port.widget];
			const std::string label = std::to_string(port.slide + 1) + " \xC2\xB7 " + widget_label(widget);
			if (list.find(label) != std::string::npos)
				continue;
			list += list.empty() ? label : ", " + label;
			if (row.slide < 0 || port.output)
				row.slide = port.slide, row.widget = port.widget;
		}
		// the channels written without a port: scripts, programs, the application
		for (const auto& [name, value] : _channels->store().snapshot()->values)
			if (!name.empty() && name.front() != '@' && !std::holds_alternative<std::monostate>(value))
				rows[name];
		_channel_rows.assign(rows.begin(), rows.end());
	}

	void App::channels_contents(bool docked)
	{
		refresh_channel_rows();
		_channels_filter.Draw(TR("LOG_FILTER"), ImGui::GetFontSize() * 16.0f);
		ImGui::SameLine();
		ImGui::Checkbox(TR("CHANNELS_PROBLEMS"), &_channels_problems);
		panel_buttons(docked, _prefs.channels_docked, _show_channels);
		ImGui::Separator();

		if (!ImGui::BeginTable("##channels", 7, ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV))
			return;
		ImGui::TableSetupScrollFreeze(0, 1);
		static constexpr const char* headers[] = { "CHANNELS_NAME", "CHANNELS_VALUE", "CHANNELS_TYPE", "CHANNELS_UNIT", "CHANNELS_WRITERS", "CHANNELS_READERS", "CHANNELS_STATE" };
		static constexpr float widths[] = { 1.2f, 1.0f, 0.7f, 0.4f, 1.6f, 1.6f, 1.0f };
		for (int i = 0; i < 7; i++)
			ImGui::TableSetupColumn(TR(headers[i]), ImGuiTableColumnFlags_WidthStretch, widths[i]);
		ImGui::TableHeadersRow();

		const auto snapshot = _channels->store().snapshot();
		for (const auto& [name, row] : _channel_rows)
		{
			const core::Value value = snapshot->get(name);
			const auto found = _channel_infos.find(name);
			const core::ChannelInfo info = found == _channel_infos.end() ? core::ChannelInfo() : found->second;
			core::Trace trace;
			const bool written = _channels->store().trace(name, trace);
			const bool control = row.port == model::PortType::Control;

			std::string state;
			bool problem = true;
			if (control && !info.fits(value))
				state = TR("CHANNELS_BAD_TYPE");
			else if (control && row.writers.empty() && !written)
				state = TR("CHANNELS_NO_SOURCE");
			else if (written && trace.conflicts)
				state = std::string(TR("CHANNELS_CONFLICTS")) + " " + std::to_string(trace.conflicts);
			else
			{
				problem = false;
				if (row.readers.empty())
					state = TR("CHANNELS_UNUSED");
			}
			std::string writers = row.writers;
			if (written && row.writers.empty())
				writers = trace.author;
			if ((_channels_problems && !problem)
				|| !_channels_filter.PassFilter((name + " " + writers + " " + row.readers).c_str()))
				continue;

			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			// a double click shows the widget which writes the channel, else one which reads it
			ImGui::PushID(name.c_str());
			if (ImGui::Selectable(name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)
				&& ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && row.slide >= 0)
				go_to(row.slide, row.widget);
			ImGui::PopID();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(shown(value).c_str());
			ImGui::TableNextColumn();
			const char* type = row.port == model::PortType::Audio ? "CHANNELS_AUDIO" : row.port == model::PortType::Midi ? "CHANNELS_MIDI" : type_key(value, info.type);
			ImGui::TextUnformatted(type ? TR(type) : "");
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(info.unit.c_str());
			for (const std::string* text : { static_cast<const std::string*>(&writers), &row.readers })
			{
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(text->c_str());
				if (!text->empty() && ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", text->c_str());
			}
			ImGui::TableNextColumn();
			if (problem)
				ImGui::TextColored(_prefs.light() ? ImVec4(0.65f, 0.42f, 0.0f, 1.0f) : ImVec4(0.95f, 0.75f, 0.35f, 1.0f), "%s", state.c_str());
			else
				ImGui::TextDisabled("%s", state.c_str());
		}
		ImGui::EndTable();
	}
}
