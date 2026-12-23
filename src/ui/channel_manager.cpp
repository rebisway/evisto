// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks of calculation: at each frame each block reads its inputs and writes its output channel. The outputs go to the
// fields (texts, instruments, conditions) and, while a script runs, to ui.shared, where the scripts read them. They are
// never saved: a block starts again from its first value when the presentation is opened.

#include "ui/channel_manager.h"
#include "model/presentation.h"
#include "imgui.h"
#include <map>
#include <cstdlib>
#include "script/pyscript.h"
#include "model/formula.h"
#include <algorithm>
#include <deque>
#include <tuple>
#include <cmath>
#include <cctype>
#include <random>
#include <functional>
#include <set>

namespace ui
{
	namespace
	{
		constexpr double pi = 3.14159265358979;

		// Compare actual values without rounding numbers for display or JSON serialization.
		bool same_value(const json::Value& a, const json::Value& b)
		{
			if (a.type != b.type)
				return false;
			switch (a.type)
			{
			case json::Value::Null: return true;
			case json::Value::Bool: return a.boolean == b.boolean;
			case json::Value::Number: return a.number == b.number || (std::isnan(a.number) && std::isnan(b.number));
			case json::Value::String: return a.string == b.string;
			case json::Value::Array: return std::equal(a.items.begin(), a.items.end(), b.items.begin(), b.items.end(), same_value);
			case json::Value::Object:
				return std::equal(a.members.begin(), a.members.end(), b.members.begin(), b.members.end(), [](const auto& x, const auto& y) {
					return x.first == y.first && same_value(x.second, y.second);
				});
			}
			return false;
		}
	}

	struct ChannelManager::Simulation
	{
		struct BlockState
		{
			double out = 0.0, since = 0.0, integral = 0.0, error = 0.0, step = 0.0, held = 0.0;
			double speed = 0.0;							// pendulum, spring: the derivative of `out`
			int flip_op = -1;
			bool initial_q = false;
			bool last_high = false, started = false, running = false;	// running: a stopwatch started by a press
		};
		std::map<const void*, BlockState> _block_state;
		struct GearState { double angle = 0.0; int frame = -1; };
		std::map<const void*, GearState> _gear_state;
		struct WireActivity
		{
			json::Value value;
			bool present = false;
			double changed = -1.0;
		};
		std::map<std::string, WireActivity> _wire_activity;
		std::deque<media::audio::MidiEvent> midi_events;
		uint64_t midi_serial = 0;
		std::set<std::tuple<uintptr_t, std::string, int, int>> midi_held;
		std::set<std::tuple<uintptr_t, std::string, int>> midi_sources;
		std::map<std::string, double> midi_activity, audio_activity;
	};

	ChannelManager::ChannelManager() : _simulation(std::make_unique<Simulation>()) {}
	ChannelManager::~ChannelManager() = default;

	void ChannelManager::reset()
	{
		set_shared_start("");
		_fields = model::Fields();
		invalidate();
		_simulation->_block_state.clear();
		_simulation->_gear_state.clear();
		clear_wire_activity();
		_simulation->midi_events.clear();
		_simulation->midi_serial = 0;
		_simulation->midi_held.clear();
		_simulation->midi_sources.clear();
		_simulation->midi_activity.clear();
	}

	void ChannelManager::set_shared_start(const std::string& value)
	{
		_shared_start = value;
		pyscript::set_shared(value);
	}

	bool ChannelManager::write(const json::Value& values, bool saved)
	{
		const bool running = pyscript::set_values(json::dump(values, false), saved);
		_fields.write(values, saved);
		if (!running)
			set_shared_start(_fields.shared_json());
		return running;
	}

	void ChannelManager::set_live(const std::string& name, double value)
	{
		if (model::Fields::constant(name))
			return;
		write(json::Value::object().set(name, json::Value::of(value)), false);
	}

	void ChannelManager::sync()
	{
		std::string data, shared;
		if (pyscript::values(data, shared))
			_fields.set(data, shared);
	}

