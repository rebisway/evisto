// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Connection widgets: an MQTT client for each one, started once the user has allowed the connections of the presentation.
// The rows that receive write their channel from the messages of their topic; the rows that send publish their channel
// each time it changes. The values received are never saved.

#include "ui/app.h"
#include "ui/fields.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "script/pyscript.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <random>
#include <set>
#include <GLFW/glfw3.h>

namespace w = imgui_widgets;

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

		// The values of a line of a serial port, by name: "t=21.5 h=40", "t:21.5", "21.5,40" (named 0, 1...), or a JSON
		// object of numbers
		std::vector<std::pair<std::string, double>> serial_values(const std::string& line)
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

		// The inputs of a gamepad by name, as GLFW maps the common ones on Windows, Linux and macOS alike
		const char* pad_axes[] = { "left_x", "left_y", "right_x", "right_y", "left_trigger", "right_trigger" };
		const char* pad_buttons[] = { "a", "b", "x", "y", "left_bumper", "right_bumper", "back", "start", "guide", "left_thumb", "right_thumb", "up", "right", "down", "left" };

		// The value of an input of a joystick: an axis from -1 to 1 (up positive, a trigger from 0 to 1), a button 0 or 1, a
		// hat as the sum of its directions (1 up, 2 right, 4 down, 8 left). The names of a gamepad, else axisN, buttonN, hatN
		bool read_input(int device, const std::string& name, double& out)
		{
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
			auto index = [&](const char* stem) { return name.rfind(stem, 0) == 0 ? std::atoi(name.c_str() + std::strlen(stem)) : -1; };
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

		// The input that moves most now, to fill a row by moving it; empty when all are at rest
		std::string moving_input(int device)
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

		std::string figure(double v)
		{
			char text[48];
			std::snprintf(text, sizeof(text), "%.10g", v);
			return text;
		}
	}

	void App::update_connections()
	{
		std::set<const void*> seen;
		json::Value shared = json::Value::object();
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() != model::WidgetType::Connection)
					continue;
				const auto& c = static_cast<const model::ConnectionWidget&>(*widget);
				seen.insert(&c);
				ConnectionRun& run = _connections[&c];
				if (c.protocol == model::ConnectionWidget::Protocol::Gamepad)
				{
					// a device of this computer, read at each frame; no network, so nothing to allow
					run.client.reset();
					for (const auto& row : c.rows)
					{
						double v = 0.0;
						if (!row.channel.empty() && !row.topic.empty() && read_input(c.device, row.topic, v))
						{
							const auto last = _connection_values.find(row.channel);
							if (last == _connection_values.end() || last->second != v)
								shared.set(row.channel, json::Value::of(v));
							_connection_values[row.channel] = v;
						}
					}
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Midi)
				{
					// ports of this computer, opened again when their names change; no network, so nothing to allow
					run.client.reset();
					if (!run.midi_in || run.midi_in_name != c.midi_in)
					{
						run.midi_in = std::make_unique<net::midi::Input>();
						run.midi_in_name = c.midi_in;
						if (!c.midi_in.empty())
							run.midi_in->open(c.midi_in);
					}
					if (!run.midi_out || run.midi_out_name != c.midi_out)
					{
						run.midi_out = std::make_unique<net::midi::Output>();
						run.midi_out_name = c.midi_out;
						run.sent.clear();
						if (!c.midi_out.empty())
							run.midi_out->open(c.midi_out);
					}
					for (const auto& m : run.midi_in->take())
					{
						run.last_topic = midi_name(m);
						for (int i = 0; i < (int)c.rows.size(); i++)
						{
							const auto& row = c.rows[i];
							double v = 0.0;
							if (row.send || row.channel.empty() || !midi_value(midi_address(row.topic), m, v))
								continue;
							_connection_values[row.channel] = v;
							shared.set(row.channel, json::Value::of(v));
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = v;
						}
					}
					for (int i = 0; run.midi_out->is_open() && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						const MidiAddress a = midi_address(row.topic);
						if (!row.send || row.channel.empty() || a.kind < 0 || !channel_value(row.channel, v))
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
							continue;
						}
						run.sent[i] = v;
						run.midi_out->send(midi_message(a, v));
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
						for (const auto& [name, v] : serial_values(line))
							for (int i = 0; i < (int)c.rows.size(); i++)
							{
								const auto& row = c.rows[i];
								if (row.send || row.channel.empty() || row.topic != name)
									continue;
								_connection_values[row.channel] = v;
								shared.set(row.channel, json::Value::of(v));
								for (int k = 0; k < (int)c.rows.size(); k++)
									if (c.rows[k].send && c.rows[k].channel == row.channel)
										run.sent[k] = v;
							}
					}
					// a sent row writes "name=value" and a line end when its channel changes
					for (int i = 0; run.serial->is_open() && i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (!row.send || row.channel.empty() || row.topic.empty() || !channel_value(row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						run.serial->write(row.topic + "=" + figure(v) + "\n");
					}
					continue;
				}
				run.serial.reset();
				run.midi_in.reset(), run.midi_out.reset();
				if (!_connections_allowed)
				{
					run.client.reset(), run.poller.reset();
					run.signature.clear();
					continue;
				}
				if (c.protocol == model::ConnectionWidget::Protocol::Modbus || c.protocol == model::ConnectionWidget::Protocol::Http)
				{
					// a device of the network asked at a steady pace; started again when what it must ask changes
					const bool modbus = c.protocol == model::ConnectionWidget::Protocol::Modbus;
					run.client.reset();
					net::Poller::Settings settings;
					settings.kind = modbus ? net::Poller::Kind::Modbus : net::Poller::Kind::Http;
					settings.host = c.host, settings.port = c.port, settings.unit = c.unit, settings.path = c.path, settings.period = c.period;
					for (const auto& row : c.rows)
						if (!row.send && !row.topic.empty())
							settings.points.push_back(row.topic);
					std::string signature = (modbus ? "modbus\n" : "http\n") + c.host + "\n" + std::to_string(c.port) + "\n" + std::to_string(c.unit) + "\n" + c.path + "\n" + std::to_string(c.period);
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
							_connection_values[row.channel] = v;
							shared.set(row.channel, json::Value::of(v));
							for (int k = 0; k < (int)c.rows.size(); k++)
								if (c.rows[k].send && c.rows[k].channel == row.channel)
									run.sent[k] = v;
						}
					};
					if (modbus)
						for (const auto& [point, v] : run.poller->take_values())
							receive(point, v);
					else if (const std::string page = run.poller->take_page(); !page.empty())
					{
						run.last_topic = page.substr(0, 200);
						for (const auto& row : c.rows)
						{
							double v = 0.0;
							if (!row.send && read_payload(page, row.topic, v))
								receive(row.topic, v);
						}
					}
					for (int i = 0; i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (!row.send || row.channel.empty() || row.topic.empty() || !channel_value(row.channel, v))
							continue;
						const auto last = run.sent.find(i);
						if (last != run.sent.end() && last->second == v)
							continue;
						run.sent[i] = v;
						if (modbus)
							run.poller->write(row.topic, v);
						else
						{
							// {value} in the path takes the value; {on} takes on or off
							std::string path = row.topic;
							for (const auto& [key, text] : { std::pair<std::string, std::string>{ "{value}", figure(v) }, { "{on}", v > 0.5 ? "on" : "off" } })
								for (size_t at = path.find(key); at != std::string::npos; at = path.find(key, at + text.size()))
									path.replace(at, key.size(), text);
							run.poller->request(path);
						}
					}
					continue;
				}
				run.poller.reset();
				// started again when what the broker must know changes
				net::MqttClient::Settings settings;
				settings.host = c.host, settings.port = c.port;
				const auto found = _prefs.brokers.find(c.broker());
				if (found != _prefs.brokers.end())
					settings.user = found->second.user, settings.password = found->second.password;
				for (const auto& row : c.rows)
					if (!row.send && !row.topic.empty())
						settings.topics.push_back(row.topic);
				std::string signature = settings.host + "\n" + std::to_string(settings.port) + "\n" + c.client_id + "\n" + settings.user + "\n" + settings.password;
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
					for (int i = 0; i < (int)c.rows.size(); i++)
					{
						const auto& row = c.rows[i];
						double v = 0.0;
						if (row.send || row.channel.empty() || !net::MqttClient::matches(row.topic, topic) || !read_payload(payload, row.field, v))
							continue;
						_connection_values[row.channel] = v;
						shared.set(row.channel, json::Value::of(v));
						// a row that sends the same channel does not send back what has just come
						for (int k = 0; k < (int)c.rows.size(); k++)
							if (c.rows[k].send && c.rows[k].channel == row.channel)
								run.sent[k] = v;
					}
				}
				for (int i = 0; connected && i < (int)c.rows.size(); i++)
				{
					const auto& row = c.rows[i];
					double v = 0.0;
					if (!row.send || row.channel.empty() || row.topic.empty() || !channel_value(row.channel, v))
						continue;
					const auto last = run.sent.find(i);
					if (last != run.sent.end() && last->second == v)
						continue;
					run.sent[i] = v;
					const std::string value = row.words ? (v > 0.5 ? "ON" : "OFF") : figure(v);
					std::string payload = value;
					if (!row.field.empty())
					{
						json::Value object = json::Value::object();
						object.set(row.field, row.words ? json::Value::of(value) : json::Value::of(v));
						payload = json::dump(object, false);
					}
					run.client->publish(row.topic, payload, row.retain);
				}
			}
		for (auto it = _connections.begin(); it != _connections.end();)
			it = seen.count(it->first) ? std::next(it) : _connections.erase(it);
		for (const auto& [channel, v] : _connection_values)
			_fields.set_live(channel, v);
		if (!shared.members.empty())
			pyscript::set_values(json::dump(shared, false), false);
	}

	int App::connection_state(const model::ConnectionWidget& c) const
	{
		if (c.protocol == model::ConnectionWidget::Protocol::Gamepad)
			return glfwJoystickPresent(GLFW_JOYSTICK_1 + c.device) ? 2 : 3;
		const auto it = _connections.find(&c);
		if (c.protocol == model::ConnectionWidget::Protocol::Serial)
			return it == _connections.end() || !it->second.serial ? 0 : it->second.serial->is_open() ? 2 : 3;
		if (c.protocol == model::ConnectionWidget::Protocol::Midi)
		{
			if (it == _connections.end())
				return 0;
			const auto& run = it->second;
			const bool in = run.midi_in && run.midi_in->is_open(), out = run.midi_out && run.midi_out->is_open();
			return (c.midi_in.empty() || in) && (c.midi_out.empty() || out) && (in || out) ? 2 : 3;
		}
		if (!_connections_allowed)
			return -1;
		if (c.protocol == model::ConnectionWidget::Protocol::Modbus || c.protocol == model::ConnectionWidget::Protocol::Http)
		{
			if (it == _connections.end() || !it->second.poller)
				return 0;
			const auto s = it->second.poller->state();
			return s == net::Poller::State::Connected ? 2 : s == net::Poller::State::Failed ? 3 : s == net::Poller::State::Connecting ? 1 : 0;
		}
		if (it == _connections.end() || !it->second.client)
			return 0;
		return (int)it->second.client->state();
	}

	void App::connection_properties(model::ConnectionWidget& c)
	{
		label_row("PROP_CONNECTION_PROTOCOL");
		{
			const std::vector<std::string> protocols = { "MQTT", TR("CONNECTION_GAMEPAD"), "MIDI", TR("CONNECTION_SERIAL"), "Modbus TCP", "HTTP (Shelly, Tasmota...)" };
			int p = (int)c.protocol;
			if (w::combo("##protocol", protocols, p))
			{
				// the usual port of the new protocol, when the port was the usual one of the former
				using P = model::ConnectionWidget::Protocol;
				const int usual[] = { 1883, 0, 0, 0, 502, 80 };
				const int before = usual[(int)c.protocol];
				c.protocol = (P)p;
				if (usual[p] && (c.port == before || !before))
					c.port = usual[p];
				touch();
			}
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Gamepad)
		{
			gamepad_properties(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Midi)
		{
			midi_properties(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Serial)
		{
			serial_properties(c);
			return;
		}
		if (c.protocol == model::ConnectionWidget::Protocol::Modbus || c.protocol == model::ConnectionWidget::Protocol::Http)
		{
			poller_properties(c);
			return;
		}
		// the connections of a presentation start only once allowed, each time it is opened
		if (!_connections_allowed)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections_allowed = true;
			ImGui::Separator();
		}
		label_row("PROP_CONNECTION_HOST");
		if (w::input("##host", c.host, "192.168.1.10")) touch();
		label_row("PROP_CONNECTION_PORT");
		double port = c.port;
		if (w::number("##port", port, 0.2f, 1.0, 65535.0, "%.0f"))
			c.port = (int)port, touch();
		label_row("PROP_CONNECTION_ID");
		if (w::input("##client_id", c.client_id, TR("PROP_CONNECTION_ID_HINT"))) touch();

		// the credentials go to the preferences of this computer
		auto& broker = _prefs.brokers[c.broker()];
		label_row("PROP_CONNECTION_USER");
		if (w::input("##user", broker.user, ""))
			save_preferences();
		label_row("PROP_CONNECTION_PASSWORD");
		ImGui::SetNextItemWidth(-FLT_MIN);
		char password[256];
		std::snprintf(password, sizeof(password), "%s", broker.password.c_str());
		if (ImGui::InputText("##password", password, sizeof(password), ImGuiInputTextFlags_Password))
			broker.password = password, save_preferences();

		// where it stands
		w::row("");
		const int state = connection_state(c);
		const auto it = _connections.find(&c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 1 ? "CONNECTION_CONNECTING" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_STOPPED");
		if (state == 3 && it != _connections.end() && it->second.client)
			status += " " + it->second.client->error();
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : state == 3 ? ImVec4(0.95f, 0.4f, 0.35f, 1.0f) : ImVec4(0.9f, 0.7f, 0.3f, 1.0f), "%s", status.c_str());
		if (it != _connections.end() && !it->second.last_topic.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", (it->second.last_topic + " : " + it->second.last_payload).c_str());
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
			if (w::input("##topic", row.topic, row.send ? "zigbee2mqtt/lamp/set" : "zigbee2mqtt/sensor")) touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, touch();
			label_row("PROP_CHANNEL");
			if (w::input("##channel", row.channel, TR("PROP_CHANNEL_HINT"))) touch();
			label_row("PROP_CONNECTION_FIELD");
			if (w::input("##field", row.field, row.send ? "state" : "temperature")) touch();
			if (row.send)
			{
				label_row("PROP_CONNECTION_WORDS");
				if (ImGui::Checkbox("##words", &row.words)) touch();
				label_row("PROP_CONNECTION_RETAIN");
				if (ImGui::Checkbox("##retain", &row.retain)) touch();
			}
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_ROW")))
		{
			model::ConnectionWidget::Row row;
			row.channel = new_channel_name("mqtt");
			c.rows.push_back(row);
			touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) touch();
		label_row("PROP_BLOCK_SHOWN");
		if (ImGui::Checkbox("##connection_shown", &c.shown)) touch();
	}

	// A joystick or a gamepad of this computer: which one, then a row per input, filled by moving that input
	void App::gamepad_properties(model::ConnectionWidget& c)
	{
		label_row("PROP_CONNECTION_DEVICE");
		std::vector<std::string> devices;
		for (int i = 0; i < 16; i++)
		{
			const char* name = glfwJoystickPresent(GLFW_JOYSTICK_1 + i) ? glfwGetJoystickName(GLFW_JOYSTICK_1 + i) : nullptr;
			devices.push_back(std::to_string(i + 1) + "  " + (name ? name : TR("CONNECTION_NO_DEVICE")));
		}
		if (w::combo("##device", devices, c.device))
			touch();
		w::row("");
		const bool present = glfwJoystickPresent(GLFW_JOYSTICK_1 + c.device);
		ImGui::TextColored(present ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s",
			TR(present ? (glfwJoystickIsGamepad(GLFW_JOYSTICK_1 + c.device) ? "CONNECTION_GAMEPAD_READY" : "CONNECTION_JOYSTICK_READY") : "CONNECTION_PLUG_DEVICE"));

		ImGui::SeparatorText(TR("PROP_CONNECTION_INPUTS"));
		const std::string moving = moving_input(c.device);
		int remove = -1;
		for (int i = 0; i < (int)c.rows.size(); i++)
		{
			auto& row = c.rows[i];
			ImGui::PushID(i);
			label_row("PROP_CONNECTION_INPUT");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() * 2.0f - ImGui::GetStyle().ItemSpacing.x * 2.0f);
			if (w::input("##input", row.topic, "left_x")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_INPUT_TIP"));
			ImGui::SameLine();
			// learn: the next input moved fills the row
			const bool learning = _gamepad_learn == i;
			if (learning)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
			if (ImGui::Button("?", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				_gamepad_learn = learning ? -1 : i;
			if (learning)
				ImGui::PopStyleColor();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_LEARN_TIP"));
			if (learning && !moving.empty())
				row.topic = moving, _gamepad_learn = -1, touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			if (channel_rows(row.channel, true))
				touch();
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _gamepad_learn = -1, touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_INPUT")))
		{
			model::ConnectionWidget::Row row;
			row.channel = new_channel_name("pad");
			c.rows.push_back(row);
			_gamepad_learn = (int)c.rows.size() - 1;
			touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) touch();
		label_row("PROP_BLOCK_SHOWN");
		if (ImGui::Checkbox("##connection_shown", &c.shown)) touch();
	}

	// MIDI ports of this computer: an input, an output, then a row per message, filled by the next message received
	void App::midi_properties(model::ConnectionWidget& c)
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
				name = current == 0 ? "" : ports[current - 1], touch();
		};
		port_combo("PROP_CONNECTION_MIDI_IN", "##midi_in", c.midi_in, net::midi::inputs());
		port_combo("PROP_CONNECTION_MIDI_OUT", "##midi_out", c.midi_out, net::midi::outputs());
		w::row("");
		const int state = connection_state(c);
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", TR(state == 2 ? "CONNECTION_CONNECTED" : "CONNECTION_MIDI_CHOOSE"));
		const auto it = _connections.find(&c);
		const std::string last = it != _connections.end() ? it->second.last_topic : std::string();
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
			if (w::input("##message", row.topic, "cc7")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_MESSAGE_TIP"));
			ImGui::SameLine();
			// learn: the next message received fills the row
			const bool learning = _gamepad_learn == i;
			if (learning)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
			if (ImGui::Button("?", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				_gamepad_learn = learning ? -1 : i, _midi_learn_from = last;
			if (learning)
				ImGui::PopStyleColor();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_MIDI_LEARN_TIP"));
			if (learning && !last.empty() && last != _midi_learn_from)
				row.topic = last, _gamepad_learn = -1, touch();
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, touch();
			if (channel_rows(row.channel, !row.send))
				touch();
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), _gamepad_learn = -1, touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_MESSAGE")))
		{
			model::ConnectionWidget::Row row;
			row.channel = new_channel_name("midi");
			c.rows.push_back(row);
			_gamepad_learn = (int)c.rows.size() - 1, _midi_learn_from = last;
			touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) touch();
		label_row("PROP_BLOCK_SHOWN");
		if (ImGui::Checkbox("##connection_shown", &c.shown)) touch();
	}

	// A serial port of this computer: which one and its speed, then a row per value of its lines
	void App::serial_properties(model::ConnectionWidget& c)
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
				c.serial_port = current == 0 ? "" : ports[current - 1], touch();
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
				c.baud = speeds[current], touch();
		}
		w::row("");
		const int state = connection_state(c);
		const auto it = _connections.find(&c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_SERIAL_CHOOSE");
		if (state == 3 && it != _connections.end() && it->second.serial)
			status += " " + it->second.serial->error();
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", status.c_str());
		const std::string last = it != _connections.end() ? it->second.last_topic : std::string();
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
			if (w::input("##name", row.topic, "temperature")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_SERIAL_NAME_TIP"));
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, touch();
			if (channel_rows(row.channel, !row.send))
				touch();
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), touch();
		// the names of the last line, each one a row away
		std::vector<std::string> names;
		for (const auto& [name, v] : serial_values(last))
			if (std::none_of(c.rows.begin(), c.rows.end(), [&](const auto& r) { return r.topic == name; }))
				names.push_back(name);
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.topic = names.empty() ? "" : names[0];
			row.channel = new_channel_name(names.empty() ? "serial" : names[0] + "_");
			c.rows.push_back(row);
			touch();
		}
		ImGui::SetItemTooltip("%s", TR("BTN_CONNECTION_ADD_VALUE_TIP"));
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) touch();
		label_row("PROP_BLOCK_SHOWN");
		if (ImGui::Checkbox("##connection_shown", &c.shown)) touch();
	}

	// Modbus TCP or HTTP: the device, how often it is asked, then a row per point or per value of its page
	void App::poller_properties(model::ConnectionWidget& c)
	{
		const bool modbus = c.protocol == model::ConnectionWidget::Protocol::Modbus;
		if (!_connections_allowed)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 190, 90, 255));
			ImGui::TextWrapped("%s", TR("CONNECTION_BLOCKED"));
			ImGui::PopStyleColor();
			if (ImGui::Button(TR("BTN_ALLOW_CONNECTIONS")))
				_connections_allowed = true;
			ImGui::Separator();
		}
		label_row("PROP_CONNECTION_HOST");
		if (w::input("##host", c.host, "192.168.1.20")) touch();
		label_row("PROP_CONNECTION_PORT");
		double port = c.port;
		if (w::number("##port", port, 0.2f, 1.0, 65535.0, "%.0f"))
			c.port = (int)port, touch();
		if (modbus)
		{
			label_row("PROP_CONNECTION_UNIT");
			double unit = c.unit;
			if (w::number("##unit", unit, 0.1f, 0.0, 255.0, "%.0f"))
				c.unit = (int)unit, touch();
		}
		else
		{
			label_row("PROP_CONNECTION_PATH");
			if (w::input("##path", c.path, "/rpc/Switch.GetStatus?id=0")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONNECTION_PATH_TIP"));
		}
		label_row("PROP_CONNECTION_PERIOD");
		if (w::number("##period", c.period, 0.02f, 0.1, 3600.0, "%.1f s")) touch();

		w::row("");
		const int state = connection_state(c);
		const auto it = _connections.find(&c);
		std::string status = TR(state == 2 ? "CONNECTION_CONNECTED" : state == 1 ? "CONNECTION_CONNECTING" : state == 3 ? "CONNECTION_FAILED" : "CONNECTION_STOPPED");
		if (it != _connections.end() && it->second.poller && !it->second.poller->error().empty() && state != 1)
			status += "  " + it->second.poller->error();
		ImGui::TextColored(state == 2 ? ImVec4(0.3f, 0.8f, 0.5f, 1.0f) : state == 3 ? ImVec4(0.95f, 0.4f, 0.35f, 1.0f) : ImVec4(0.9f, 0.7f, 0.3f, 1.0f), "%s", status.c_str());
		if (!modbus && it != _connections.end() && !it->second.last_topic.empty())
		{
			w::row("");
			ImGui::TextDisabled("%s", it->second.last_topic.c_str());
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
			if (w::input("##topic", row.topic, modbus ? "hr100" : row.send ? "/relay/0?turn={on}" : "apower")) touch();
			ImGui::SetItemTooltip("%s", TR(modbus ? "PROP_CONNECTION_POINT_TIP" : row.send ? "PROP_CONNECTION_HTTP_SEND_TIP" : "PROP_CONNECTION_HTTP_FIELD_TIP"));
			ImGui::SameLine();
			if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				remove = i;
			label_row("PROP_CONNECTION_DIRECTION");
			int direction = row.send ? 1 : 0;
			if (w::combo("##direction", directions, direction))
				row.send = direction == 1, touch();
			if (channel_rows(row.channel, !row.send))
				touch();
			if (modbus && !row.topic.empty())
			{
				net::Poller::Point point;
				if (!net::Poller::parse_point(row.topic, point) || (row.send && point.function != 1 && point.function != 3))
				{
					w::row("");
					ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", TR(row.send ? "CONNECTION_MODBUS_NOT_WRITABLE" : "CONNECTION_MODBUS_BAD_POINT"));
				}
			}
			ImGui::Spacing();
			ImGui::PopID();
		}
		if (remove >= 0)
			c.rows.erase(c.rows.begin() + remove), touch();
		if (ImGui::Button(TR("BTN_CONNECTION_ADD_VALUE")))
		{
			model::ConnectionWidget::Row row;
			row.topic = modbus ? "hr" + std::to_string(c.rows.size()) : "";
			row.channel = new_channel_name(modbus ? "modbus" : "http");
			c.rows.push_back(row);
			touch();
		}
		ImGui::Separator();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##connection_label", c.label, "")) touch();
		label_row("PROP_BLOCK_SHOWN");
		if (ImGui::Checkbox("##connection_shown", &c.shown)) touch();
	}
}
