// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/runtime/channel_store.h"
#include "core/sequence.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/audio.h"
#include "model/widgets/form.h"
#include "model/widgets/generative.h"
#include "model/widgets/clock.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
#include "model/widgets/connection.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <tuple>

namespace ui
{
	namespace
	{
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

	struct ChannelStore::Signals
	{
		struct WireActivity
		{
			json::Value value;
			bool present = false;
			double changed = -1.0;
		};
		std::map<std::string, WireActivity> wire_activity;
		std::deque<media::audio::MidiEvent> midi_events;
		uint64_t midi_serial = 0;
		std::set<std::tuple<uintptr_t, std::string, int, int>> midi_held;
		std::set<std::tuple<uintptr_t, std::string, int>> midi_sources;
		std::map<std::string, double> midi_activity, audio_activity;
	};

	ChannelStore::ChannelStore(ScriptBridge& bridge) : _bridge(bridge), _signals(std::make_unique<Signals>()),
		_store(std::make_unique<core::Channels>()), _mirror(std::make_unique<core::Mirror>(*_store, static_cast<core::Dictionaries&>(*this))) { read_channels(); }
	ChannelStore::~ChannelStore() = default;

	// The texts, the conditions and the lists of names read the channels of the core
	void ChannelStore::read_channels()
	{
		_fields.set_channels([this](const std::string& name, json::Value& out) {
			const core::Value value = _store->snapshot()->get(name);
			if (const bool* b = std::get_if<bool>(&value))
				out = json::Value::of(*b);
			else if (const double* d = std::get_if<double>(&value))
				out = json::Value::of(*d);
			else if (const std::string* text = std::get_if<std::string>(&value))
				out = json::Value::of(*text);
			else if (const core::Level* level = std::get_if<core::Level>(&value))
				out = json::Value::of(std::string(*level == core::Level::HighZ ? "Z" : "X"));
			else if (const std::vector<double>* numbers = std::get_if<std::vector<double>>(&value))
			{
				out = json::Value::array();
				for (const double number : *numbers)
					out.add(json::Value::of(number));
			}
			else
				return false;
			return true;
		});
	}

	// The values of the application; the first values of the forms count while nothing else is written
	bool ChannelStore::changes(std::string& data, std::string& shared)
	{
		data.clear(), shared.clear();
		if (!_changed_data.empty())
		{
			// a name which no dictionary has keeps the first value of its form
			json::Value out = json::Value::object();
			for (const std::string& name : _changed_data)
			{
				const json::Value& kept = _fields.data().get(name.c_str());
				if (kept.type == json::Value::Null && _fields.released(true).count(name))
					continue;
				out.set(name, kept.type != json::Value::Null ? kept : _fields.defaults().get(name.c_str()));
			}
			data = json::dump(out, false);
			_changed_data.clear();
			if (_running)
				_fields.release(out, true);
		}
		if (!_changed_shared.empty())
		{
			json::Value out = json::Value::object();
			for (const std::string& name : _changed_shared)
				if (!_fields.released(false).count(name))
					out.set(name, _fields.shared().get(name.c_str()));
			shared = json::dump(out, false);
			_changed_shared.clear();
			if (_running)
				_fields.release(out, false);
		}
		return false;
	}

	// Adds to `changed` the members which differ between two objects
	static void differences(const json::Value& before, const json::Value& after, std::set<std::string>& changed)
	{
		std::map<std::string, std::string> old;
		for (const auto& [name, value] : before.members)
			old[name] = json::dump(value, false);
		for (const auto& [name, value] : after.members)
		{
			const auto it = old.find(name);
			if (it == old.end() || it->second != json::dump(value, false))
				changed.insert(name);
			if (it != old.end())
				old.erase(it);
		}
		for (const auto& [name, text] : old)
			changed.insert(name);
	}

	void ChannelStore::take_whole(const std::string& data, const std::string& shared)
	{
		if (data == _whole_data && shared == _whole_shared)
			return;
		_whole_data = data, _whole_shared = shared;
		const json::Value old_data = _fields.data(), old_shared = _fields.shared();
		_fields.set(data, shared);
		differences(old_data, _fields.data(), _changed_data);
		differences(old_shared, _fields.shared(), _changed_shared);
		// the values held by the channels only which have gone
		for (const bool saved : { true, false })
			for (const std::string& name : _fields.released(saved))
				if ((saved ? _fields.data() : _fields.shared()).get(name.c_str()).type == json::Value::Null)
					(saved ? _changed_data : _changed_shared).insert(name);
		_fields.forget_released();
	}

	void ChannelStore::take_values(const std::string* data, const std::string* shared)
	{
		std::string changed_data, changed_shared;
		bool whole = false;
		if (!_bridge.changes(changed_data, changed_shared, whole))
		{
			if (data && shared)
				take_whole(*data, *shared);
			return;
		}
		_running = true;
		if (whole)
		{
			take_whole(changed_data, changed_shared);
			return;
		}
		// ui.data first: a value saved takes the place of the one for the session, which may come back with ui.shared
		for (const bool saved : { true, false })
		{
			json::Value values;
			const std::string& text = saved ? changed_data : changed_shared;
			if (text.empty() || !json::parse(text, values) || values.members.empty())
				continue;
			_fields.write(values, saved);
			for (const auto& [name, value] : values.members)
			{
				(saved ? _changed_data : _changed_shared).insert(name);
				if (saved)
					_changed_shared.insert(name);
			}
			_whole_data.assign(1, '\0');
		}
	}

