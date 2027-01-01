// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Connection widgets: an MQTT client for each one, started once the user has allowed the connections of the presentation.
// The rows that receive write their channel from the messages of their topic; the rows that send publish their channel
// each time it changes. The values received are never saved.

#include "data/live.h"
#include "data/table.h"
#include "imgui_app_platform.h"
#include "devices/connection_link.h"
#include "settings/preferences.h"
#include "model/presentation.h"
#include "imgui.h"
#include <map>
#include <cstdio>
#include <utility>
#include "devices/connection_manager.h"
#include "devices/net/mqtt_client.h"
#include "devices/net/midi.h"
#include "devices/net/serial.h"
#include "devices/net/poller.h"
#include "devices/net/udp.h"
#include "devices/net/websocket.h"
#include "devices/net/binary.h"
#include "devices/net/hid.h"
#include "devices/net/ble.h"
#include "devices/net/database.h"
#include "devices/module_install.h"
#include "script/pyscript.h"
#include <algorithm>
#include "common/portable.h"
#include "model/widgets/connection.h"
#include <cfloat>
#include <charconv>
#include <fstream>
#include <tuple>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <random>
#include <set>
#include <GLFW/glfw3.h>

namespace ui
{
	namespace
	{
		// The number in a message: a figure, ON/OFF and the like, or the value at `field` in a JSON object
		bool read_payload(const std::string& payload, const std::string& field, double& out)
		{
			std::string text = payload;
			if (!field.empty())
			{
				json::Value root;
				if (!json::parse(payload, root))
					return false;
				const json::Value* v = &root;
				size_t p = 0;
				while (v && p <= field.size())
				{
					const size_t dot = std::min(field.find('.', p), field.size());
					const std::string name = field.substr(p, dot - p);
					p = dot + 1;
					const json::Value* next = nullptr;
					for (const auto& m : v->members)
						if (m.first == name)
							next = &m.second;
					v = next;
				}
				if (!v)
					return false;
				if (v->type == json::Value::Number)
					return out = v->number, true;
				if (v->type == json::Value::Bool)
					return out = v->boolean ? 1.0 : 0.0, true;
				if (v->type != json::Value::String)
					return false;
				text = v->string;
			}
			// trimmed, then the words of the switches
			const size_t a = text.find_first_not_of(" \t\r\n\""), b = text.find_last_not_of(" \t\r\n\"");
			if (a == std::string::npos)
				return false;
			text = text.substr(a, b - a + 1);
			std::string lower = text;
			std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			for (const char* on : { "on", "true", "open", "yes", "high" })
				if (lower == on)
					return out = 1.0, true;
			for (const char* off : { "off", "false", "closed", "close", "no", "low" })
				if (lower == off)
					return out = 0.0, true;
			char* end = nullptr;
			const double d = std::strtod(text.c_str(), &end);
			if (end == text.c_str() || !std::isfinite(d))
				return false;
			return out = d, true;
		}

		// {value} in the text takes the value; {on} takes on or off
		std::string fill_value(std::string text, double v)
		{
			char figure[48];
			std::snprintf(figure, sizeof(figure), "%.10g", v);
			for (const auto& [key, word] : { std::pair<std::string, std::string>{ "{value}", figure }, { "{on}", v != 0.0 ? "on" : "off" } })
				for (size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + word.size()))
					text.replace(at, key.size(), word);
			return text;
		}

		// What an MQTT row publishes for a value
		std::string mqtt_payload(const model::ConnectionWidget::Row& row, double value)
		{
			char figure[48];
			std::snprintf(figure, sizeof(figure), "%.10g", value);
			const std::string text = row.words ? (value != 0.0 ? "ON" : "OFF") : figure;
			if (row.field.empty())
				return text;
			json::Value object = json::Value::object();
			object.set(row.field, row.words ? json::Value::of(text) : json::Value::of(value));
			return json::dump(object, false);
		}

		// A MIDI message as a row names it: cc7, note60, bend, program, pressure; /N keeps only the MIDI channel N (1 to 16)
		struct MidiAddress
		{
			int kind = -1;							// status without channel: 0x90 note, 0xB0 cc, 0xC0 program, 0xD0 pressure, 0xE0 bend
			int number = 0;							// the note or the controller
			int channel = 0;						// 1 to 16; 0 for any
		};

		MidiAddress midi_address(const std::string& text)
		{
			MidiAddress a;
			std::string t = text;
			if (const size_t slash = t.find('/'); slash != std::string::npos)
				a.channel = std::clamp(std::atoi(t.c_str() + slash + 1), 0, 16), t.resize(slash);
			auto starts = [&](const char* word) { return t.rfind(word, 0) == 0; };
			if (starts("cc"))
				a.kind = 0xB0, a.number = std::atoi(t.c_str() + 2);
			else if (starts("keys"))
				a.kind = 0x100;
			else if (starts("note"))
				a.kind = 0x90, a.number = std::atoi(t.c_str() + 4);
			else if (starts("bend"))
				a.kind = 0xE0;
			else if (starts("program"))
				a.kind = 0xC0;
			else if (starts("pressure"))
				a.kind = 0xD0;
			a.number = std::clamp(a.number, 0, 127);
			return a;
		}

		// The name of a received message, for learning: cc7/1, note60/1...
		std::string midi_name(const net::midi::Message& m)
		{
			const int kind = m[0] & 0xF0, channel = (m[0] & 0x0F) + 1;
			const std::string where = "/" + std::to_string(channel);
			switch (kind)
			{
			case 0x80: case 0x90: return "note" + std::to_string(m[1]) + where;
			case 0xB0: return "cc" + std::to_string(m[1]) + where;
			case 0xC0: return "program" + where;
			case 0xD0: return "pressure" + where;
			case 0xE0: return "bend" + where;
			default: return "";
			}
		}

		// The value a message gives a row: 0 to 127 (a note its velocity, 0 when released), the bend from -1 to 1
		bool midi_value(const MidiAddress& a, const net::midi::Message& m, double& out)
		{
			int kind = m[0] & 0xF0;
			const int channel = (m[0] & 0x0F) + 1;
			const bool off = kind == 0x80 || (kind == 0x90 && m[2] == 0);
			if (kind == 0x80)
				kind = 0x90;
			if (a.kind == 0x100 && kind == 0x90 && (!a.channel || a.channel == channel))
			{
				// keys: the number of the note pressed, 0 once released
				out = off ? 0.0 : m[1];
				return true;
			}
			if (a.kind != kind || (a.channel && a.channel != channel))
				return false;
			switch (kind)
			{
			case 0x90: if (m[1] != a.number) return false; out = off ? 0.0 : m[2]; return true;
			case 0xB0: if (m[1] != a.number) return false; out = m[2]; return true;
			case 0xC0: case 0xD0: out = m[1]; return true;
			case 0xE0: out = std::clamp(((m[1] | (m[2] << 7)) - 8192) / 8191.0, -1.0, 1.0); return true;
			default: return false;
			}
		}

