// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Exchange channels of a presentation: their values, their declaration and the MIDI and audio signals.
// Their values are in the channels of the core, which the dictionaries of the scripts mirror; Python is reached through
// ScriptBridge.

#pragma once
#include "core/mirror.h"
#include "model/fields.h"
#include "devices/media/audio_graph.h"
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace model
{
	class Presentation;
	class Widget;
}

namespace ui
{
	// The dictionaries of the running scripts
	class ScriptBridge
	{
	public:
		virtual ~ScriptBridge() = default;
		// ui.data and ui.shared as JSON; false before the first script runs
		virtual bool values(std::string& data, std::string& shared) = 0;
		// The members changed since the last call, null for a removed one; `whole` when they are the whole dictionaries.
		// False before the first script runs
		virtual bool changes(std::string& data, std::string& shared, bool& whole) = 0;
		// The next changes() gives the whole dictionaries
		virtual void resync() = 0;
		// Writes into ui.data (`saved`) or ui.shared; false before the first script runs
		virtual bool set_values(const std::string& json, bool saved) = 0;
		// ui.shared when the first script runs
		virtual void set_shared(const std::string& json) = 0;
		// Appends the channels a script declares
		virtual void registered_channels(const void* owner, const std::string& code, std::vector<std::string>& names) = 0;
	};

	class ChannelStore : private core::Dictionaries
	{
	public:
		explicit ChannelStore(ScriptBridge& bridge);
		~ChannelStore() override;
		// The widgets which use store() must be gone
		void reset();
		// The channels of the core, shared by its threads
		core::Channels& store() { return *_store; }
		// Both directions between the channels and the dictionaries
		void exchange() { _mirror->sync(); receive_midi(); }
		// Time in seconds of the current frame, which dates the signals received
		void set_time(double now) { _now = now; }
		void refresh(const model::Presentation& presentation, const std::string& fallback_data);
		bool refresh_due(double now);
		void invalidate() { _fields_time = -1.0; }
		const model::Fields& fields() const { return _fields; }
		bool number(const std::string& name, double& out) const;
		bool active(const model::Widget& widget) const;
		void set_live(const std::string& name, double value);
		bool write(const json::Value& values, bool saved);
		void sync();
		void midi_event(const std::string& bus, const void* source, std::array<unsigned char, 3> bytes);
		std::vector<media::audio::MidiEvent> midi_since(uint64_t& serial) const;
		uint64_t midi_serial() const;
		void midi_release(const void* source);
		std::vector<int> midi_notes(const std::string& bus) const;
		float midi_activity(const std::string& bus, double now, double duration) const;
		float audio_activity(const std::string& bus, float level, double now, double duration);
		// Opacity of a channel pulse, based on changes of its effective value.
		float wire_activity(const std::string& name, double now, double duration);
		void clear_wire_activity();
		const std::string& shared_start() const { return _shared_start; }
		void set_shared_start(const std::string& value);

	private:
		bool changes(std::string& data, std::string& shared) override;
		void write(const std::string& json, bool saved) override;

		bool store_values(const json::Value& values, bool saved);	// into the dictionaries only

		void read_channels();
		// The values of the scripts, or those kept in the presentation before any script runs
		void take_values(const std::string* data, const std::string* shared);
		void take_whole(const std::string& data, const std::string& shared);

		std::set<std::string> _changed_data, _changed_shared;	// not yet given to the mirror
		std::string _whole_data, _whole_shared;
		bool _running = false;						// the scripts hold the values: Fields may let the simple ones go

		struct Signals;
		std::unique_ptr<core::Channels> _store;
		// The MIDI messages which the core has emitted on its channels, to the instruments
		void receive_midi();
		void hold_midi(const std::string& bus, const void* source, std::array<unsigned char, 3> bytes);
		uint64_t _midi_batch = 0;					// of the journal already read
		std::unique_ptr<core::Mirror> _mirror;
		ScriptBridge& _bridge;
		std::unique_ptr<Signals> _signals;
		model::Fields _fields;
		std::string _shared_start;
		double _fields_time = -1.0;
		double _now = 0.0;
	};
}