	// What the widgets of the core write is never saved
	void ChannelStore::write(const std::string& text, bool)
	{
		json::Value values;
		if (!json::parse(text, values))
			return;
		if (!values.members.empty())
			store_values(values, false);
	}

	void ChannelStore::reset()
	{
		set_shared_start("");
		_fields = model::Fields();
		_running = false;
		_changed_data.clear(), _changed_shared.clear();
		_whole_data.clear(), _whole_shared.clear();
		_bridge.resync();
		read_channels();
		_mirror.reset();
		_store = std::make_unique<core::Channels>();
		_midi_batch = 0;
		_mirror = std::make_unique<core::Mirror>(*_store, static_cast<core::Dictionaries&>(*this));
		invalidate();
		clear_wire_activity();
		_signals->midi_events.clear();
		_signals->midi_serial = 0;
		_signals->midi_held.clear();
		_signals->midi_sources.clear();
		_signals->midi_activity.clear();
	}

	void ChannelStore::set_shared_start(const std::string& value)
	{
		_shared_start = value;
		_bridge.set_shared(value);
	}

	bool ChannelStore::write(const json::Value& values, bool saved)
	{
		const bool running = store_values(values, saved);
		_mirror->put(json::dump(values, false), saved);
		if (running)
			_fields.release(values, saved);
		return running;
	}

	bool ChannelStore::store_values(const json::Value& values, bool saved)
	{
		const bool running = _bridge.set_values(json::dump(values, false), saved);
		_fields.write(values, saved);
		if (!running)
			set_shared_start(_fields.shared_json());
		return running;
	}

	void ChannelStore::set_live(const std::string& name, double value)
	{
		if (model::Fields::constant(name))
			return;
		write(json::Value::object().set(name, json::Value::of(value)), false);
	}

	void ChannelStore::sync()
	{
		take_values(nullptr, nullptr);
		exchange();
	}

	// The message is also an event of the core, for its widgets
	void ChannelStore::midi_event(const std::string& bus, const void* owner, std::array<unsigned char, 3> bytes)
	{
		if (bus.empty()) return;
		_store->post({ { core::midi_prefix + bus, std::vector<double>{ (double)bytes[0], (double)bytes[1], (double)bytes[2] },
			core::Write::Operation::Emit, "application" } });
		hold_midi(bus, owner, bytes);
	}

	void ChannelStore::receive_midi()
	{
		const std::string prefix = core::midi_prefix;
		for (const core::Change& change : _store->journal_since(_midi_batch))
		{
			const std::vector<double>* bytes = std::get_if<std::vector<double>>(&change.value);
			if (!change.event || change.author == "application" || !bytes || bytes->size() != 3 || !change.channel.starts_with(prefix))
				continue;
			auto byte = [&](int i) { return (unsigned char)std::clamp((*bytes)[i], 0.0, 255.0); };
			hold_midi(change.channel.substr(prefix.size()), this, { byte(0), byte(1), byte(2) });
		}
	}

	void ChannelStore::hold_midi(const std::string& bus, const void* owner, std::array<unsigned char, 3> bytes)
	{
		if (bus.empty()) return;
		auto& s = *_signals;
		const uintptr_t source = reinterpret_cast<uintptr_t>(owner);
		const int kind = bytes[0] & 0xF0, channel = bytes[0] & 15, note = bytes[1] & 127;
		s.midi_events.push_back({ bus, source, bytes, ++s.midi_serial });
		if (s.midi_events.size() > 8192) s.midi_events.pop_front();
		s.midi_activity[bus] = _now;
		s.midi_sources.emplace(source, bus, channel);
		const auto key = std::make_tuple(source, bus, channel, note);
		if (kind == 0x90 && bytes[2]) s.midi_held.insert(key);
		else if (kind == 0x80 || kind == 0x90) s.midi_held.erase(key);
		else if (kind == 0xB0 && (note == 120 || note == 123))
			std::erase_if(s.midi_held, [&](const auto& k) { return std::get<0>(k) == source && std::get<1>(k) == bus && std::get<2>(k) == channel; });
	}

	uint64_t ChannelStore::midi_serial() const { return _signals->midi_serial; }

	std::vector<media::audio::MidiEvent> ChannelStore::midi_since(uint64_t& serial) const
	{
		std::vector<media::audio::MidiEvent> events;
		if (serial != _signals->midi_serial)
			for (const auto& e : _signals->midi_events) if (e.serial > serial) events.push_back(e);
		serial = _signals->midi_serial;
		return events;
	}

