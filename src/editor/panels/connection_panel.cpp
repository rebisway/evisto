// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of connection widgets.

#include "devices/net/database.h"
#include "devices/module_install.h"
#include "common/secret.h"
#include "editor/panels/connection_panel.h"
#include "editor/panels/rows.h"
#include "settings/preferences.h"
#include "devices/connection_manager.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "devices/net/midi.h"
#include "devices/net/serial.h"
#include "devices/net/binary.h"
#include "devices/net/hid.h"
#include "devices/net/ble.h"
#include "devices/net/poller.h"
#include "model/widgets/connection.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <GLFW/glfw3.h>

namespace w = imgui_widgets;

namespace ui
{
	void ConnectionPanel::draw(model::ConnectionWidget& c)
	{
		_outputs = c.protocol != model::ConnectionWidget::Protocol::Gamepad;
		link(c);
		if (_outputs)
			safety(c);
	}

	// Read only, and the watch of a silent device
	void ConnectionPanel::safety(model::ConnectionWidget& c)
	{
		ImGui::SeparatorText(TR("PROP_CONNECTION_SAFETY"));
		label_row("PROP_CONNECTION_READ_ONLY");
		if (ImGui::Checkbox("##read_only", &c.read_only)) _host.touch();
		label_row("PROP_CONNECTION_SILENCE");
		if (w::number("##silence", c.silence, 0.1f, 0.0, 86400.0, "%.0f s")) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_SILENCE_TIP"));
		if (_connections.silent(c))
		{
			w::row("");
			ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", TR("CONN_SILENT"));
		}
	}

