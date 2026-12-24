// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks, truth tables and gears, run by the core on the channels of the application

#pragma once
#include "core/load.h"
#include "core/mirror.h"
#include <memory>

namespace model
{
	class Presentation;
	class BlockWidget;
	class GearWidget;
}

namespace ui
{
	class ChannelManager;

	class CoreSimulation : private core::Dictionaries
	{
	public:
		explicit CoreSimulation(ChannelManager& channels);
		~CoreSimulation() override;
		// Every block and gear starts again from its first value
		void reset();
		// Runs `steps` steps of `dt` seconds, the last one at the time `now`
		void run(const model::Presentation& presentation, int steps, double dt, double now);
		double block_output(const model::BlockWidget& block) const;
		double gear_angle(const model::GearWidget& gear) const;			// radians

	private:
		void read(std::string& data, std::string& shared) override;
		void write(const std::string& json, bool saved) override;
		void build(const model::Presentation& presentation);
		double probe(const void* widget) const;

		ChannelManager& _app;
		std::unique_ptr<core::Channels> _channels;
		std::unique_ptr<core::Mirror> _mirror;
		std::unique_ptr<core::Loaded> _loaded;
		std::unique_ptr<core::Thread> _thread;
		std::string _source;						// what the widgets were made from
		std::map<const void*, std::string> _probes;	// widget of the presentation -> channel of what is drawn of it
	};
}
