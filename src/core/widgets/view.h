// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets which only show channels: the core gives them their place in the sequence, the view draws them

#pragma once
#include "core/widgets/source.h"
#include "core/sequence.h"
#include "common/json.h"

namespace core
{
	// An instrument tells the unit and the scale of what it shows
	struct Instrument : Widget
	{
		std::string channel;
		ChannelInfo info;
		void describe(ChannelInfos& out) const override
		{
			if (!channel.empty())
				out.emplace(channel, info);
		}
	};
	inline std::unique_ptr<Widget> create_instrument(const json::Value& w, const Source&)
	{
		auto instrument = std::make_unique<Instrument>();
		instrument->channel = w.str("channel");
		instrument->info.unit = w.str("unit");
		return instrument;
	}

	inline std::unique_ptr<Widget> create_view(const json::Value&, const Source&) { return std::make_unique<Widget>(); }
}