	void ChannelManager::midi_event(const std::string& bus, const void* owner, std::array<unsigned char, 3> bytes)
	{
		if (bus.empty()) return;
		auto& s = *_simulation;
		const uintptr_t source = reinterpret_cast<uintptr_t>(owner);
		const int kind = bytes[0] & 0xF0, channel = bytes[0] & 15, note = bytes[1] & 127;
		s.midi_events.push_back({ bus, source, bytes, ++s.midi_serial });
		if (s.midi_events.size() > 8192) s.midi_events.pop_front();
		s.midi_activity[bus] = ImGui::GetTime();
		s.midi_sources.emplace(source, bus, channel);
		const auto key = std::make_tuple(source, bus, channel, note);
		if (kind == 0x90 && bytes[2]) s.midi_held.insert(key);
		else if (kind == 0x80 || kind == 0x90) s.midi_held.erase(key);
		else if (kind == 0xB0 && (note == 120 || note == 123))
			std::erase_if(s.midi_held, [&](const auto& k) { return std::get<0>(k) == source && std::get<1>(k) == bus && std::get<2>(k) == channel; });
	}

	uint64_t ChannelManager::midi_serial() const { return _simulation->midi_serial; }

	std::vector<media::audio::MidiEvent> ChannelManager::midi_since(uint64_t& serial) const
	{
		std::vector<media::audio::MidiEvent> events;
		if (serial != _simulation->midi_serial)
			for (const auto& e : _simulation->midi_events) if (e.serial > serial) events.push_back(e);
		serial = _simulation->midi_serial;
		return events;
	}

	void ChannelManager::midi_release(const void* owner)
	{
		const uintptr_t source = reinterpret_cast<uintptr_t>(owner);
		std::vector<std::tuple<uintptr_t, std::string, int>> channels;
		for (const auto& key : _simulation->midi_sources) if (std::get<0>(key) == source) channels.push_back(key);
		for (const auto& [id, bus, channel] : channels)
		{
			midi_event(bus, owner, { (unsigned char)(0xB0 | channel), 64, 0 });
			midi_event(bus, owner, { (unsigned char)(0xB0 | channel), 123, 0 });
		}
		std::erase_if(_simulation->midi_sources, [&](const auto& key) { return std::get<0>(key) == source; });
	}

	std::vector<int> ChannelManager::midi_notes(const std::string& bus) const
	{
		std::vector<int> result;
		for (const auto& [source, name, channel, note] : _simulation->midi_held) if (name == bus) result.push_back(note);
		return result;
	}

	float ChannelManager::midi_activity(const std::string& bus, double now, double duration) const
	{
		const auto it = _simulation->midi_activity.find(bus);
		return it == _simulation->midi_activity.end() ? 0.0f : (float)std::clamp(1.0 - (now - it->second) / duration, 0.0, 1.0);
	}

	float ChannelManager::audio_activity(const std::string& bus, float level, double now, double duration)
	{
		if (level > 0.0001f) _simulation->audio_activity[bus] = now;
		const auto it = _simulation->audio_activity.find(bus);
		return it == _simulation->audio_activity.end() ? 0.0f : (float)std::clamp(1.0 - (now - it->second) / duration, 0.0, 1.0);
	}

	void ChannelManager::clear_wire_activity()
	{
		_simulation->_wire_activity.clear();
		_simulation->audio_activity.clear();
		_simulation->midi_activity.clear();
	}

	float ChannelManager::wire_activity(const std::string& name, double now, double duration)
	{
		const json::Value* value = _fields.value(name);
		auto [it, first] = _simulation->_wire_activity.try_emplace(name);
		auto& state = it->second;
		if (first || state.present != (value != nullptr) || (value && !same_value(state.value, *value)))
		{
			state.present = value != nullptr;
			state.value = value ? *value : json::Value();
			// The current value establishes the baseline when a channel first appears.
			if (!first)
				state.changed = now;
		}
		if (state.changed < 0.0)
			return 0.0f;
		return (float)std::clamp(1.0 - (now - state.changed) / duration, 0.0, 1.0);
	}

	bool ChannelManager::refresh_due(double now)
	{
		if (_fields_time >= 0.0 && now - _fields_time <= 0.1)
			return false;
		_fields_time = now;
		return true;
	}

	bool ChannelManager::active(const model::Widget& widget) const
	{
		return _fields.holds(widget.enabled_if);
	}