	void ConnectionPanel::link(model::ConnectionWidget& c)
	{
		label_row("PROP_CONNECTION_PROTOCOL");
		{
			const std::vector<std::string> protocols = { "MQTT", TR("CONNECTION_GAMEPAD"), "MIDI", TR("CONNECTION_SERIAL"), "Modbus TCP", "HTTP (Shelly, Tasmota...)", "UDP", "OSC", "WebSocket", "Modbus RTU", TR("CONNECTION_SERIAL_BINARY"), "HID", "Bluetooth LE", TR("CONNECTION_FILE"), TR("CONNECTION_DATABASE") };
			int p = (int)c.protocol;
			if (w::combo("##protocol", protocols, p))
			{
				// the usual port of the new protocol, when the port was the usual one of the former
				using P = model::ConnectionWidget::Protocol;
				const int usual[] = { 1883, 0, 0, 0, 502, 80, 9000, 9000, 80, 0, 0, 0, 0, 0, 0 };
				const int before = usual[(int)c.protocol];
				c.protocol = (P)p;
				if (usual[p] && (c.port == before || !before))
					c.port = usual[p];
				_host.touch();
			}
		}
		if (c.protocol == model::ConnectionWidget::Protocol::File)
		{
			file(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Database)
		{
			database(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Gamepad)
		{
			gamepad(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Midi)
		{
			midi(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Ble)
		{
			ble(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Hid)
		{
			hid(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::SerialBinary)
		{
			binary(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Serial)
		{
			serial(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Modbus || c.protocol == model::ConnectionWidget::Protocol::Http || c.protocol == model::ConnectionWidget::Protocol::ModbusRtu)
		{
			poller(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Udp || c.protocol == model::ConnectionWidget::Protocol::Osc || c.protocol == model::ConnectionWidget::Protocol::Websocket)
		{
			datagrams(c);
			return;
		}
		// the connections of a presentation start only once allowed, each time it is opened
		if (!_connections.allowed())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections.set_allowed(true);
			ImGui::Separator();
		}
		label_row("PROP_CONNECTION_HOST");
		if (w::input("##host", c.host, "192.168.1.10")) _host.touch();
		label_row("PROP_CONNECTION_PORT");
		double port = c.port;
		if (w::number("##port", port, 0.2f, 1.0, 65535.0, "%.0f"))
			c.port = (int)port, _host.touch();
		label_row("PROP_CONNECTION_TLS");
		if (ImGui::Checkbox("##tls", &c.secure))
		{
			if (c.port == (c.secure ? 1883 : 8883))
				c.port = c.secure ? 8883 : 1883;
			_host.touch();
		}
		ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_TLS_TIP"));
		label_row("PROP_CONNECTION_QOS");
		const std::vector<std::string> qualities = { TR("CONNECTION_QOS_0"), TR("CONNECTION_QOS_1") };
		if (w::combo("##qos", qualities, c.qos) && c.qos >= 0)
			_host.touch();
		label_row("PROP_CONNECTION_ID");
		if (w::input("##client_id", c.client_id, TR("PROP_CONNECTION_ID_HINT"))) _host.touch();

		credentials(c);

		// where it stands
		w::row("");
		const int state = _connections.status(c);
		const std::string error = _connections.error(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 1 ? "CONNECTION_CONNECTING" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_STOPPED");
		if (state == 3 && !error.empty())
			status += " " + error;
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : state == 3 ? ImVec4(0.95f, 0.4f, 0.35f, 1.0f) : ImVec4(0.9f, 0.7f, 0.3f, 1.0f), "%s", status.c_str());
		if (!_connections.last_topic(c).empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", (_connections.last_topic(c) + " : " + _connections.last_payload(c)).c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}

		// the rows: a topic, a direction, a channel
		ImGui::SeparatorText(TR("PROP_CONNECTION_ROWS"));
		const std::vector<std::string> directions = { TR("CONNECTION_RECEIVE"), TR("CONNECTION_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_TOPIC");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##topic", row.topic, row.send ? "zigbee2mqtt/lamp/set" : "zigbee2mqtt/sensor")) _host.touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (_host.channel_rows(row.channel, !row.send)) _host.touch();
			label_row("PROP_CONNECTION_FIELD");
			if (w::input("##field", row.field, row.send ? "state" : "temperature")) _host.touch();
			if (row.send)
			{
				label_row("PROP_CONNECTION_WORDS");
				if (ImGui::Checkbox("##words", &row.words)) _host.touch();
				label_row("PROP_CONNECTION_RETAIN");
				if (ImGui::Checkbox("##retain", &row.retain)) _host.touch();
			}
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_ROW")))
		{
			model::ConnectionWidget::Row row;
			row.channel = _host.new_channel_name("mqtt");
			c.rows.push_back(row);
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}

	// The unit of a row, and the conversion between the range of the device and the range of the channel
	void ConnectionPanel::conversion(model::ConnectionWidget::Row& row)
	{
		label_row("PROP_CONNECTION_ROW_UNIT");
		if (w::input("##unit", row.unit, "")) _host.touch();
		label_row("PROP_CONNECTION_CONVERT");
		if (ImGui::Checkbox("##scaled", &row.scaled)) _host.touch();
		if (_outputs)
		{
			label_row("PROP_CONNECTION_SAFE");
			if (ImGui::Checkbox("##has_safe", &row.has_safe)) _host.touch();
			ImGui::SetItemTooltip("%s", TR(row.send ? "PROP_CONNECTION_SAFE_SEND_TIP" : "PROP_CONNECTION_SAFE_RECEIVE_TIP"));
			if (row.has_safe)
			{
				ImGui::SameLine();
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::InputDouble("##safe", &row.safe, 0.0, 0.0, "%g")) _host.touch();
			}
		}
		if (!row.scaled)
			return;
		label_row("PROP_CONNECTION_DEVICE_RANGE");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::InputScalarN("##device_range", ImGuiDataType_Double, row.device, 2, nullptr, nullptr, "%g")) _host.touch();
		label_row("PROP_CONNECTION_CHANNEL_RANGE");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::InputScalarN("##channel_range", ImGuiDataType_Double, row.range, 2, nullptr, nullptr, "%g")) _host.touch();
	}

	// A joystick or a gamepad of this computer: which one, then a row per input, filled by moving that input
	void ConnectionPanel::gamepad(model::ConnectionWidget& c)
	{
		label_row("PROP_CONNECTION_DEVICE");
		std::vector<std::string> devices;
		for (int i = 0; i < 16; i++)
		{
			const char* name = glfwJoystickPresent(GLFW_JOYSTICK_1 + i) ? glfwGetJoystickName(GLFW_JOYSTICK_1 + i) : nullptr;
			devices.push_back(std::to_string(i + 1) + "  " + (name ? name : TR("CONNECTION_NO_DEVICE")));
		}
		if (w::combo("##device", devices, c.device))
			_host.touch();
		w::row("");
		const bool present = glfwJoystickPresent(GLFW_JOYSTICK_1 + c.device);
		ImGui::TextColored(present ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s",
			TR(present ? (glfwJoystickIsGamepad(GLFW_JOYSTICK_1 + c.device) ? "CONNECTION_GAMEPAD_READY" : "CONNECTION_JOYSTICK_READY") : "CONNECTION_PLUG_DEVICE"));

		ImGui::SeparatorText(TR("PROP_CONNECTION_INPUTS"));
		const std::string moving = ConnectionManager::moving_input(c.device);
		const auto inputs = ConnectionManager::gamepad_inputs(c.device);
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_INPUT");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() * 3.0f - ImGui::GetStyle().ItemSpacing.x * 3.0f);
			if (w::input("##input", row.topic, "left_x")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_INPUT_TIP"));
			ImGui::SameLine();
			if (ImGui::ArrowButton("##input_list", ImGuiDir_Down)) ImGui::OpenPopup("##input_names");
			if (ImGui::BeginPopup("##input_names"))
			{
				for (const std::string& name : inputs)
					if (ImGui::Selectable(name.c_str(), row.topic == name)) row.topic = name, _learn = -1, _host.touch();
				ImGui::EndPopup();
			}
			ImGui::SameLine();
			// learn: the next input moved fills the row
			const bool learning = _learn == i;
			if (learning)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
			if (ImGui::Button("?", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				_learn = learning ? -1 : i;
			if (learning)
				ImGui::PopStyleColor();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_LEARN_TIP"));
			if (learning && !moving.empty())
				row.topic = moving, _learn = -1, _host.touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			if (_host.channel_rows(row.channel, true))
				_host.touch();
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _learn = -1, _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_INPUT")))
		{
			model::ConnectionWidget::Row row;
			row.channel = _host.new_channel_name("pad");
			c.rows.push_back(row);
			_learn = (int)c.rows.size() - 1;
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}

	// MIDI ports of this computer: an input, an output, then a row per message, filled by the next message received
	void ConnectionPanel::midi(model::ConnectionWidget& c)
	{
		auto port_combo = [&](const char* key, const char* id, std::string& name, const std::vector<std::string>& ports) {
			label_row(key);
			std::vector<std::string> items = { TR("CONNECTION_NO_PORT") };
			int current = 0;
			for (const std::string& p : ports)
			{
				items.push_back(p);
				if (p == name)
					current = (int)items.size() - 1;
			}
			if (!name.empty() && current == 0)
				items.push_back(name + "  (" + TR("CONNECTION_ABSENT") + ")"), current = (int)items.size() - 1;
			if (w::combo(id, items, current) && current <= (int)ports.size())
				name = current == 0 ? "" : ports[current - 1], _host.touch();
		};
		port_combo("PROP_CONNECTION_MIDI_IN", "##midi_in", c.midi_in, net::midi::inputs());
		port_combo("PROP_CONNECTION_MIDI_OUT", "##midi_out", c.midi_out, net::midi::outputs());
		if (_host.typed_port_row(TR("MIDI_IN_BUS"), c.midi_in_bus, model::PortType::Midi)) _host.touch();
		if (_host.typed_port_row(TR("MIDI_OUT_BUS"), c.midi_out_bus, model::PortType::Midi)) _host.touch();
		w::row("");
		const int state = _connections.status(c);
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", TR(state == 2 ? "CONNECTION_CONNECTED" : "CONNECTION_MIDI_CHOOSE"));
		const std::string last = _connections.last_topic(c);
		if (!last.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", last.c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}

		ImGui::SeparatorText(TR("PROP_CONNECTION_MESSAGES"));
		const std::vector<std::string> directions = { TR("CONNECTION_MIDI_RECEIVE"), TR("CONNECTION_MIDI_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_MESSAGE");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() * 2.0f - ImGui::GetStyle().ItemSpacing.x * 2.0f);
			if (w::input("##message", row.topic, "cc7")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_MESSAGE_TIP"));
			ImGui::SameLine();
			// learn: the next message received fills the row
			const bool learning = _learn == i;
			if (learning)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
			if (ImGui::Button("?", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				_learn = learning ? -1 : i, _midi_learn_from = last;
			if (learning)
				ImGui::PopStyleColor();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_MIDI_LEARN_TIP"));
			if (learning && !last.empty() && last != _midi_learn_from)
				row.topic = last, _learn = -1, _host.touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (_host.channel_rows(row.channel, !row.send))
				_host.touch();
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _learn = -1, _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_MESSAGE")))
		{
			model::ConnectionWidget::Row row;
			row.channel = _host.new_channel_name("midi");
			c.rows.push_back(row);
			_learn = (int)c.rows.size() - 1, _midi_learn_from = last;
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}

	// The user and password of host:port, kept in the preferences of this computer, never in the presentation
	void ConnectionPanel::credentials(const model::ConnectionWidget& c)
	{
		auto& broker = _prefs.brokers[c.broker()];
		label_row("PROP_CONNECTION_USER");
		if (w::input("##user", broker.user, ""))
			_host.save_preferences();
		label_row("PROP_CONNECTION_PASSWORD");
		ImGui::SetNextItemWidth(-FLT_MIN);
		char password[256];
		std::snprintf(password, sizeof(password), "%s", broker.password.c_str());
		if (ImGui::InputText("##password", password, sizeof(password), ImGuiInputTextFlags_Password))
			broker.password = password, _host.save_preferences();
	}

	void ConnectionPanel::port_and_speed(model::ConnectionWidget& c)
	{
		label_row("PROP_CONNECTION_SERIAL_PORT");
		{
			const auto ports = net::SerialPort::ports();
			std::vector<std::string> items = { TR("CONNECTION_NO_PORT") };
			int current = 0;
			for (const std::string& p : ports)
			{
				items.push_back(p);
				if (p == c.serial_port)
					current = (int)items.size() - 1;
			}
			if (!c.serial_port.empty() && current == 0)
				items.push_back(c.serial_port + "  (" + TR("CONNECTION_ABSENT") + ")"), current = (int)items.size() - 1;
			if (w::combo("##serial_port", items, current) && current <= (int)ports.size())
				c.serial_port = current == 0 ? "" : ports[current - 1], _host.touch();
		}
		label_row("PROP_CONNECTION_BAUD");
		{
			static const int speeds[] = { 9600, 19200, 38400, 57600, 115200, 230400 };
			std::vector<std::string> items;
			int current = 4;
			for (int i = 0; i < (int)std::size(speeds); i++)
			{
				items.push_back(std::to_string(speeds[i]));
				if (speeds[i] == c.baud)
					current = i;
			}
			if (w::combo("##baud", items, current))
				c.baud = speeds[current], _host.touch();
		}
	}

	// Binary frames on a serial port: how they are cut, then a row per field or per message
	void ConnectionPanel::binary(model::ConnectionWidget& c)
	{
		port_and_speed(c);
		label_row("PROP_CONNECTION_PARITY");
		if (ImGui::Checkbox("##even", &c.even_parity)) _host.touch();
		label_row("PROP_CONNECTION_HEADER");
		if (w::input("##header", c.frame_header, "AA 55")) _host.touch();
		std::string bytes;
		if (!net::binary::parse_hex(c.frame_header, bytes))
		{
			w::row("");
			ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", TR("CONNECTION_BAD_BYTES"));
		}
		label_row("PROP_CONNECTION_LENGTH");
		double length = c.frame_length;
		if (w::number("##length", length, 0.1f, 1.0, 1024.0, "%.0f"))
			c.frame_length = (int)length, _host.touch();
		label_row("PROP_CONNECTION_CHECK");
		const std::vector<std::string> checks = { TR("CONNECTION_CHECK_NONE"), "Sum (8 bits)", "XOR (8 bits)", "CRC-16 (Modbus)" };
		if (w::combo("##check", checks, c.frame_check)) _host.touch();

		w::row("");
		const int state = _connections.status(c);
		const std::string error = _connections.error(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_SERIAL_CHOOSE");
		if (state == 3 && !error.empty())
			status += " " + error;
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", status.c_str());
		const std::string last = _connections.last_topic(c);
		if (!last.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", last.c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}

		byte_rows(c, bytes.size(), "PROP_CONNECTION_FRAME_MESSAGE_TIP", "binary");
	}

	void ConnectionPanel::byte_rows(model::ConnectionWidget& c, size_t start, const char* send_tip, const char* name)
	{
		ImGui::SeparatorText(TR("PROP_CONNECTION_VALUES"));
		const std::vector<std::string> directions = { TR("CONNECTION_VALUE_RECEIVE"), TR("CONNECTION_MESSAGE_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row(row.send ? "PROP_CONNECTION_FRAME_MESSAGE" : "PROP_CONNECTION_FRAME_FIELD");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##field", row.topic, row.send ? "AA 55 01 {u8}" : "2:u16")) _host.touch();
			ImGui::SetItemTooltip("%s", TR(row.send ? send_tip : "PROP_CONNECTION_FRAME_FIELD_TIP"));
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (_host.channel_rows(row.channel, !row.send))
				_host.touch();
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.topic = std::to_string(start) + ":u8";
			row.channel = _host.new_channel_name(name);
			c.rows.push_back(row);
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}

	// A HID device: which one, then a row per field of its reports or per report sent
	void ConnectionPanel::hid(model::ConnectionWidget& c)
	{
		if (!_connections.allowed())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections.set_allowed(true);
			ImGui::Separator();
		}
		label_row("PROP_CONNECTION_HID_DEVICE");
		{
			// listed again every 2 s only: each listing opens the devices
			static std::vector<net::Hid::Device> devices;
			static double listed = -10.0;
			if (ImGui::GetTime() - listed > 2.0)
				devices = net::Hid::devices(), listed = ImGui::GetTime();
			std::vector<std::string> items = { TR("CONNECTION_NO_HID") };
			int current = 0;
			for (const auto& d : devices)
			{
				items.push_back((d.name.empty() ? std::string() : d.name + "  ") + d.id);
				if (d.id == c.hid_device)
					current = (int)items.size() - 1;
			}
			if (!c.hid_device.empty() && current == 0)
				items.push_back(c.hid_device + "  (" + TR("CONNECTION_ABSENT") + ")"), current = (int)items.size() - 1;
			if (w::combo("##hid_device", items, current) && current <= (int)devices.size())
				c.hid_device = current == 0 ? "" : devices[current - 1].id, _host.touch();
		}
		w::row("");
		const int state = _connections.status(c);
		const std::string error = _connections.error(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_HID_CHOOSE");
		if (state == 3 && !error.empty())
			status += " " + error;
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", status.c_str());
		const std::string last = _connections.last_topic(c);
		if (!last.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", last.c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}
		byte_rows(c, 1, "PROP_CONNECTION_REPORT_TIP", "hid");
	}

	// A paired Bluetooth LE device: which one, then a row per characteristic
	void ConnectionPanel::ble(model::ConnectionWidget& c)
	{
		if (!_connections.allowed())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections.set_allowed(true);
			ImGui::Separator();
		}
		label_row("PROP_CONNECTION_HID_DEVICE");
		{
			static std::vector<net::Ble::Device> devices;
			static double listed = -10.0;
			if (ImGui::GetTime() - listed > 2.0)
				devices = net::Ble::devices(), listed = ImGui::GetTime();
			std::vector<std::string> items = { TR("CONNECTION_NO_BLE") };
			int current = 0;
			for (const auto& d : devices)
			{
				items.push_back((d.name.empty() ? std::string() : d.name + "  ") + d.id);
				if (d.id == c.ble_device)
					current = (int)items.size() - 1;
			}
			if (!c.ble_device.empty() && current == 0)
				items.push_back(c.ble_device + "  (" + TR("CONNECTION_ABSENT") + ")"), current = (int)items.size() - 1;
			if (w::combo("##ble_device", items, current) && current <= (int)devices.size())
				c.ble_device = current == 0 ? "" : devices[current - 1].id, _host.touch();
		}
		label_row("PROP_CONNECTION_PERIOD");
		if (w::number("##period", c.period, 0.02f, 0.1, 3600.0, "%.1f s")) _host.touch();

		w::row("");
		const int state = _connections.status(c);
		const std::string error = _connections.error(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 1 ? "CONNECTION_CONNECTING" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_STOPPED");
		if (state == 3 && !error.empty())
			status += " " + error;
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : state == 3 ? ImVec4(0.95f, 0.4f, 0.35f, 1.0f) : ImVec4(0.9f, 0.7f, 0.3f, 1.0f), "%s", status.c_str());
		if (c.ble_device.empty())
		{
			w::row("");
			ImGui::TextWrapped("%s", TR("CONNECTION_BLE_CHOOSE"));
		}
		const std::string last = _connections.last_topic(c);
		if (!last.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", last.c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}

		ImGui::SeparatorText(TR("PROP_CONNECTION_VALUES"));
		const std::vector<std::string> directions = { TR("CONNECTION_VALUE_RECEIVE"), TR("CONNECTION_MESSAGE_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_CHARACTERISTIC");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##characteristic", row.topic, row.send ? "ff01 {u8}" : "2a19")) _host.touch();
			ImGui::SetItemTooltip("%s", TR(row.send ? "PROP_CONNECTION_BLE_SEND_TIP" : "PROP_CONNECTION_BLE_RECEIVE_TIP"));
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (_host.channel_rows(row.channel, !row.send))
				_host.touch();
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.channel = _host.new_channel_name("ble");
			c.rows.push_back(row);
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}

	// A database of the folder of the presentation: its module, then a query per value
	// A server: its data are saved only sealed, so the passphrase comes first
	void ConnectionPanel::database_server(model::ConnectionWidget& c)
	{
		static char phrase[128] = "", again[128] = "";
		const auto masked = [](const char* id, char* text, size_t size) {
			ImGui::SetNextItemWidth(-1.0f);
			return ImGui::InputText(id, text, size, ImGuiInputTextFlags_Password);
		};
		if (c.locked || !secret::has_passphrase())
		{
			label_row("PROP_PASSPHRASE");
			masked("##phrase", phrase, sizeof(phrase));
			// typed twice when it seals for the first time: a slip would lose the data
			const bool first = c.secret.empty();
			if (first)
			{
				label_row("PROP_PASSPHRASE_AGAIN");
				masked("##again", again, sizeof(again));
			}
			w::row("");
			ImGui::BeginDisabled(!phrase[0] || (first && std::string(phrase) != again));
			if (ImGui::Button(TR("BTN_UNLOCK")))
			{
				secret::set_passphrase(phrase);
				if (!first && !c.unlock())
					secret::forget();
				phrase[0] = again[0] = 0;
			}
			ImGui::EndDisabled();
			if (!first)
			{
				w::row("");
				ImGui::TextWrapped("%s", TR("CONNECTION_LOCKED"));
			}
			return;
		}
		bool changed = false;
		label_row("PROP_CONNECTION_SERVER");
		changed |= w::input("##host", c.host, "localhost");
		label_row("PROP_CONNECTION_PORT");
		ImGui::SetNextItemWidth(-1.0f);
		changed |= ImGui::InputInt("##port", &c.port, 0);
		label_row("PROP_CONNECTION_BASE");
		changed |= w::input("##base", c.file, "data");
		label_row("PROP_CONNECTION_USER");
		changed |= w::input("##user", c.db_user, "");
		label_row("PROP_CONNECTION_PASSWORD");
		char password[128];
		snprintf(password, sizeof(password), "%s", c.db_password.c_str());
		if (masked("##password", password, sizeof(password)))
			c.db_password = password, changed = true;
		if (changed || c.secret.empty())
		{
			c.seal();
			_host.touch();
		}
	}

	void ConnectionPanel::database(model::ConnectionWidget& c)
	{
		if (!_connections.allowed())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections.set_allowed(true);
		}
		label_row("PROP_CONNECTION_DRIVER");
		const std::vector<std::string> present = net::Database::drivers();
		std::vector<std::string> drivers = present;
		if (std::find(drivers.begin(), drivers.end(), c.driver) == drivers.end())
			drivers.push_back(c.driver);
		int driver = (int)(std::find(drivers.begin(), drivers.end(), c.driver) - drivers.begin());
		if (w::combo("##driver", drivers, driver) && driver >= 0 && driver < (int)drivers.size())
		{
			c.driver = drivers[driver];
			c.secret.clear(), c.locked = false;
			// the usual port of the server, unless one was typed
			if (c.port == 1883 || c.port == 5432 || c.port == 1433)
				c.port = c.driver == "sqlserver" ? 1433 : 5432;
			_host.touch();
		}
		// downloaded from evisto-modules, on request only: the list, then a module of it
		w::row("");
		if (modules::downloading())
			ImGui::TextUnformatted(TR("MODULE_DOWNLOADING"));
		else
		{
			if (std::find(present.begin(), present.end(), c.driver) == present.end() && ImGui::Button(TR("BTN_INSTALL_MODULE")))
				modules::download(c.driver);
			if (ImGui::Button(TR("BTN_LIST_MODULES")))
				modules::list();
			for (const modules::Entry& e : modules::catalog())
			{
				w::row("");
				ImGui::PushID(e.name.c_str());
				if (ImGui::Button((std::string(TR("BTN_INSTALL_MODULE")) + " " + e.name + " " + e.version).c_str()))
					c.driver = e.name, modules::download(e.name), _host.touch();
				ImGui::PopID();
			}
		}
		if (const std::string error = modules::download_error(); !error.empty())
		{
			w::row("");
			ImGui::TextWrapped("%s", error.c_str());
		}
		if (!c.server())
		{
			label_row("PROP_CONNECTION_BASE");
			if (w::input("##base", c.file, "assets/data.db")) _host.touch();
		}
		else
			database_server(c);
		label_row("PROP_CONNECTION_PERIOD");
		if (w::number("##period", c.period, 0.05f, 0.1, 3600.0, "%.1f s")) _host.touch();
		w::row("");
		const int state = _connections.status(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 1 ? "CONNECTION_CONNECTING" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_STOPPED");
		if (state == 3)
			status += " " + _connections.error(c);
		ImGui::PushStyleColor(ImGuiCol_Text, state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : state == 3 ? ImVec4(0.95f, 0.4f, 0.35f, 1.0f) : ImVec4(0.9f, 0.7f, 0.3f, 1.0f));
		ImGui::TextWrapped("%s", status.c_str());
		ImGui::PopStyleColor();

		// the base as it is: a click on a table or a column adds the row which reads it
		if (const auto tables = _connections.schema(c); !tables.empty())
		{
			ImGui::SeparatorText(TR("PROP_CONNECTION_TABLES"));
			const auto add = [&](const std::string& sql, const std::string& column, const std::string& name) {
				model::ConnectionWidget::Row row;
				row.topic = sql, row.field = column;
				row.channel = _host.new_channel_name(name);
				c.rows.push_back(row);
				_host.touch();
			};
			// names which SQL would not take bare are quoted
			const auto quoted = [](const std::string& name) {
				const bool bare = name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.") == std::string::npos;
				return bare ? name : "\"" + name + "\"";
			};
			for (const auto& [table, columns] : tables)
			{
				if (!ImGui::TreeNode(table.c_str()))
					continue;
				if (ImGui::SmallButton(TR("BTN_DATABASE_ALL_ROWS")))
					add("SELECT * FROM " + quoted(table), "*", table);
				for (const std::string& column : columns)
					if (ImGui::Selectable(column.c_str()))
						add("SELECT " + quoted(column) + " FROM " + quoted(table), column, column);
				ImGui::TreePop();
			}
		}

		ImGui::SeparatorText(TR("PROP_CONNECTION_VALUES"));
		const std::vector<std::string> directions = { TR("CONNECTION_DATABASE_READ"), TR("CONNECTION_DATABASE_RUN") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_QUERY");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##query", row.topic, row.send ? "UPDATE machine SET speed = {value}" : "SELECT speed FROM machine")) _host.touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (!row.send)
			{
				label_row("PROP_CONNECTION_COLUMN");
				if (w::input("##column", row.field, "speed")) _host.touch();
			}
			if (_host.channel_rows(row.channel, !row.send)) _host.touch();
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.channel = _host.new_channel_name("db");
			c.rows.push_back(row);
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}

	// A serial port of this computer: which one and its speed, then a row per value of its lines
	void ConnectionPanel::serial(model::ConnectionWidget& c)
	{
		port_and_speed(c);
		w::row("");
		const int state = _connections.status(c);
		const std::string error = _connections.error(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_SERIAL_CHOOSE");
		if (state == 3 && !error.empty())
			status += " " + error;
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", status.c_str());
		const std::string last = _connections.last_topic(c);
		if (!last.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", last.c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}

		ImGui::SeparatorText(TR("PROP_CONNECTION_VALUES"));
		const std::vector<std::string> directions = { TR("CONNECTION_VALUE_RECEIVE"), TR("CONNECTION_VALUE_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_NAME");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##name", row.topic, "temperature")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_SERIAL_NAME_TIP"));
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (_host.channel_rows(row.channel, !row.send))
				_host.touch();
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		// the names of the last line, each one a row away
		std::vector<std::string> names;
		for (const auto& [name, v] : ConnectionManager::serial_values(last))
			if (std::none_of(c.rows.begin(), c.rows.end(), [&](const auto& r) { return r.topic == name; }))
				names.push_back(name);
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.topic = names.empty() ? "" : names[0];
			row.channel = _host.new_channel_name(names.empty() ? "serial" : names[0] + "_");
			c.rows.push_back(row);
			_host.touch();
		}
		ImGui::SetItemTooltip("%s", TR("BTN_CONNECTION_ADD_VALUE_TIP"));
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}

	// Modbus TCP or HTTP: the device, how often it is asked, then a row per point or per value of its page
	void ConnectionPanel::poller(model::ConnectionWidget& c)
	{
		const bool rtu = c.protocol == model::ConnectionWidget::Protocol::ModbusRtu;
		const bool modbus = rtu || c.protocol == model::ConnectionWidget::Protocol::Modbus;
		if (!rtu && !_connections.allowed())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections.set_allowed(true);
			ImGui::Separator();
		}
		if (rtu)
		{
			port_and_speed(c);
			label_row("PROP_CONNECTION_PARITY");
			if (ImGui::Checkbox("##even", &c.even_parity)) _host.touch();
		}
		else
		{
			label_row("PROP_CONNECTION_DEVICE_HOST");
			if (w::input("##host", c.host, "192.168.1.20")) _host.touch();
			label_row("PROP_CONNECTION_PORT");
			double port = c.port;
			if (w::number("##port", port, 0.2f, 1.0, 65535.0, "%.0f"))
				c.port = (int)port, _host.touch();
			if (!modbus)
			{
				label_row("PROP_CONNECTION_TLS");
				if (ImGui::Checkbox("##tls", &c.secure))
				{
					if (c.port == (c.secure ? 80 : 443))
						c.port = c.secure ? 443 : 80;
					_host.touch();
				}
				ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_TLS_TIP"));
			}
		}
		if (modbus)
		{
			label_row("PROP_CONNECTION_UNIT");
			double unit = c.unit;
			if (w::number("##unit", unit, 0.1f, 0.0, 255.0, "%.0f"))
				c.unit = (int)unit, _host.touch();
		}
		else
		{
			label_row("PROP_CONNECTION_PATH");
			if (w::input("##path", c.path, "/rpc/Switch.GetStatus?id=0")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_PATH_TIP"));
			credentials(c);
		}
		label_row("PROP_CONNECTION_PERIOD");
		if (w::number("##period", c.period, 0.02f, 0.1, 3600.0, "%.1f s")) _host.touch();

		w::row("");
		const int state = _connections.status(c);
		const std::string error = _connections.error(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 1 ? "CONNECTION_CONNECTING" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_STOPPED");
		if (!error.empty() && state != 1)
			status += "  " + error;
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : state == 3 ? ImVec4(0.95f, 0.4f, 0.35f, 1.0f) : ImVec4(0.9f, 0.7f, 0.3f, 1.0f), "%s", status.c_str());
		if (!modbus && !_connections.last_topic(c).empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", _connections.last_topic(c).c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}

		ImGui::SeparatorText(TR("PROP_CONNECTION_VALUES"));
		const std::vector<std::string> directions = { TR("CONNECTION_VALUE_RECEIVE"), TR(modbus ? "CONNECTION_MODBUS_SEND" : "CONNECTION_HTTP_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row(modbus ? "PROP_CONNECTION_POINT" : row.send ? "PROP_CONNECTION_PATH" : "PROP_CONNECTION_FIELD");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##topic", row.topic, modbus ? "hr100" : row.send ? "/relay/0?turn={on}" : "apower")) _host.touch();
			ImGui::SetItemTooltip("%s", TR(modbus ? "PROP_CONNECTION_POINT_TIP" : row.send ? "PROP_CONNECTION_HTTP_SEND_TIP" : "PROP_CONNECTION_HTTP_FIELD_TIP"));
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (_host.channel_rows(row.channel, !row.send))
				_host.touch();
			if (modbus && !row.topic.empty())
			{
				net::Poller::Point point;
				if (!net::Poller::parse_point(row.topic, point) || (row.send && point.function != 1 && point.function != 3))
				{
					w::row("");
					ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", TR(row.send ? "CONNECTION_MODBUS_NOT_WRITABLE" : "CONNECTION_MODBUS_BAD_POINT"));
				}
			}
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.topic = modbus ? "hr" + std::to_string(c.rows.size()) : "";
			row.channel = _host.new_channel_name(modbus ? "modbus" : "http");
			c.rows.push_back(row);
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}
	// UDP, OSC or WebSocket: the addresses, then a row per value or per address
	void ConnectionPanel::file(model::ConnectionWidget& c)
	{
		using Mode = model::ConnectionWidget::FileMode;
		label_row("PROP_FILE_MODE");
		const std::vector<std::string> modes = { TR("FILE_TEXT"), TR("FILE_LOG"), "JSON" };
		int mode = (int)c.file_mode;
		if (w::combo("##file_mode", modes, mode))
			c.file_mode = (Mode)mode, _host.touch();
		label_row("PROP_FILE");
		if (w::input("##file", c.file, c.file_mode == Mode::Log ? "journal.log" : c.file_mode == Mode::Json ? "data.json" : "notes.txt")) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_FILE_TIP"));
		if (c.file_mode == Mode::Log && _host.channel_rows(c.trigger, false, "PROP_FILE_TRIGGER", { Expected::Switch }))
			_host.touch();
		if (!c.file.empty() && std::any_of(c.rows.begin(), c.rows.end(), [](const auto& r) { return r.send; }))
		{
			w::row("");
			bool allowed = _host.file_write_allowed(c.file);
			if (ImGui::Checkbox(TR("FILE_ALLOW"), &allowed))
				_host.allow_file_write(c.file, allowed);
		}

		ImGui::SeparatorText(TR("PROP_CONNECTION_VALUES"));
		const std::vector<std::string> directions = { TR("CONNECTION_VALUE_RECEIVE"), TR("CONNECTION_VALUE_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_DIRECTION");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			if (c.file_mode == Mode::Json)
			{
				label_row("PROP_FILE_KEY");
				if (w::input("##key", row.topic, "limits.max")) _host.touch();
			}
			if (_host.channel_rows(row.channel, !row.send)) _host.touch();
			ImGui::Separator();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.send = c.file_mode == Mode::Log;
			row.channel = _host.new_channel_name("file");
			c.rows.push_back(row);
			_host.touch();
		}
	}

	void ConnectionPanel::datagrams(model::ConnectionWidget& c)
	{
		const bool osc = c.protocol == model::ConnectionWidget::Protocol::Osc;
		const bool socket = c.protocol == model::ConnectionWidget::Protocol::Websocket;
		if (!_connections.allowed())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections.set_allowed(true);
			ImGui::Separator();
		}
		if (!socket)
		{
			label_row("PROP_CONNECTION_LISTEN");
			double listen = c.listen;
			if (w::number("##listen", listen, 0.2f, 0.0, 65535.0, "%.0f"))
				c.listen = (int)listen, _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_LISTEN_TIP"));
		}
		label_row("PROP_CONNECTION_DEVICE_HOST");
		if (w::input("##host", c.host, "192.168.1.30")) _host.touch();
		label_row("PROP_CONNECTION_PORT");
		double port = c.port;
		if (w::number("##port", port, 0.2f, 1.0, 65535.0, "%.0f"))
			c.port = (int)port, _host.touch();
		if (socket)
		{
			label_row("PROP_CONNECTION_PATH");
			if (w::input("##path", c.path, "/ws")) _host.touch();
		}

		w::row("");
		const int state = _connections.status(c);
		const std::string error = _connections.error(c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 1 ? "CONNECTION_CONNECTING" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_STOPPED");
		if (state == 3 && !error.empty())
			status += "  " + error;
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : state == 3 ? ImVec4(0.95f, 0.4f, 0.35f, 1.0f) : ImVec4(0.9f, 0.7f, 0.3f, 1.0f), "%s", status.c_str());
		const std::string last = _connections.last_topic(c);
		if (!last.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", last.c_str());
			ImGui::SetItemTooltip("%s", TR("CONNECTION_LAST_TIP"));
		}

		ImGui::SeparatorText(TR("PROP_CONNECTION_VALUES"));
		const std::vector<std::string> directions = { TR("CONNECTION_VALUE_RECEIVE"), TR(osc || socket ? "CONNECTION_MESSAGE_SEND" : "CONNECTION_VALUE_SEND") };
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row(osc ? "PROP_CONNECTION_ADDRESS" : "PROP_CONNECTION_NAME");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##name", row.topic, osc ? "/1/fader1" : "temperature")) _host.touch();
			ImGui::SetItemTooltip("%s", TR(osc ? "PROP_CONNECTION_ADDRESS_TIP" : socket ? "PROP_CONNECTION_SOCKET_NAME_TIP" : "PROP_CONNECTION_SERIAL_NAME_TIP"));
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, _host.touch();
			if (_host.channel_rows(row.channel, !row.send))
				_host.touch();
			conversion(row);
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _host.touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			// the first name of the last message that has no row yet
			std::vector<std::string> names;
			if (osc && !last.empty())
				names.push_back(last);
			else
				for (const auto& [name, v] : ConnectionManager::serial_values(last))
					names.push_back(name);
			model::ConnectionWidget::Row row;
			for (const std::string& name : names)
				if (std::none_of(c.rows.begin(), c.rows.end(), [&](const auto& r) { return r.topic == name; }))
				{
					row.topic = name;
					break;
				}
			row.channel = _host.new_channel_name(osc ? "osc" : socket ? "socket" : "udp");
			c.rows.push_back(row);
			_host.touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) _host.touch();
	}
}
