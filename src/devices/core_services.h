// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The services the application gives to the core: the equipment of the computer and the dictionaries of the scripts

#pragma once
#include "core/mirror.h"
#include "core/widgets/devices.h"
#include "devices/connection_link.h"

namespace model
{
	class ConnectionWidget;
}
#include <map>
#include <mutex>
#include <set>

namespace model
{
	class Presentation;
}

namespace ui
{
	class ConnectionManager;
	struct Preferences;

	// The widgets call from their threads; frame() does the work on the main thread
	class CoreDevices : public core::Devices, private ConnectionLink
	{
	public:
		// `midi`: holds the MIDI buses of the application
		explicit CoreDevices(ConnectionLink& midi) : _midi(midi) {}
		void sound(core::Place place, const media::audio::Node* node) override;
		std::vector<core::Exchange> exchange(core::Place place, const std::vector<core::Exchange>& sent) override;
		void close(core::Place place) override;
		double level(core::Place place) override;
		// Routes the sounds asked: speakers of the current slide only; widgets not built yet stay silent unless `editing`
		void route(const model::Presentation& presentation, int slide, bool editing);
		void connect(const model::Presentation& presentation, ConnectionManager& connections, const Preferences& prefs);
		// The widgets are read again: their nodes come back at the next tick
		void silence();
		void reset();

	private:
		struct Link
		{
			bool open = false;
			std::vector<core::Exchange> sent, received;
		};

		bool active(const model::ConnectionWidget& c) override;
		bool number(const model::ConnectionWidget& c, const std::string& channel, double& out) override;
		void set_live(const model::ConnectionWidget& c, const std::string& channel, double value) override;
		void midi_event(const std::string& bus, const void* source, std::array<unsigned char, 3> bytes) override { _midi.midi_event(bus, source, bytes); }
		std::vector<media::audio::MidiEvent> midi_since(uint64_t& serial) const override { return _midi.midi_since(serial); }
		uint64_t midi_serial() const override { return _midi.midi_serial(); }
		void midi_release(const void* source) override { _midi.midi_release(source); }

		ConnectionLink& _midi;
		std::mutex _mutex;							// protects the maps filled by the threads
		std::map<core::Place, media::audio::Node> _sounds;
		std::map<core::Place, double> _levels;		// heard at the last frame
		std::map<core::Place, Link> _links;
		std::map<const void*, core::Place> _places;	// of the connections, for this frame
		uint64_t _cursor = 0;						// of the MIDI events already routed
	};

	// ui.data and ui.shared; before a script runs, the values saved with the presentation
	class CoreDictionaries : public core::Dictionaries
	{
	public:
		CoreDictionaries(std::string data, std::string shared) : _data(std::move(data)), _shared(std::move(shared)) {}
		void read(std::string& data, std::string& shared) override;
		void write(const std::string& json, bool saved) override;

	private:
		std::string _data, _shared;
	};

	// Names of the fields of the forms: their values are kept with the presentation
	std::set<std::string> saved_names(const model::Presentation& presentation);
}
