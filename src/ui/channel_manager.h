// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "engine/channels.h"
#include "model/presentation.h"
#include "ui/connection_link.h"

namespace ui
{
	// The channels of the current presentation, linked to Python
	class ChannelManager : public engine::Channels, public ConnectionLink
	{
	public:
		ChannelManager();

		using engine::Channels::active;
		using engine::Channels::number;
		using engine::Channels::set_live;
		bool active(const model::ConnectionWidget& c) override { return engine::Channels::active(static_cast<const model::Widget&>(c)); }
		bool number(const model::ConnectionWidget&, const std::string& channel, double& out) override { return engine::Channels::number(channel, out); }
		void set_live(const model::ConnectionWidget&, const std::string& channel, double value) override { engine::Channels::set_live(channel, value); }
		void midi_event(const std::string& bus, const void* source, std::array<unsigned char, 3> bytes) override { engine::Channels::midi_event(bus, source, bytes); }
		std::vector<media::audio::MidiEvent> midi_since(uint64_t& serial) const override { return engine::Channels::midi_since(serial); }
		uint64_t midi_serial() const override { return engine::Channels::midi_serial(); }
		void midi_release(const void* source) override { engine::Channels::midi_release(source); }
	};
}
