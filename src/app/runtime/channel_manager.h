// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "app/runtime/channel_store.h"
#include "model/presentation.h"
#include "devices/connection_link.h"

namespace ui
{
	// The channels of the current presentation, linked to Python
	class ChannelManager : public ChannelStore, public ConnectionLink
	{
	public:
		ChannelManager();

		using ChannelStore::active;
		using ChannelStore::number;
		using ChannelStore::set_live;
		bool active(const model::ConnectionWidget& c) override { return ChannelStore::active(static_cast<const model::Widget&>(c)); }
		bool number(const model::ConnectionWidget&, const std::string& channel, double& out) override { return ChannelStore::number(channel, out); }
		void set_live(const model::ConnectionWidget&, const std::string& channel, double value) override { ChannelStore::set_live(channel, value); }
		void midi_event(const std::string& bus, const void* source, std::array<unsigned char, 3> bytes) override { ChannelStore::midi_event(bus, source, bytes); }
		std::vector<media::audio::MidiEvent> midi_since(uint64_t& serial) const override { return ChannelStore::midi_since(serial); }
		uint64_t midi_serial() const override { return ChannelStore::midi_serial(); }
		void midi_release(const void* source) override { ChannelStore::midi_release(source); }
	};
}
