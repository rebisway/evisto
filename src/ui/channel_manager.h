// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "engine/channels.h"

namespace model
{
	class BlockWidget;
	class GearWidget;
}

namespace ui
{
	// The channels of the current presentation, linked to Python, with the state of its blocks and gears
	class ChannelManager : public engine::Channels
	{
	public:
		ChannelManager();
		~ChannelManager();
		void reset();
		void update_blocks(const model::Presentation& presentation);
		void update_gears(const model::Presentation& presentation);
		double block_output(const model::BlockWidget& block) const;
		double gear_angle(const model::GearWidget& gear) const;

	private:
		struct Simulation;
		std::unique_ptr<Simulation> _simulation;
	};
}