	void ChannelStore::midi_release(const void* owner)
	{
		const uintptr_t source = reinterpret_cast<uintptr_t>(owner);
		std::vector<std::tuple<uintptr_t, std::string, int>> channels;
		for (const auto& key : _signals->midi_sources) if (std::get<0>(key) == source) channels.push_back(key);
		for (const auto& [id, bus, channel] : channels)
		{
			midi_event(bus, owner, { (unsigned char)(0xB0 | channel), 64, 0 });
			midi_event(bus, owner, { (unsigned char)(0xB0 | channel), 123, 0 });
		}
		std::erase_if(_signals->midi_sources, [&](const auto& key) { return std::get<0>(key) == source; });
	}

	std::vector<int> ChannelStore::midi_notes(const std::string& bus) const
	{
		std::vector<int> result;
		for (const auto& [source, name, channel, note] : _signals->midi_held) if (name == bus) result.push_back(note);
		return result;
	}

	float ChannelStore::midi_activity(const std::string& bus, double now, double duration) const
	{
		const auto it = _signals->midi_activity.find(bus);
		return it == _signals->midi_activity.end() ? 0.0f : (float)std::clamp(1.0 - (now - it->second) / duration, 0.0, 1.0);
	}

	float ChannelStore::audio_activity(const std::string& bus, float level, double now, double duration)
	{
		if (level > 0.0001f) _signals->audio_activity[bus] = now;
		const auto it = _signals->audio_activity.find(bus);
		return it == _signals->audio_activity.end() ? 0.0f : (float)std::clamp(1.0 - (now - it->second) / duration, 0.0, 1.0);
	}

	void ChannelStore::clear_wire_activity()
	{
		_signals->wire_activity.clear();
		_signals->audio_activity.clear();
		_signals->midi_activity.clear();
	}

	float ChannelStore::wire_activity(const std::string& name, double now, double duration)
	{
		const json::Value* value = _fields.value(name);
		auto [it, first] = _signals->wire_activity.try_emplace(name);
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

	bool ChannelStore::refresh_due(double now)
	{
		if (_fields_time >= 0.0 && now - _fields_time <= 0.1)
			return false;
		_fields_time = now;
		return true;
	}

	bool ChannelStore::active(const model::Widget& widget) const
	{
		const auto snapshot = _store->snapshot();
		return core::holds(widget.enabled_if, [&](const std::string& name) { return snapshot->get(name); });
	}

	// A number, a boolean (0 or 1) or a text that reads as a number
	bool ChannelStore::number(const std::string& name, double& out) const
	{
		const core::Value value = _store->snapshot()->get(name);
		if (std::holds_alternative<std::monostate>(value))
			return false;
		if (const std::string* text = std::get_if<std::string>(&value))
		{
			char* end = nullptr;
			const double d = std::strtod(text->c_str(), &end);
			if (end == text->c_str())
				return false;
			out = d;
			return true;
		}
		out = core::number_of(value);
		return true;
	}

	void ChannelStore::refresh(const model::Presentation& presentation, const std::string& fallback_data)
	{
		// before any script runs: the values saved with the presentation
		take_values(&fallback_data, &_shared_start);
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
				if (w->visible_if.rfind("lang:", 0) != 0)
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
					_bridge.registered_channels(w.get(), script.code, declared);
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
				case model::WidgetType::Clock: add(static_cast<const model::ClockWidget&>(*w).channel); break;
				case model::WidgetType::Generative:
				{
					const auto& g = static_cast<const model::GenerativeWidget&>(*w);
					for (const std::string* channel : { &g.channel_a, &g.channel_b, &g.channel_detail, &g.channel_speed, &g.channel_seed, &g.channel_color, &g.channel_accent, &g.channel_background, &g.channel_out, &g.channel_data, &g.channel_altitude, &g.channel_heading, &g.channel_fog, &g.channel_distance, &g.channel_path_at, &g.channel_amount })
						add(*channel);
					break;
				}
				case model::WidgetType::Instrument:
				{
					const auto& instrument = static_cast<const model::InstrumentWidget&>(*w);
					add(instrument.channel);
					add(instrument.channel_y);
					if (instrument.kind == model::InstrumentWidget::Kind::Table || instrument.kind == model::InstrumentWidget::Kind::Chronogram || instrument.kind == model::InstrumentWidget::Kind::AlarmMap)
						for (const auto& name : instrument.options)
							add(name);
					break;
				}
				case model::WidgetType::Block:
				{
					const auto& block = static_cast<const model::BlockWidget&>(*w);
					for (int i = 0; i < block.output_count(); i++)
						add(block.output_channel(i));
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
				case model::WidgetType::Physics:
				{
					const auto& physics = static_cast<const model::PhysicsWidget&>(*w);
					add(physics.reset);
					for (const auto* ports : { &physics.inputs, &physics.outputs })
						for (const auto& port : *ports)
							add(port.channel);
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
		differences(_fields.defaults(), defaults, _changed_data);
		_fields.set_defaults(std::move(defaults));
		_fields.set_declared(std::move(declared));
		exchange();
	}
}