	// A number, a boolean (0 or 1) or a text that reads as a number
	bool ChannelManager::number(const std::string& name, double& out) const
	{
		const json::Value* v = _fields.value(name);
		if (!v)
			return false;
		switch (v->type)
		{
		case json::Value::Number: out = v->number; return true;
		case json::Value::Bool: out = v->boolean ? 1.0 : 0.0; return true;
		case json::Value::String:
		{
			char* end = nullptr;
			const double d = std::strtod(v->string.c_str(), &end);
			if (end == v->string.c_str())
				return false;
			out = d;
			return true;
		}
		default: return false;
		}
	}

	void ChannelManager::refresh(const model::Presentation& presentation, const std::string& fallback_data)
	{
		std::string data, shared;
		// before any script runs: the values saved with the presentation
		if (!pyscript::values(data, shared))
			data = fallback_data, shared = _shared_start;
		_fields.set(data, shared);
		json::Value defaults = json::Value::object();
		std::vector<std::string> declared;
		auto add = [&](const std::string& name) {
			if (!name.empty())
				declared.push_back(name);
		};
		auto add_trimmed = [&](const std::string& name) {
			const size_t first = name.find_first_not_of(" \t"), last = name.find_last_not_of(" \t");
			if (first != std::string::npos)
				add(name.substr(first, last - first + 1));
		};
		// Conditions and text substitutions also refer to channels, even if they have no producer yet.
		auto condition = [&](const std::string& text) {
			const size_t first = text.find_first_not_of(" \t");
			if (first == std::string::npos)
				return;
			const size_t name = first + (text[first] == '!');
			const size_t end = text.find_first_of("=<>!", name);
			add_trimmed(text.substr(name, end == std::string::npos ? end : end - name));
		};
		auto substitutions = [&](const std::string& text) {
			for (size_t open = text.find("{{"); open != std::string::npos; open = text.find("{{", open))
			{
				const size_t close = text.find("}}", open + 2);
				if (close == std::string::npos)
					break;
				const size_t end = std::min(close, text.find_first_of("|:", open + 2));
				add_trimmed(text.substr(open + 2, end - open - 2));
				open = close + 2;
			}
		};
		for (const auto& project : presentation.projects) if (!project.channel_prefix.empty())
			for (const char* suffix : {"progress","remaining","late","work","milestones"}) add(project.channel_prefix+"_"+suffix);
		for (const auto& slide : presentation.slides)
			for (const auto& w : slide.widgets)
			{
				condition(w->visible_if);
				condition(w->enabled_if);
				switch (w->type())
				{
				case model::WidgetType::Form:
					for (const model::FormWidget::Field& f : static_cast<const model::FormWidget&>(*w).fields)
						if (f.kind != model::FormWidget::Field::Kind::Copy && !f.name.empty())
							defaults.set(f.name, f.initial());
					break;
				case model::WidgetType::Algorithm:
				{
					const auto& a = static_cast<const model::AlgorithmWidget&>(*w);
					add(a.output); add(a.left_channel); add(a.right_channel);
					for (const std::string* expression : {&a.left,&a.right,&a.argument,&a.return_value,&a.increment})
						for (size_t i = 0; i < expression->size(); ++i)
							if ((*expression)[i] == '$')
							{
								const size_t first = ++i;
								while (i < expression->size() && (std::isalnum((unsigned char)(*expression)[i]) || (*expression)[i] == '_' || (*expression)[i] == '.')) ++i;
								if (i > first) add(expression->substr(first,i-first));
								if (i == expression->size()) break;
								--i;
							}
					break;
				}
				case model::WidgetType::Script:
				{
					const auto& script = static_cast<const model::ScriptWidget&>(*w);
					const auto& channels = pyscript::registered_channels(w.get(), script.code);
					declared.insert(declared.end(), channels.inputs.begin(), channels.inputs.end());
					declared.insert(declared.end(), channels.outputs.begin(), channels.outputs.end());
					break;
				}
				case model::WidgetType::Control:
				{
					const auto& c = static_cast<const model::ControlWidget&>(*w);
					if (!c.channel.empty())
						defaults.set(c.channel, json::Value::of(c.value));
					add(c.channel_y);
					if (c.kind == model::ControlWidget::Kind::Mixer)
						for (const auto& name : c.options)
							add(name);
					break;
				}
				case model::WidgetType::Instrument:
				{
					const auto& instrument = static_cast<const model::InstrumentWidget&>(*w);
					add(instrument.channel);
					add(instrument.channel_y);
					break;
				}
				case model::WidgetType::Block:
				{
					const auto& block = static_cast<const model::BlockWidget&>(*w);
					add(block.output);
					if (block.kind == model::BlockWidget::Kind::FlipFlop) add(block.output_not);
					if (block.bit_register()) for (const auto& name : block.bit_outputs) add(name);
					for (int i = 0; block.kind != model::BlockWidget::Kind::Generator && i < block.input_count(); i++)
						add(block.inputs[i].channel);
					break;
				}
				case model::WidgetType::Speaker:
				{
					const auto& speaker = static_cast<const model::SpeakerWidget&>(*w);
					add(speaker.gate);
					if (speaker.source != model::SpeakerWidget::Source::File && speaker.source != model::SpeakerWidget::Source::Bus) add(speaker.pitch);
					add(speaker.volume_channel);
					break;
				}
				case model::WidgetType::Audio:
				{
					auto& audio = static_cast<model::AudioWidget&>(*w);
					for (int i = 0; i < audio.input_count(); i++) if (audio.input_type(i) == model::PortType::Control) add(audio.input_channel(i));
					break;
				}
				case model::WidgetType::TruthTable:
				{
					const auto& table = static_cast<const model::TruthTableWidget&>(*w);
					for (const auto& name : table.inputs) add(name);
					for (const auto& name : table.outputs) add(name);
					break;
				}
				case model::WidgetType::Gear:
				{
					const auto& gear = static_cast<const model::GearWidget&>(*w);
					add(gear.mesh.empty() ? gear.channel : gear.mesh);
					add(gear.output);
					break;
				}
				case model::WidgetType::Connection:
					for (const auto& row : static_cast<const model::ConnectionWidget&>(*w).rows)
						add(row.channel);
					break;
				case model::WidgetType::Text:
					substitutions(static_cast<const model::TextWidget&>(*w).markdown);
					break;
				case model::WidgetType::Shape:
					substitutions(static_cast<const model::ShapeWidget&>(*w).text);
					break;
				case model::WidgetType::Qr:
					substitutions(static_cast<const model::QrWidget&>(*w).text);
					break;
				default: break;
				}
			}
		_fields.set_defaults(std::move(defaults));
		_fields.set_declared(std::move(declared));
	}

