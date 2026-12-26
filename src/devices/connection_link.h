// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the connections need of the channels, whichever engine holds them

#pragma once
#include "devices/media/audio_graph.h"

namespace model
{
	class ConnectionWidget;
}
#include <string>
#include <vector>

namespace model
{
	class ConnectionWidget;
}

namespace ui
{
	class ConnectionLink
	{
	public:
		virtual ~ConnectionLink() = default;
		virtual bool active(const model::ConnectionWidget& connection) = 0;
		// The value a sending row publishes; false when there is none
		virtual bool number(const model::ConnectionWidget& connection, const std::string& channel, double& out) = 0;
		// A value received by a row
		virtual void set_live(const model::ConnectionWidget& connection, const std::string& channel, double value) = 0;
		virtual void midi_event(const std::string& bus, const void* source, std::array<unsigned char, 3> bytes) = 0;
		virtual std::vector<media::audio::MidiEvent> midi_since(uint64_t& serial) const = 0;
		virtual uint64_t midi_serial() const = 0;
		virtual void midi_release(const void* source) = 0;
	};
}
