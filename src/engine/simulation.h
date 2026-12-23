// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Simulation of a presentation: blocks of calculation, truth tables and gears, which read and write the channels

#pragma once
#include <memory>

namespace model
{
	class Presentation;
	class BlockWidget;
	class GearWidget;
}

namespace engine
{
	class Channels;

	class Simulation
	{
	public:
		explicit Simulation(Channels& channels);
		~Simulation();
		// Every block and gear starts again from its first value
		void reset();
		// One step of `dt` seconds at the time `now`: the blocks and the truth tables, then the gears
		void step(const model::Presentation& presentation, double dt, double now);
		double block_output(const model::BlockWidget& block) const;
		double gear_angle(const model::GearWidget& gear) const;			// degrees are written to its channel, radians are returned

	private:
		struct States;
		void update_blocks(const model::Presentation& presentation, double dt, double now);
		void update_gears(const model::Presentation& presentation, double dt);
		Channels& _channels;
		std::unique_ptr<States> _states;
	};
}