	void ChannelManager::update_blocks(const model::Presentation& presentation)
	{
		using Kind = model::BlockWidget::Kind;
		const double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);	// a long frame does not make a jump
		const double now = ImGui::GetTime();
		static std::mt19937 random(12345);
		std::set<const void*> seen;

		for (const auto& slide : presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() == model::WidgetType::TruthTable)
				{
					auto& table = static_cast<model::TruthTableWidget&>(*widget);
					int row = 0;
					for (const auto& name : table.inputs)
					{
						double value = 0.0;
						number(name, value);
						row = (row << 1) | (value != 0.0);
					}
					table.active_row = active(table) ? row : -1;
					const int bits = table.active_row >= 0 ? table.result(row) : 0;
					for (int i = 0; i < (int)table.outputs.size(); i++)
						if (!table.outputs[i].empty()) set_live(table.outputs[i], double((bits >> i) & 1));
					continue;
				}
				if (widget->type() != model::WidgetType::Block)
					continue;
				const auto& b = static_cast<const model::BlockWidget&>(*widget);
				if (b.sequential()) continue;
				seen.insert(&b);
				Simulation::BlockState& s = _simulation->_block_state[&b];
				if (s.flip_op >= 0) s = Simulation::BlockState();
				if (!active(b))
				{
					s = Simulation::BlockState();
					if (!b.output.empty()) set_live(b.output, 0.0);
					continue;
				}
				auto in = [&](int i) {
					double v = b.inputs[i].value;
					if (!b.inputs[i].channel.empty())
						number(b.inputs[i].channel, v);
					return v;
				};
				const double a = b.input_count() > 0 ? in(0) : 0.0, c = b.input_count() > 1 ? in(1) : 0.0;
				const bool high = a != 0.0, rising = high && !s.last_high;
				double out = s.out;
				switch (b.kind)
				{
				case Kind::Generator:
				{
					// sine, square, triangle, saw, random (a new value each period)
					const double phase = std::fmod(now / b.period, 1.0);
					double wave = 0.0;
					switch (b.op)
					{
					case 1: wave = phase < 0.5 ? 1.0 : -1.0; break;
					case 2: wave = phase < 0.5 ? phase * 4.0 - 1.0 : 3.0 - phase * 4.0; break;
					case 3: wave = phase * 2.0 - 1.0; break;
					case 4:
						if (!s.started || std::floor(now / b.period) != s.step)
							s.step = std::floor(now / b.period), s.held = std::uniform_real_distribution<double>(-1.0, 1.0)(random);
						wave = s.held;
						break;
					default: wave = std::sin(phase * 2.0 * pi); break;
					}
					out = b.offset + b.amplitude * wave;
					break;
				}
				case Kind::Compare:
					// on above threshold + hysteresis / 2, off below threshold - hysteresis / 2
					if (a > b.threshold + b.hysteresis * 0.5)
						out = 1.0;
					else if (a < b.threshold - b.hysteresis * 0.5)
						out = 0.0;
					break;
				case Kind::Logic:
				{
					const bool x = high, y = c != 0.0;
					out = model::logic_value(b.op, x, y) ? 1.0 : 0.0;
					break;
				}
				case Kind::Relay:
					out = ((c != 0.0) != (b.op == 1)) ? a : 0.0;
					break;
				case Kind::Math:
					switch (b.op)
					{
					case 1: out = a - c; break;
					case 2: out = a * c; break;
					case 3: out = c != 0.0 ? a / c : 0.0; break;
					case 4: out = std::min(a, c); break;
					case 5: out = std::max(a, c); break;
					case 6: out = std::fabs(a); break;
					default: out = a + c; break;
					}
					break;
				case Kind::Timer:
					switch (b.op)
					{
					case 1:												// pulse: 1 for the duration after A rises
						if (rising)
							s.since = now;
						out = s.started && now - s.since < b.period && s.since > 0.0 ? 1.0 : 0.0;
						break;
					case 2:												// blinker while A is on
						out = high && std::fmod(now / b.period, 1.0) < 0.5 ? 1.0 : 0.0;
						break;
					default:											// on delay: 1 once A has been on for the duration
						if (rising || !s.started)
							s.since = now;
						out = high && now - s.since >= b.period ? 1.0 : 0.0;
						break;
					}
					break;
				case Kind::Smooth:
					out = s.started ? s.out + (a - s.out) * std::min(1.0, dt / b.period) : a;
					break;
				case Kind::Integrator:
					out = c != 0.0 ? 0.0 : std::clamp(s.out + a * b.gain * dt, std::min(b.min, b.max), std::max(b.min, b.max));
					break;
				case Kind::Counter:
					out = c != 0.0 ? 0.0 : s.out + (rising && s.started ? 1.0 : 0.0);
					break;
				case Kind::Pid:
				{
					// the integral stops growing while the output is at a limit (anti-windup)
					const double error = a - c;
					const double derivative = s.started && dt > 0.0 ? (error - s.error) / dt : 0.0;
					const double lo = std::min(b.min, b.max), hi = std::max(b.min, b.max);
					const double integral = s.integral + error * dt;
					const double raw = b.kp * error + b.ki * integral + b.kd * derivative;
					out = std::clamp(raw, lo, hi);
					if (raw == out)
						s.integral = integral;
					s.error = error;
					break;
				}
				case Kind::Formula:
				{
					// a text that cannot be read keeps the last value
					const double third = in(2);
					double v = 0.0;
					if (model::formula::evaluate(b.formula, { { "a", a }, { "b", c }, { "c", third }, { "t", now }, { "dt", dt }, { "out", s.out } }, v))
						out = v;
					break;
				}
				case Kind::Pendulum:
				{
					// theta'' = -g/L sin(theta) - D theta', in small steps for a steady swing
					const double length = std::max(a, 0.01), damping = std::max(c, 0.0);
					const bool release = in(2) != 0.0 && !s.running;
					s.running = in(2) != 0.0;
					double theta = s.started && !release ? s.out * pi / 180.0 : b.amplitude * pi / 180.0;
					if (!s.started || release)
						s.speed = 0.0;
					for (int k = 0; k < 8; k++)
					{
						const double h = dt / 8.0;
						s.speed += (-9.81 / length * std::sin(theta) - damping * s.speed) * h;
						theta += s.speed * h;
					}
					out = std::remainder(theta * 180.0 / pi, 360.0);
					break;
				}
				case Kind::Spring:
				{
					// M x'' = -K x - D x', the position from its rest
					const double k = std::max(a, 0.0), mass = std::max(c, 0.001), damping = std::max(in(2), 0.0);
					double x = s.started ? s.out : b.amplitude;
					if (!s.started)
						s.speed = 0.0;
					for (int n = 0; n < 8; n++)
					{
						const double h = dt / 8.0;
						s.speed += (-k * x - damping * s.speed) / mass * h;
						x += s.speed * h;
					}
					out = x;
					break;
				}
				case Kind::FlipFlop:
				case Kind::ShiftRegister:
				case Kind::BinaryCounter: break; // evaluated together below
				case Kind::Stopwatch:
					// counts while A is on, or from a press on A to the next one; R brings it back to 0
					if (b.op == 1 && rising && s.started)
						s.running = !s.running;
					out = c != 0.0 ? 0.0 : s.out + ((b.op == 1 ? s.running : high) ? dt : 0.0);
					break;
				}
				if (!std::isfinite(out))
					out = 0.0;
				s.out = out;
				s.last_high = high;
				s.started = true;
				if (!b.output.empty())
					set_live(b.output, out);
			}
		// Sample every sequential component before publishing any of their outputs. A common clock thus advances
		// a synchronous circuit by exactly one state, regardless of the ordering of its widgets.
		struct ClockOutput { const model::BlockWidget* block; bool enabled; unsigned value; };
		std::vector<ClockOutput> clock_outputs;
		for (const auto& slide : presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() != model::WidgetType::Block) continue;
				const auto& b = static_cast<const model::BlockWidget&>(*widget);
				if (!b.sequential()) continue;
				seen.insert(&b);
				Simulation::BlockState& s = _simulation->_block_state[&b];
				const bool enabled = active(b);
				if (!enabled)
				{
					s = Simulation::BlockState();
					clock_outputs.push_back({ &b, false, 0 });
					continue;
				}
				auto high = [&](int i) {
					double value = b.inputs[i].value;
					if (!b.inputs[i].channel.empty()) number(b.inputs[i].channel, value);
					return value != 0.0;
				};
				const bool clock = b.clock_input() >= 0 && high(b.clock_input());
				const int operation = b.bit_register() ? (b.kind == Kind::ShiftRegister ? 4 : 5) : b.op;
				if (!s.started || s.flip_op != operation || s.initial_q != b.initial_q)
				{
					s = Simulation::BlockState();
					s.out = !b.bit_register() && b.initial_q;
					s.initial_q = b.initial_q;
					s.flip_op = operation;
					s.last_high = clock;
					s.started = true;
				}
				if (b.bit_register())
				{
					const unsigned mask = (1u << b.bit_outputs.size()) - 1u;
					unsigned value = (unsigned)s.out & mask;
					if (high(2)) value = 0;
					else if (clock && !s.last_high)
					{
						if (b.kind == Kind::ShiftRegister) value = ((value << 1) | (high(0) ? 1u : 0u)) & mask;
						else if (high(0)) value = (value + 1u) & mask;
					}
					s.out = value;
					s.last_high = clock;
					clock_outputs.push_back({ &b, true, value });
					continue;
				}
				bool q = s.out != 0.0;
				if (high(b.input_count() - 1)) q = false; // asynchronous, reset has priority
				else if (b.op == 0)
					q = high(0) || q;
				else if (clock && !s.last_high)
				{
					if (b.op == 1) q = high(0);
					else if (b.op == 2) q = (high(0) && !q) || (!high(1) && q);
					else if (high(0)) q = !q;
				}
				s.out = q;
				s.last_high = clock;
				clock_outputs.push_back({ &b, true, q ? 1u : 0u });
			}
		for (const auto& state : clock_outputs)
		{
			const auto& b = *state.block;
			if (!b.output.empty()) set_live(b.output, state.value);
			if (b.bit_register())
			{
				for (int i = 0; i < (int)b.bit_outputs.size(); i++)
					if (!b.bit_outputs[i].empty()) set_live(b.bit_outputs[i], (state.value >> i) & 1u);
			}
			else if (!b.output_not.empty()) set_live(b.output_not, state.enabled && !state.value ? 1.0 : 0.0);
		}
		// the blocks removed leave their state
		for (auto it = _simulation->_block_state.begin(); it != _simulation->_block_state.end();)
			it = seen.count(it->first) ? std::next(it) : _simulation->_block_state.erase(it);
	}

	double ChannelManager::block_output(const model::BlockWidget& b) const
	{
		const auto it = _simulation->_block_state.find(&b);
		return it == _simulation->_block_state.end() ? 0.0 : it->second.out;
	}
}