		// The message that sends a value: the inverse of midi_value; a note is on while the value is above 0
		net::midi::Message midi_message(const MidiAddress& a, double v)
		{
			const unsigned char status = (unsigned char)(a.kind | (a.channel ? a.channel - 1 : 0));
			const unsigned char byte = (unsigned char)std::clamp((int)std::lround(v), 0, 127);
			switch (a.kind)
			{
			case 0x90: return { (unsigned char)(byte ? status : (0x80 | (status & 0x0F))), (unsigned char)a.number, (unsigned char)(byte ? byte : 64) };
			case 0xB0: return { status, (unsigned char)a.number, byte };
			case 0xE0:
			{
				const int bend = std::clamp((int)std::lround(v * 8191.0) + 8192, 0, 16383);
				return { status, (unsigned char)(bend & 0x7F), (unsigned char)(bend >> 7) };
			}
			default: return { status, byte, 0 };
			}
		}


		// The lines "seconds,channel,value" of a replay file, in the order of their times
		std::vector<std::tuple<double, std::string, double>> read_replay(const std::string& path)
		{
			std::vector<std::tuple<double, std::string, double>> lines;
			std::ifstream in(portable::utf8_path(path), std::ios::binary);
			std::string line;
			while (lines.size() < 100000 && std::getline(in, line))
			{
				const size_t a = line.find(','), b = line.rfind(',');
				if (a == std::string::npos || b == a)
					continue;
				char* end = nullptr;
				const double time = std::strtod(line.c_str(), &end), value = std::strtod(line.c_str() + b + 1, nullptr);
				if (end != line.c_str() && std::isfinite(time) && std::isfinite(value))
					lines.emplace_back(time, line.substr(a + 1, b - a - 1), value);
			}
			std::stable_sort(lines.begin(), lines.end(), [](const auto& x, const auto& y) { return std::get<0>(x) < std::get<0>(y); });
			return lines;
		}

		// The inputs of a gamepad by name, as GLFW maps the common ones on Windows, Linux and macOS alike
		const char* pad_axes[] = { "left_x", "left_y", "right_x", "right_y", "left_trigger", "right_trigger" };
		const char* pad_buttons[] = { "a", "b", "x", "y", "left_bumper", "right_bumper", "back", "start", "guide", "left_thumb", "right_thumb", "up", "right", "down", "left" };

		// The value of an input of a joystick: an axis from -1 to 1 (up positive, a trigger from 0 to 1), a button 0 or 1, a
		// hat as the sum of its directions (1 up, 2 right, 4 down, 8 left). The names of a gamepad, else axisN, buttonN, hatN
		bool read_input(int device, const std::string& name, double& out)
		{
			if (device < 0 || device > GLFW_JOYSTICK_LAST - GLFW_JOYSTICK_1)
				return false;
			const int jid = GLFW_JOYSTICK_1 + device;
			if (!glfwJoystickPresent(jid))
				return false;
			GLFWgamepadstate pad;
			if (glfwJoystickIsGamepad(jid) && glfwGetGamepadState(jid, &pad))
			{
				for (int i = 0; i < (int)std::size(pad_axes); i++)
					if (name == pad_axes[i])
					{
						const float v = pad.axes[i];
						out = i >= 4 ? (v + 1.0) * 0.5 : (i == 1 || i == 3) ? -v : v;
						return true;
					}
				for (int i = 0; i < (int)std::size(pad_buttons); i++)
					if (name == pad_buttons[i])
						return out = pad.buttons[i] == GLFW_PRESS ? 1.0 : 0.0, true;
			}
			int count = 0;
			auto index = [&](const char* stem)
			{
				if (name.rfind(stem, 0) != 0)
					return -1;
				int value = -1;
				const char* end = name.data() + name.size();
				const auto result = std::from_chars(name.data() + std::strlen(stem), end, value);
				return result.ec == std::errc{} && result.ptr == end ? value : -1;
			};
			if (const int i = index("axis"); i >= 0)
			{
				const float* axes = glfwGetJoystickAxes(jid, &count);
				return i < count && axes ? (out = axes[i], true) : false;
			}
			if (const int i = index("button"); i >= 0)
			{
				const unsigned char* buttons = glfwGetJoystickButtons(jid, &count);
				return i < count && buttons ? (out = buttons[i] == GLFW_PRESS ? 1.0 : 0.0, true) : false;
			}
			if (const int i = index("hat"); i >= 0)
			{
				const unsigned char* hats = glfwGetJoystickHats(jid, &count);
				return i < count && hats ? (out = hats[i], true) : false;
			}
			return false;
		}


		std::string hex(const unsigned char* bytes, int count)
		{
			std::string text;
			char one[4];
			for (int i = 0; i < count; i++)
				std::snprintf(one, sizeof(one), "%02X ", bytes[i]), text += one;
			return text;
		}