namespace ui
{
	// The gears: one that turns by itself moves by its speed; one that meshes takes the angle of the other one, the other
	// way and at the ratio of their teeth, so that its teeth fall between those of the other one
	void ChannelManager::update_gears(const model::Presentation& presentation)
	{
		const double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);
		std::set<const void*> seen;
		for (const auto& slide : presentation.slides)
		{
			const auto& widgets = slide.widgets;
			// the angle of a gear, after the one it meshes with (depth: a loop of gears stops)
			std::function<double(const model::GearWidget&, int)> angle = [&](const model::GearWidget& g, int depth) -> double {
				Simulation::GearState& s = _simulation->_gear_state[&g];
				if (s.frame == ImGui::GetFrameCount())
					return s.angle;
				s.frame = ImGui::GetFrameCount();
				if (!active(g))
					return s.angle;
				const model::GearWidget* driver = nullptr;
				for (const auto& w : widgets)
					if (!g.mesh.empty() && w.get() != &g && w->type() == model::WidgetType::Gear && static_cast<const model::GearWidget&>(*w).output == g.mesh)
						driver = static_cast<const model::GearWidget*>(w.get());
				if (driver && depth < 32)
				{
					const double pi = 3.14159265358979;
					const double a1 = angle(*driver, depth + 1);
					const double dx = (g.frame.x + g.frame.w * 0.5) - (driver->frame.x + driver->frame.w * 0.5);
					const double dy = (g.frame.y + g.frame.h * 0.5) - (driver->frame.y + driver->frame.h * 0.5);
					const double theta = std::atan2(dy, dx);
					const double z1 = driver->teeth, z2 = g.teeth;
					// a tooth of the driver on the line of the centres faces a gap of this gear
					s.angle = theta + pi - pi / z2 - z1 / z2 * (a1 - theta);
				}
				else
				{
					double rpm = g.speed;
					if (!g.channel.empty())
						number(g.channel, rpm);
					s.angle = std::remainder(s.angle + rpm / 60.0 * 2.0 * 3.14159265358979 * dt, 2.0 * 3.14159265358979 * 1000.0);
				}
				return s.angle;
			};
			for (const auto& w : widgets)
				if (w->type() == model::WidgetType::Gear)
				{
					const auto& g = static_cast<const model::GearWidget&>(*w);
					seen.insert(&g);
					const double a = angle(g, 0);
					if (!g.output.empty())
						set_live(g.output, std::remainder(a * 180.0 / 3.14159265358979, 360.0));
				}
		}
		for (auto it = _simulation->_gear_state.begin(); it != _simulation->_gear_state.end();)
			it = seen.count(it->first) ? std::next(it) : _simulation->_gear_state.erase(it);
	}

	double ChannelManager::gear_angle(const model::GearWidget& g) const
	{
		const auto it = _simulation->_gear_state.find(&g);
		return it == _simulation->_gear_state.end() ? 0.0 : it->second.angle;
	}
}