		std::string figure(double v)
		{
			char text[48];
			std::snprintf(text, sizeof(text), "%.10g", v);
			return text;
		}
	}

	// The values of a line of a serial port, by name: "t=21.5 h=40", "t:21.5", "21.5,40" (named 0, 1...), or a JSON
	// object of numbers
	std::vector<std::pair<std::string, double>> ConnectionManager::serial_values(const std::string& line)
	{
		std::vector<std::pair<std::string, double>> out;
		json::Value object;
		if (!line.empty() && line[0] == '{' && json::parse(line, object) && object.type == json::Value::Object)
		{
			for (const auto& [name, v] : object.members)
				if (v.type == json::Value::Number)
					out.push_back({ name, v.number });
				else if (v.type == json::Value::Bool)
					out.push_back({ name, v.boolean ? 1.0 : 0.0 });
			return out;
		}
		int place = 0;
		size_t i = 0;
		while (i < line.size())
		{
			const size_t end = line.find_first_of(",; 	", i);
			const std::string token = line.substr(i, end == std::string::npos ? std::string::npos : end - i);
			i = end == std::string::npos ? line.size() : end + 1;
			if (token.empty())
				continue;
			const size_t sep = token.find_first_of("=:");
			const std::string name = sep == std::string::npos ? std::to_string(place) : token.substr(0, sep);
			const std::string figure = sep == std::string::npos ? token : token.substr(sep + 1);
			char* stop = nullptr;
			const double v = std::strtod(figure.c_str(), &stop);
			if (stop != figure.c_str() && !name.empty())
				out.push_back({ name, v });
			place++;
		}
		return out;
	}

	bool ConnectionManager::gamepad_input(int device, const std::string& name, double& value)
	{
		return read_input(device, name, value);
	}

	std::vector<std::string> ConnectionManager::gamepad_inputs(int device)
	{
		const int jid = GLFW_JOYSTICK_1 + device;
		std::vector<std::string> names;
		if (!glfwJoystickPresent(jid) || glfwJoystickIsGamepad(jid))
		{
			for (const char* name : pad_axes) names.emplace_back(name);
			for (const char* name : pad_buttons) names.emplace_back(name);
		}
		if (glfwJoystickPresent(jid))
		{
			int count = 0;
			glfwGetJoystickAxes(jid, &count);
			for (int i = 0; i < count; i++) names.push_back("axis" + std::to_string(i));
			glfwGetJoystickButtons(jid, &count);
			for (int i = 0; i < count; i++) names.push_back("button" + std::to_string(i));
			glfwGetJoystickHats(jid, &count);
			for (int i = 0; i < count; i++) names.push_back("hat" + std::to_string(i));
		}
		return names;
	}

	std::string ConnectionManager::moving_input(int device)
	{
		const int jid = GLFW_JOYSTICK_1 + device;
		if (!glfwJoystickPresent(jid))
			return "";
		int count = 0;
		const float* axes = glfwGetJoystickAxes(jid, &count);
		GLFWgamepadstate pad;
		const bool mapped = glfwJoystickIsGamepad(jid) && glfwGetGamepadState(jid, &pad);
		if (mapped)
		{
			for (int i = 0; i < (int)std::size(pad_buttons); i++)
				if (pad.buttons[i] == GLFW_PRESS)
					return pad_buttons[i];
			for (int i = 0; i < 4; i++)
				if (std::fabs(pad.axes[i]) > 0.6f)
					return pad_axes[i];
			for (int i = 4; i < 6; i++)
				if (pad.axes[i] > 0.2f)
					return pad_axes[i];
			return "";
		}
		for (int i = 0; axes && i < count; i++)
			if (std::fabs(axes[i]) > 0.6f)
				return "axis" + std::to_string(i);
		const unsigned char* buttons = glfwGetJoystickButtons(jid, &count);
		for (int i = 0; buttons && i < count; i++)
			if (buttons[i] == GLFW_PRESS)
				return "button" + std::to_string(i);
		return "";
	}

	struct ConnectionManager::State
	{
		struct ConnectionRun
		{
			// What the sending rows with a safe value send when the connection closes
			struct Parting { std::string target, payload; double value = 0.0; };
			std::map<int, Parting> parting;
			bool modbus = false;
			double since = -1.0;						// when the silence started to be watched
			bool silent = false;
			~ConnectionRun()
			{
				for (const auto& [row, p] : parting)
				{
					if (serial && serial->is_open()) serial->write(p.payload);
					if (hid) hid->write(p.payload);
					if (ble) ble->write(p.target, p.payload);
					if (udp) udp->send(p.payload);
					if (websocket) websocket->send(p.payload);
					if (client) client->publish(p.target, p.payload);
					if (poller && modbus) poller->write(p.target, p.value);
					if (poller && !modbus) poller->request(p.payload);
					if (midi_out && midi_out->is_open() && p.payload.size() == 3)
						midi_out->send({ (unsigned char)p.payload[0], (unsigned char)p.payload[1], (unsigned char)p.payload[2] });
				}
			}
			std::unique_ptr<net::MqttClient> client;
			std::string signature;					// what the client was started with
			std::set<std::string> pad_channels; // last inputs read successfully
			std::map<int, double> sent;				// last value sent by each row
			std::string last_topic, last_payload;
			Traffic traffic;
			double record_start = -1.0;				// < 0: not recording
			std::string record;						// the lines of the replay file
			std::map<std::string, double> recorded_values;
			// A value of the device, converted as its row says; returns what the channel takes
			double receive(ConnectionLink& channels, const model::ConnectionWidget& c, const model::ConnectionWidget::Row& row, double value)
			{
				const double converted = row.to_channel(value);
				live(channels, c, row.channel, converted);
				return converted;
			}
			// A value written to its channel, and kept when recording and it changed
			void live(ConnectionLink& channels, const model::ConnectionWidget& c, const std::string& channel, double value)
			{
				channels.set_live(c, channel, value);
				if (record_start < 0.0)
					return;
				const auto [it, first] = recorded_values.emplace(channel, value);
				if (!first && it->second == value)
					return;
				it->second = value;
				char line[64];
				std::snprintf(line, sizeof(line), "%.3f,", ImGui::GetTime() - record_start);
				record += line + channel + "," + figure(value) + "\n";
			}
			// The replay: its file read, its lines, the time it started and the next one to play
			std::string replay_file;
			std::vector<std::tuple<double, std::string, double>> replay;
			double replay_start = 0.0;
			size_t replay_next = 0;
			void frame(bool out, std::string text)
			{
				const double now = ImGui::GetTime();
				if (out)
					traffic.sent++;
				else
				{
					if (traffic.received)
						traffic.interval = traffic.received == 1 ? now - traffic.last_received : traffic.interval * 0.9 + (now - traffic.last_received) * 0.1;
					traffic.last_received = now;
					traffic.received++;
				}
				if (text.size() > 200)
					text.resize(200);
				traffic.frames.push_back({ now, out, std::move(text) });
				if (traffic.frames.size() > 100)
					traffic.frames.pop_front();
			}
			std::unique_ptr<net::midi::Input> midi_in;	// Midi: the ports open, and their names
			std::unique_ptr<net::midi::Output> midi_out;
			std::string midi_in_name, midi_out_name, midi_bus;
			uint64_t midi_cursor = 0;
			std::unique_ptr<net::SerialPort> serial;		// Serial: the port open, and what it was opened with
			std::string serial_signature;
			std::string bytes;							// SerialBinary: received, not yet a whole frame
			double serial_retry = 0.0;					// when to try again a port that failed
			std::unique_ptr<net::udp::Socket> udp;		// Udp, Osc: the socket, what it was opened with
			std::string udp_signature;
			double udp_retry = 0.0;
			std::unique_ptr<net::Poller> poller;		// Modbus, Http: the device asked at a steady pace
			std::unique_ptr<net::WebSocket> websocket;
			std::unique_ptr<net::Hid> hid;
			std::unique_ptr<net::Ble> ble;
			std::unique_ptr<net::Database> database;
			std::string database_signature;
			std::string hid_signature;
			double hid_retry = 0.0;
		};
		std::map<const void*, ConnectionRun> _connections;

	};

	ConnectionManager::ConnectionManager() : _state(std::make_unique<State>()) {}
	ConnectionManager::~ConnectionManager() = default;

	void ConnectionManager::reset()
	{
		_allowed = false;
		_state->_connections.clear();
	}

	void ConnectionManager::update(const model::Presentation& presentation, const Preferences& prefs, ConnectionLink& channels)
	{
		std::set<const void*> seen;
		for (const auto& slide : presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() != model::WidgetType::Connection)
					continue;
				const auto& c = static_cast<const model::ConnectionWidget&>(*widget);
				// files are read and written by the application
				if (!channels.active(c) || c.protocol == model::ConnectionWidget::Protocol::File)
					continue;
				seen.insert(&c);
				State::ConnectionRun& run = _state->_connections[&c];
				const bool datagrams = c.protocol == model::ConnectionWidget::Protocol::Udp || c.protocol == model::ConnectionWidget::Protocol::Osc;
				if (!datagrams || !_allowed || !c.replay.empty())
					run.udp.reset();
				if (c.protocol != model::ConnectionWidget::Protocol::Websocket || !_allowed || !c.replay.empty())
					run.websocket.reset();
				if (c.protocol != model::ConnectionWidget::Protocol::Hid || !_allowed || !c.replay.empty())
					run.hid.reset();
				if (c.protocol != model::ConnectionWidget::Protocol::Ble || !_allowed || !c.replay.empty())
					run.ble.reset();
				if (c.protocol != model::ConnectionWidget::Protocol::Database || !_allowed || !c.replay.empty())
					run.database.reset(), run.database_signature.clear();
				if (!c.replay.empty())
				{
					// a virtual device: no port and no network, so nothing to allow
					run.client.reset(), run.poller.reset(), run.serial.reset(), run.midi_in.reset(), run.midi_out.reset();
					run.signature.clear(), run.serial_signature.clear();
					const std::string path = presentation.path_of(c.replay);
					if (run.replay_file != path)
					{
						run.replay_file = path;
						run.replay = model::Presentation::inside(c.replay) ? read_replay(path) : decltype(run.replay)();
						run.replay_start = ImGui::GetTime(), run.replay_next = 0;
					}
					if (run.replay.empty())
						continue;
					// played in a loop, half a second between two turns
					if (run.replay_next >= run.replay.size() && ImGui::GetTime() - run.replay_start > std::get<0>(run.replay.back()) + 0.5)
						run.replay_start = ImGui::GetTime(), run.replay_next = 0;
					while (run.replay_next < run.replay.size() && std::get<0>(run.replay[run.replay_next]) <= ImGui::GetTime() - run.replay_start)
					{
						const auto& [time, channel, value] = run.replay[run.replay_next++];
						run.live(channels, c, channel, value);
						run.frame(false, channel + " = " + figure(value));
					}
					continue;
				}
				run.replay_file.clear();
				run.parting.clear();						// filled again by the sending rows below
				// the device is silent when nothing has come for the given time
				const bool local = c.protocol == model::ConnectionWidget::Protocol::Midi || c.protocol == model::ConnectionWidget::Protocol::Serial || c.protocol == model::ConnectionWidget::Protocol::ModbusRtu
					|| c.protocol == model::ConnectionWidget::Protocol::SerialBinary;
				if (c.silence > 0.0 && c.protocol != model::ConnectionWidget::Protocol::Gamepad && (local || _allowed))
				{
					const double now = ImGui::GetTime();
					if (run.since < 0.0)
						run.since = now;
					const bool silent = now - std::max(run.since, run.traffic.last_received) > c.silence;
					if (silent && !run.silent)
						for (const auto& row : c.rows)
							if (!row.send && row.has_safe && !row.channel.empty())
								run.live(channels, c, row.channel, row.safe);
					run.silent = silent;
				}
				else
					run.since = -1.0, run.silent = false;
				if (c.protocol != model::ConnectionWidget::Protocol::Midi && !run.midi_bus.empty()) channels.midi_release(&c), run.midi_bus.clear();
				if (c.protocol == model::ConnectionWidget::Protocol::Gamepad)
				{
					// a device of this computer, read at each frame; no network, so nothing to allow
					run.client.reset();
					std::set<std::string> read;
					for (const auto& row : c.rows)
					{
						double v = 0.0;
						if (!row.channel.empty() && !row.topic.empty() && read_input(c.device, row.topic, v))
						{
							run.receive(channels, c, row, v);
							read.insert(row.channel);
						}
					}
					for (const auto& name : run.pad_channels)
						if (!read.count(name)) run.live(channels, c, name, 0.0);
					run.pad_channels = std::move(read);
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Midi)
				{
					// ports of this computer, opened again when their names change; no network, so nothing to allow
					run.client.reset();
					if (run.midi_bus != c.midi_out_bus) channels.midi_release(&c), run.midi_bus = c.midi_out_bus;
					if (!run.midi_in || run.midi_in_name != c.midi_in)
					{
						channels.midi_release(&c);
						run.midi_in = std::make_unique<net::midi::Input>();
						run.midi_in_name = c.midi_in;
						if (!c.midi_in.empty())
							run.midi_in->open(c.midi_in);
					}
					if (!run.midi_out || run.midi_out_name != c.midi_out)
					{
						run.midi_out = std::make_unique<net::midi::Output>();
						run.midi_out_name = c.midi_out;
						run.midi_cursor = channels.midi_serial();
						run.sent.clear();
						if (!c.midi_out.empty())
							run.midi_out->open(c.midi_out);
					}
					for (const auto& m : run.midi_in->take())
					{
						run.last_topic = midi_name(m);
						run.frame(false, hex(&m[0], 3) + " " + run.last_topic);
						channels.midi_event(c.midi_out_bus, &c, m);
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							double v = 0.0;
							if (row.send || row.channel.empty() || !midi_value(midi_address(row.topic), m, v))
								continue;
							v = run.receive(channels, c, row, v);
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = v;
						}
					}
					for (const auto& event : channels.midi_since(run.midi_cursor))
						if (!c.read_only && run.midi_out->is_open() && event.bus == c.midi_in_bus && event.source != reinterpret_cast<uintptr_t>(&c)) run.midi_out->send(event.bytes), run.frame(true, hex(&event.bytes[0], 3));
					for (int i = 0; !c.read_only && run.midi_out->is_open() && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						const MidiAddress a = midi_address(row.topic);
						if (!row.send || row.channel.empty() || a.kind < 0)
							continue;
						if (row.has_safe && a.kind != 0x100)
						{
							const auto bytes = midi_message(a, row.to_device(row.safe));
							run.parting[i].payload.assign(bytes.begin(), bytes.end());
						}
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						if (a.kind == 0x100)
						{
							// keys: the note held before is released, the new one struck
							const unsigned char ch = (unsigned char)(a.channel ? a.channel - 1 : 0);
							if (last != run.sent.end() && last->second >= 1.0)
								run.midi_out->send({ (unsigned char)(0x80 | ch), (unsigned char)std::clamp((int)std::lround(last->second), 0, 127), 64 });
							if (v >= 1.0)
								run.midi_out->send({ (unsigned char)(0x90 | ch), (unsigned char)std::clamp((int)std::lround(v), 0, 127), 100 });
							run.sent[i] = v;
							run.frame(true, "keys = " + figure(v));
							continue;
						}
						run.sent[i] = v;
						run.midi_out->send(midi_message(a, row.to_device(v)));
						run.frame(true, row.topic + " = " + figure(row.to_device(v)));
					}
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Database)
				{
					run.client.reset(), run.poller.reset(), run.serial.reset(), run.midi_in.reset(), run.midi_out.reset();
					if (!_allowed || c.file.empty() || c.locked)
					{
						run.database.reset(), run.database_signature.clear();
						continue;
					}
					std::vector<std::string> queries;
					bool writing = false;
					for (const auto& row : c.rows)
						if (row.send)
							writing = writing || (!c.read_only && !row.topic.empty());
						else if (!row.topic.empty() && std::find(queries.begin(), queries.end(), row.topic) == queries.end())
							queries.push_back(row.topic);
					// a base anywhere on the computer or the network; a relative path starts at the presentation
					const std::string path = portable::utf8_path(c.file).is_absolute() ? c.file : imgui_app::platform::combine(presentation.folder(), c.file);
					json::Value open = json::Value::object();
					if (c.server())
						open.set("host", json::Value::of(c.host)).set("port", c.port).set("base", json::Value::of(c.file))
							.set("user", json::Value::of(c.db_user)).set("password", json::Value::of(c.db_password));
					else
						open.set("source", json::Value::of(path));
					std::string signature = c.driver + std::to_string(modules::installed()) + (writing ? "w\n" : "\n") + json::dump(open, false) + "\n" + std::to_string(c.period);
					for (const std::string& sql : queries)
						signature += "\n" + sql;
					if (!run.database || signature != run.database_signature)
					{
						run.database.reset();
						run.database = std::make_unique<net::Database>(c.driver, open, queries, c.period, writing);
						run.database_signature = signature;
						run.sent.clear();
					}
					for (const auto& result : run.database->take())
					{
						run.last_topic = result.sql;
						run.last_payload = result.error;
						run.frame(false, result.error.empty() ? result.sql : result.error);
						for (const auto& row : c.rows)
						{
							if (row.send || row.channel.empty() || row.topic != result.sql)
								continue;
							// "*": the whole result, a table named like the channel, which counts its rows
							if (row.field == "*")
							{
								if (!result.error.empty())
									continue;
								std::vector<std::vector<std::string>> cells{ result.columns };
								for (const json::Value& line : result.rows)
								{
									cells.emplace_back();
									for (const json::Value& v : line.items)
										cells.back().push_back(v.type == json::Value::Number ? figure(v.number) : v.string);
								}
								data::live::set(row.channel, data::join(cells));
								run.receive(channels, c, row, (double)result.rows.size());
								continue;
							}
							if (result.rows.empty())
								continue;
							const std::vector<json::Value>& first = result.rows.front().items;
							size_t column = 0;
							while (!row.field.empty() && column < result.columns.size() && result.columns[column] != row.field)
								column++;
							if (column >= first.size())
								continue;
							const json::Value& v = first[column];
							double value = v.number;
							if (v.type != json::Value::Number && !(v.type == json::Value::String && read_payload(v.string, "", value)))
								continue;
							const double taken = run.receive(channels, c, row, value);
							// what comes from the base is not written back into it
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = taken;
						}
					}
					for (int i = 0; writing && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (!row.send || row.channel.empty() || row.topic.empty() || !channels.number(c, row.channel, v))
							continue;
						// nothing at the opening; then at each change, a statement without a value at each rise (a button)
						const auto last = run.sent.find(i);
						const bool valued = row.topic.find("{value}") != std::string::npos || row.topic.find("{on}") != std::string::npos;
						const bool due = last != run.sent.end() && last->second != v && (valued || (v >= 0.5 && last->second < 0.5));
						run.sent[i] = v;
						if (!due)
							continue;
						// {name} of another channel in the statement: its value goes with it, as a parameter
						json::Value values = json::Value::object();
						for (size_t at = row.topic.find('{'); at != std::string::npos; at = row.topic.find('{', at + 1))
						{
							const size_t end = row.topic.find('}', at);
							if (end == std::string::npos)
								break;
							const std::string name = row.topic.substr(at + 1, end - at - 1);
							double other = 0.0;
							if (name != "value" && name != "on" && channels.number(c, name, other))
								values.set(name, other);
						}
						run.database->write(row.topic, row.to_device(v), values);
						run.frame(true, row.topic + " = " + figure(row.to_device(v)));
					}
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::SerialBinary)
				{
					run.client.reset(), run.poller.reset(), run.midi_in.reset(), run.midi_out.reset();
					const std::string signature = "binary " + c.serial_port + "@" + std::to_string(c.baud) + (c.even_parity ? "E" : "N");
					const double now = ImGui::GetTime();
					if (!c.serial_port.empty() && (signature != run.serial_signature || ((!run.serial || !run.serial->is_open()) && now >= run.serial_retry)))
					{
						run.serial.reset();				// the port is freed before it is opened again
						run.serial = std::make_unique<net::SerialPort>();
						run.serial->open(c.serial_port, c.baud, true, c.even_parity);
						run.serial_signature = signature, run.serial_retry = now + 3.0;
						run.sent.clear(), run.bytes.clear();
					}
					if (!run.serial)
						continue;
					const auto check = (net::binary::Check)c.frame_check;
					std::string header;
					net::binary::parse_hex(c.frame_header, header);
					run.bytes += run.serial->take_bytes();
					for (const std::string& frame : net::binary::take_frames(run.bytes, header, c.frame_length, check))
					{
						run.last_topic = net::binary::to_hex(frame);
						run.frame(false, run.last_topic);
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							double v = 0.0;
							if (row.send || row.channel.empty() || !net::binary::field(frame, row.topic, v))
								continue;
							const double taken = run.receive(channels, c, row, v);
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = taken;
						}
					}
					for (int i = 0; !c.read_only && run.serial->is_open() && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						std::string message;
						if (!row.send || row.channel.empty())
							continue;
						if (row.has_safe && net::binary::message(row.topic, row.to_device(row.safe), check, message))
							run.parting[i].payload = message;
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						if (net::binary::message(row.topic, row.to_device(v), check, message))
						{
							run.serial->write(message);
							run.frame(true, net::binary::to_hex(message));
						}
					}
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Serial)
				{
					// opened again when its port or its speed changes, and every 3 s while it cannot be
					run.client.reset(), run.midi_in.reset(), run.midi_out.reset();
					const std::string signature = c.serial_port + "@" + std::to_string(c.baud);
					const double now = ImGui::GetTime();
					if (!c.serial_port.empty() && (signature != run.serial_signature || ((!run.serial || !run.serial->is_open()) && now >= run.serial_retry)))
					{
						run.serial = std::make_unique<net::SerialPort>();
						run.serial->open(c.serial_port, c.baud);
						run.serial_signature = signature, run.serial_retry = now + 3.0;
						run.sent.clear();
					}
					if (!run.serial)
						continue;
					for (const std::string& line : run.serial->take_lines())
					{
						run.last_topic = line.substr(0, 200);
						run.frame(false, line);
						for (const auto& [name, v] : serial_values(line))
							for (int i = 0; i < (int)c.rows.size(); i++)
							{
								const auto& row = c.rows[i];
								if (row.send || row.channel.empty() || row.topic != name)
									continue;
								const double taken = run.receive(channels, c, row, v);
								for (int k = 0; k < (int)c.rows.size(); k++)
									if (c.rows[k].send && c.rows[k].channel == row.channel)
										run.sent[k] = taken;
							}
					}
					// a sent row writes "name=value" and a line end when its channel changes
					for (int i = 0; !c.read_only && run.serial->is_open() && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (!row.send || row.channel.empty() || row.topic.empty())
							continue;
						if (row.has_safe)
							run.parting[i].payload = row.topic + "=" + figure(row.to_device(row.safe)) + "\n";
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						run.serial->write(row.topic + "=" + figure(row.to_device(v)) + "\n");
						run.frame(true, row.topic + "=" + figure(row.to_device(v)));
					}
					continue;
				}
				run.serial.reset();
				run.midi_in.reset(), run.midi_out.reset();
				const bool rtu = c.protocol == model::ConnectionWidget::Protocol::ModbusRtu;		// a port of this computer
				if (!_allowed && !rtu)
				{
					run.client.reset(), run.poller.reset();
					run.signature.clear();
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Hid)
				{
					// opened again when the device changes, and every 3 s while it cannot be
					run.client.reset(), run.poller.reset();
					const double now = ImGui::GetTime();
					if (c.hid_device.empty())
					{
						run.hid.reset();
						continue;
					}
					if (!run.hid || run.hid_signature != c.hid_device || (!run.hid->is_open() && now >= run.hid_retry))
					{
						run.hid = std::make_unique<net::Hid>();
						run.hid->open(c.hid_device);
						run.hid_signature = c.hid_device, run.hid_retry = now + 3.0;
						run.sent.clear();
					}
					for (const std::string& report : run.hid->take())
					{
						run.last_topic = net::binary::to_hex(report);
						run.frame(false, run.last_topic);
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							double v = 0.0;
							if (row.send || row.channel.empty() || !net::binary::field(report, row.topic, v))
								continue;
							const double taken = run.receive(channels, c, row, v);
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = taken;
						}
					}
					for (int i = 0; !c.read_only && run.hid->is_open() && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						std::string report;
						if (!row.send || row.channel.empty())
							continue;
						if (row.has_safe && net::binary::message(row.topic, row.to_device(row.safe), net::binary::Check::None, report))
							run.parting[i].payload = report;
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						if (net::binary::message(row.topic, row.to_device(v), net::binary::Check::None, report) && run.hid->write(report))
							run.frame(true, net::binary::to_hex(report));
					}
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Ble)
				{
					run.client.reset(), run.poller.reset();
					// the characteristic of a row, and what follows it: a field to read or the bytes to write
					auto parts = [](const std::string& topic, char mark) {
						const size_t at = std::min(topic.find(mark), topic.size());
						return std::make_pair(topic.substr(0, at), at < topic.size() ? topic.substr(at + 1) : std::string());
					};
					std::vector<std::string> wanted;
					std::string signature = "ble\n" + c.ble_device + "\n" + std::to_string(c.period);
					for (const auto& row : c.rows)
						if (const std::string uuid = parts(row.topic, row.send ? ' ' : '/').first; !uuid.empty())
							wanted.push_back(uuid), signature += "\n" + uuid;
					if (c.ble_device.empty() || wanted.empty())
					{
						run.ble.reset();
						continue;
					}
					// started again when the device or its characteristics change, and after a failure
					const double now = ImGui::GetTime();
					if (!run.ble || signature != run.signature || (run.ble->state() == net::Ble::State::Failed && now >= run.hid_retry))
					{
						run.ble.reset();				// the device is freed before it is opened again
						run.ble = std::make_unique<net::Ble>(c.ble_device, wanted, c.period);
						run.signature = signature, run.hid_retry = now + 10.0;
						run.sent.clear();
					}
					for (const auto& [uuid, bytes] : run.ble->take())
					{
						run.last_topic = uuid + "  " + net::binary::to_hex(bytes);
						run.frame(false, run.last_topic);
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							if (row.send || row.channel.empty())
								continue;
							auto [name, field] = parts(row.topic, '/');
							// without a field, the whole value as an integer
							if (field.empty())
								field = bytes.size() >= 4 ? "0:u32" : bytes.size() >= 2 ? "0:u16" : "0:u8";
							double v = 0.0;
							if (name != uuid || !net::binary::field(bytes, field, v))
								continue;
							const double taken = run.receive(channels, c, row, v);
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = taken;
						}
					}
					const bool connected = run.ble->state() == net::Ble::State::Connected;
					for (int i = 0; !c.read_only && connected && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						if (!row.send || row.channel.empty())
							continue;
						const auto [uuid, form] = parts(row.topic, ' ');
						double v = 0.0;
						std::string bytes;
						if (row.has_safe && net::binary::message(form, row.to_device(row.safe), net::binary::Check::None, bytes))
							run.parting[i] = { uuid, bytes };
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						if (net::binary::message(form, row.to_device(v), net::binary::Check::None, bytes))
							run.ble->write(uuid, bytes), run.frame(true, uuid + "  " + net::binary::to_hex(bytes));
					}
					continue;
				}
				if (datagrams)
				{
					// opened again when its ports change, and every 3 s while it cannot be
					run.client.reset(), run.poller.reset();
					const bool osc = c.protocol == model::ConnectionWidget::Protocol::Osc;
					const std::string signature = (osc ? "osc\n" : "udp\n") + std::to_string(c.listen) + "\n" + c.host + "\n" + std::to_string(c.port);
					const double now = ImGui::GetTime();
					if (!run.udp || signature != run.udp_signature || (!run.udp->is_open() && now >= run.udp_retry))
					{
						run.udp.reset();				// the port is freed before it is opened again
						run.udp = std::make_unique<net::udp::Socket>();
						run.udp->open(c.listen, c.host, c.port);
						run.udp_signature = signature, run.udp_retry = now + 3.0;
						run.sent.clear();
					}
					auto receive = [&](const std::string& name, double v) {
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							if (row.send || row.channel.empty() || row.topic != name)
								continue;
							const double taken = run.receive(channels, c, row, v);
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = taken;
						}
					};
					for (const std::string& datagram : run.udp->take())
					{
						if (osc)
						{
							for (const auto& m : net::osc::decode(datagram))
							{
								std::string text = m.address;
								for (double v : m.values)
									text += " " + figure(v);
								run.last_topic = m.address;
								run.frame(false, text);
								// an address alone is its first argument; :N names another one
								for (size_t i = 0; i < m.values.size(); i++)
								{
									if (i == 0)
										receive(m.address, m.values[0]);
									receive(m.address + ":" + std::to_string(i + 1), m.values[i]);
								}
							}
							continue;
						}
						for (size_t at = 0; at < datagram.size();)
						{
							const size_t end = std::min(datagram.find('\n', at), datagram.size());
							std::string line = datagram.substr(at, end - at);
							at = end + 1;
							if (!line.empty() && line.back() == '\r')
								line.pop_back();
							if (line.empty())
								continue;
							run.last_topic = line.substr(0, 200);
							run.frame(false, line);
							for (const auto& [name, v] : serial_values(line))
								receive(name, v);
						}
					}
					for (int i = 0; !c.read_only && run.udp->is_open() && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (!row.send || row.channel.empty() || row.topic.empty() || c.host.empty())
							continue;
						if (row.has_safe)
							run.parting[i].payload = osc ? net::osc::encode(row.topic.substr(0, row.topic.find(':')), row.to_device(row.safe))
								: row.topic + "=" + figure(row.to_device(row.safe)) + "\n";
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						const double out = row.to_device(v);
						const std::string text = row.topic + (osc ? " " : "=") + figure(out);
						if (run.udp->send(osc ? net::osc::encode(row.topic.substr(0, row.topic.find(':')), out) : text + "\n"))
							run.frame(true, text);
					}
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Websocket)
				{
					// started again when the address of the server changes
					run.client.reset(), run.poller.reset();
					const std::string signature = "websocket\n" + c.host + "\n" + std::to_string(c.port) + "\n" + c.path;
					if (signature != run.signature || !run.websocket)
					{
						run.websocket = std::make_unique<net::WebSocket>();
						run.websocket->start(c.host, c.port, c.path);
						run.signature = signature;
						run.sent.clear();
					}
					const bool connected = run.websocket->state() == net::WebSocket::State::Connected;
					if (!connected)
						run.sent.clear();							// everything is sent again once connected
					for (const std::string& message : run.websocket->take())
					{
						run.last_topic = message.substr(0, 200);
						run.frame(false, message);
						const bool json = !message.empty() && message[0] == '{';
						const auto values = json ? decltype(serial_values(message))() : serial_values(message);
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							if (row.send || row.channel.empty())
								continue;
							double v = 0.0;
							// a JSON path, the whole message for a row without a name, else a name of the line
							bool found = (json || row.topic.empty()) && read_payload(message, row.topic, v);
							for (const auto& [name, value] : values)
								if (!found && name == row.topic)
									v = value, found = true;
							if (!found)
								continue;
							const double taken = run.receive(channels, c, row, v);
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = taken;
						}
					}
					for (int i = 0; !c.read_only && connected && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (!row.send || row.channel.empty() || row.topic.empty())
							continue;
						auto message_of = [&](double out) {
							if (row.topic.find("{value}") != std::string::npos || row.topic.find("{on}") != std::string::npos)
								return fill_value(row.topic, out);
							json::Value object = json::Value::object();
							object.set(row.topic, json::Value::of(out));
							return json::dump(object, false);
						};
						if (row.has_safe)
							run.parting[i].payload = message_of(row.to_device(row.safe));
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						const std::string message = message_of(row.to_device(v));
						run.websocket->send(message);
						run.frame(true, message);
					}
					continue;
				}
				if (rtu || c.protocol == model::ConnectionWidget::Protocol::Modbus || c.protocol == model::ConnectionWidget::Protocol::Http)
				{
					// a device of the network asked at a steady pace; started again when what it must ask changes
					const bool modbus = rtu || c.protocol == model::ConnectionWidget::Protocol::Modbus;
					run.client.reset();
					net::Poller::Settings settings;
					settings.kind = modbus ? net::Poller::Kind::Modbus : net::Poller::Kind::Http;
					settings.host = c.host, settings.port = c.port, settings.unit = c.unit, settings.path = c.path, settings.period = c.period;
					if (rtu)
						settings.serial = c.serial_port, settings.baud = c.baud, settings.even = c.even_parity;
					if (rtu && c.serial_port.empty())
					{
						run.poller.reset(), run.signature.clear();
						continue;
					}
					for (const auto& row : c.rows)
						if (!row.send && !row.topic.empty())
							settings.points.push_back(row.topic);
					settings.secure = !modbus && c.secure;
					if (const auto found = prefs.brokers.find(c.broker()); !modbus && found != prefs.brokers.end())
						settings.user = found->second.user, settings.password = found->second.password;
					std::string signature = settings.user + "\n" + settings.password + "\n" + (rtu ? "rtu\n" + c.serial_port + "\n" + std::to_string(c.baud) + (c.even_parity ? "E\n" : "N\n") : std::string()) + (modbus ? "modbus\n" : "http\n") + c.host + "\n" + std::to_string(c.port) + "\n" + std::to_string(c.unit) + "\n" + c.path + "\n" + std::to_string(c.period) + (settings.secure ? "\ntls" : "");
					for (const std::string& p : settings.points)
						signature += "\n" + p;
					if (signature != run.signature || !run.poller)
					{
						run.poller = std::make_unique<net::Poller>();
						run.poller->start(settings);
						run.signature = signature;
						run.sent.clear();
					}
					auto receive = [&](const std::string& topic, double v) {
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							if (row.send || row.channel.empty() || row.topic != topic)
								continue;
							const double taken = run.receive(channels, c, row, v);
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = taken;
						}
					};
					if (modbus)
						for (const auto& [point, v] : run.poller->take_values())
							run.frame(false, point + " = " + figure(v)), receive(point, v);
					else if (const std::string page = run.poller->take_page(); !page.empty())
					{
						run.last_topic = page.substr(0, 200);
						run.frame(false, page);
						for (const auto& row : c.rows)
						{
							double v = 0.0;
							if (!row.send && read_payload(page, row.topic, v))
								receive(row.topic, v);
						}
					}
					run.modbus = modbus;
					for (int i = 0; !c.read_only && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (!row.send || row.channel.empty() || row.topic.empty())
							continue;
						if (row.has_safe)
							run.parting[i] = { row.topic, fill_value(row.topic, row.to_device(row.safe)), row.to_device(row.safe) };
						if (!channels.number(c, row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						if (modbus)
							run.poller->write(row.topic, row.to_device(v)), run.frame(true, row.topic + " = " + figure(row.to_device(v)));
						else
						{
							const std::string path = fill_value(row.topic, row.to_device(v));
							run.poller->request(path);
							run.frame(true, path);
						}
					}
					continue;
				}
				run.poller.reset();
				// started again when what the broker must know changes
				net::MqttClient::Settings settings;
				settings.host = c.host, settings.port = c.port, settings.secure = c.secure, settings.qos = c.qos;
				const auto found = prefs.brokers.find(c.broker());
				if (found != prefs.brokers.end())
					settings.user = found->second.user, settings.password = found->second.password;
				for (const auto& row : c.rows)
					if (!row.send && !row.topic.empty())
						settings.topics.push_back(row.topic);
				// the testament holds one message: the safe value of the first sending row that has one
				for (const auto& row : c.rows)
					if (!c.read_only && row.send && row.has_safe && !row.topic.empty())
					{
						settings.will_topic = row.topic, settings.will_payload = mqtt_payload(row, row.to_device(row.safe));
						settings.will_retain = row.retain;
						break;
					}
				std::string signature = settings.will_topic + "\n" + settings.will_payload + (settings.will_retain ? "r\n" : "\n") + settings.host + "\n" + std::to_string(settings.port) + (c.secure ? "tls" : "") + "q" + std::to_string(c.qos) + "\n" + c.client_id + "\n" + settings.user + "\n" + settings.password;
				for (const std::string& t : settings.topics)
					signature += "\n" + t;
				if (signature != run.signature || !run.client)
				{
					static std::mt19937 random(std::random_device{}());
					char id[32];
					std::snprintf(id, sizeof(id), "evisto-%06x", (unsigned)(random() & 0xFFFFFF));
					settings.client_id = c.client_id.empty() ? id : c.client_id;
					run.client = std::make_unique<net::MqttClient>();
					run.client->start(settings);
					run.signature = signature;
					run.sent.clear();
				}
				const bool connected = run.client->state() == net::MqttClient::State::Connected;
				if (!connected)
					run.sent.clear();							// everything is sent again once connected
				for (const auto& [topic, payload] : run.client->take_messages())
				{
					run.last_topic = topic, run.last_payload = payload.substr(0, 200);
					run.frame(false, topic + "  " + payload);
					for (int i = 0; i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (row.send || row.channel.empty() || !net::MqttClient::matches(row.topic, topic) || !read_payload(payload, row.field, v))
							continue;
						v = run.receive(channels, c, row, v);
						// a row that sends the same channel does not send back what has just come
						for (int k = 0; k < (int)c.rows.size(); k++)
							if (c.rows[k].send && c.rows[k].channel == row.channel)
								run.sent[k] = v;
					}
				}
				for (int i = 0; !c.read_only && connected && i < (int)c.rows.size(); i++)
				{
					const auto& row = c.rows[i];
					double v = 0.0;
					if (!row.send || row.channel.empty() || row.topic.empty())
						continue;
					if (row.has_safe)
						run.parting[i] = { row.topic, mqtt_payload(row, row.to_device(row.safe)) };
					if (!channels.number(c, row.channel, v))
						continue;
					const auto last = run.sent.find(i);
					if (last != run.sent.end() && last->second == v)
						continue;
					run.sent[i] = v;
					const std::string payload = mqtt_payload(row, row.to_device(v));
					run.client->publish(row.topic, payload, row.retain);
					run.frame(true, row.topic + "  " + payload);
				}
			}
		for (auto it = _state->_connections.begin(); it != _state->_connections.end();)
		{
			if (seen.count(it->first)) ++it;
			else { channels.midi_release(it->first); it = _state->_connections.erase(it); }
		}
	}

	void ConnectionManager::record(const model::ConnectionWidget& c)
	{
		State::ConnectionRun& run = _state->_connections[&c];
		run.record_start = ImGui::GetTime();
		run.record.clear(), run.recorded_values.clear();
	}

	bool ConnectionManager::recording(const model::ConnectionWidget& c) const
	{
		const auto it = _state->_connections.find(&c);
		return it != _state->_connections.end() && it->second.record_start >= 0.0;
	}

	std::string ConnectionManager::recorded(const model::ConnectionWidget& c)
	{
		State::ConnectionRun& run = _state->_connections[&c];
		run.record_start = -1.0;
		return std::exchange(run.record, {});
	}

	const ConnectionManager::Traffic* ConnectionManager::traffic(const model::ConnectionWidget& c) const
	{
		const auto it = _state->_connections.find(&c);
		return it == _state->_connections.end() ? nullptr : &it->second.traffic;
	}

	bool ConnectionManager::silent(const model::ConnectionWidget& c) const
	{
		const auto it = _state->_connections.find(&c);
		return it != _state->_connections.end() && it->second.silent;
	}

	int ConnectionManager::status(const model::ConnectionWidget& c) const
	{
		if (c.protocol == model::ConnectionWidget::Protocol::File)
			return c.file.empty() ? 0 : 2;
		if (!c.replay.empty())
		{
			const auto run = _state->_connections.find(&c);
			return run == _state->_connections.end() ? 0 : run->second.replay.empty() ? 3 : 2;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Gamepad)
			return glfwJoystickPresent(GLFW_JOYSTICK_1 + c.device) ? 2 : 3;
		const auto it = _state->_connections.find(&c);
		if (c.protocol == model::ConnectionWidget::Protocol::Serial || c.protocol == model::ConnectionWidget::Protocol::SerialBinary)
			return it == _state->_connections.end() || !it->second.serial ? 0 : it->second.serial->is_open() ? 2 : 3;
		if (c.protocol == model::ConnectionWidget::Protocol::Midi)
		{
			if (it == _state->_connections.end())
				return 0;
			const auto& run = it->second;
			const bool in = run.midi_in && run.midi_in->is_open(), out = run.midi_out && run.midi_out->is_open();
			return (c.midi_in.empty() || in) && (c.midi_out.empty() || out) && (in || out) ? 2 : 3;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::ModbusRtu)
		{
			if (it == _state->_connections.end() || !it->second.poller)
				return 0;
			const auto s = it->second.poller->state();
			return s == net::Poller::State::Connected ? 2 : s == net::Poller::State::Failed ? 3 : 0;
		}
		if (!_allowed)
			return -1;
		if (c.protocol == model::ConnectionWidget::Protocol::Udp || c.protocol == model::ConnectionWidget::Protocol::Osc)
			return it == _state->_connections.end() || !it->second.udp ? 0 : it->second.udp->is_open() ? 2 : 3;
		if (c.protocol == model::ConnectionWidget::Protocol::Database)
			return it == _state->_connections.end() || !it->second.database ? 0 : it->second.database->state();
		if (c.protocol == model::ConnectionWidget::Protocol::Ble)
		{
			if (it == _state->_connections.end() || !it->second.ble)
				return 0;
			const auto s = it->second.ble->state();
			return s == net::Ble::State::Connected ? 2 : s == net::Ble::State::Failed ? 3 : 1;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Hid)
			return it == _state->_connections.end() || !it->second.hid ? 0 : it->second.hid->is_open() ? 2 : 3;
		if (c.protocol == model::ConnectionWidget::Protocol::Websocket)
			return it == _state->_connections.end() || !it->second.websocket ? 0 : (int)it->second.websocket->state();
		if (c.protocol == model::ConnectionWidget::Protocol::Modbus || c.protocol == model::ConnectionWidget::Protocol::Http)
		{
			if (it == _state->_connections.end() || !it->second.poller)
				return 0;
			const auto s = it->second.poller->state();
			return s == net::Poller::State::Connected ? 2 : s == net::Poller::State::Failed ? 3 : s == net::Poller::State::Connecting ? 1 : 0;
		}
		if (it == _state->_connections.end() || !it->second.client)
			return 0;
		return (int)it->second.client->state();
	}

	std::vector<std::pair<std::string, std::vector<std::string>>> ConnectionManager::schema(const model::ConnectionWidget& c) const
	{
		const auto it = _state->_connections.find(&c);
		if (it == _state->_connections.end() || !it->second.database)
			return {};
		return it->second.database->schema();
	}

	std::string ConnectionManager::error(const model::ConnectionWidget& c) const
	{
		const auto it = _state->_connections.find(&c);
		if (it == _state->_connections.end()) return "";
		const auto& run = it->second;
		if (c.protocol == model::ConnectionWidget::Protocol::Serial || c.protocol == model::ConnectionWidget::Protocol::SerialBinary)
			return run.serial ? run.serial->error() : std::string();
		if (c.protocol == model::ConnectionWidget::Protocol::Udp || c.protocol == model::ConnectionWidget::Protocol::Osc)
			return run.udp ? run.udp->error() : std::string();
		if (c.protocol == model::ConnectionWidget::Protocol::Database)
			return run.database ? run.database->error() : std::string();
		if (c.protocol == model::ConnectionWidget::Protocol::Ble)
			return run.ble ? run.ble->error() : std::string();
		if (c.protocol == model::ConnectionWidget::Protocol::Hid)
			return run.hid ? run.hid->error() : std::string();
		if (c.protocol == model::ConnectionWidget::Protocol::Websocket)
			return run.websocket ? run.websocket->error() : std::string();
		if (c.protocol == model::ConnectionWidget::Protocol::Modbus || c.protocol == model::ConnectionWidget::Protocol::Http || c.protocol == model::ConnectionWidget::Protocol::ModbusRtu)
			return run.poller ? run.poller->error() : std::string();
		return run.client ? run.client->error() : std::string();
	}

	std::string ConnectionManager::last_topic(const model::ConnectionWidget& c) const
	{
		const auto it = _state->_connections.find(&c);
		return it != _state->_connections.end() ? it->second.last_topic : std::string();
	}

	std::string ConnectionManager::last_payload(const model::ConnectionWidget& c) const
	{
		const auto it = _state->_connections.find(&c);
		return it != _state->_connections.end() ? it->second.last_payload : std::string();
	}

}
