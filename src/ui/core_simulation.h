// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks, truth tables, gears, algorithms, sounds and connections, run by the core on the channels of the application

#pragma once
#include "core/load.h"
#include "core/mirror.h"
#include <memory>

namespace model
{
	class Presentation;
	class BlockWidget;
	class AlgorithmWidget;
	class GearWidget;
}

namespace ui
{
	class ChannelManager;
	class CoreDevices;

	class CoreSimulation : private core::Dictionaries
	{
	public:
		CoreSimulation(ChannelManager& channels, CoreDevices& devices);
		~CoreSimulation() override;
		// Every block and gear starts again from its first value
		void reset();
		// Runs `steps` steps of `dt` seconds, the last one at the time `now`
		void run(const model::Presentation& presentation, int steps, double dt, double now);
		// The algorithm commanded by a start node or a controller, as it stands
		struct Algorithm
		{
			bool found = false;
			std::string state, node, error;			// see core::Thread
			std::vector<std::pair<std::string, double>> variables;
			std::vector<std::pair<std::string, std::string>> lists;	// name, "size:items"
			struct Step { std::string node; std::vector<std::pair<std::string, double>> variables; };
			std::vector<Step> history;
		};
		// Applies the buttons pressed, then runs the instructions due at the time `now`; only reads the state when not `live`
		Algorithm advance(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control,
			bool reset, bool step, bool run, bool live, double now);
		// Stops a running algorithm, when its speed changes
		void stop(int slide, const model::AlgorithmWidget& control, const model::Presentation& presentation);

		double block_output(const model::BlockWidget& block) const;
		double gear_angle(const model::GearWidget& gear) const;			// radians

	private:
		void read(std::string& data, std::string& shared) override;
		void write(const std::string& json, bool saved) override;
		void build(const model::Presentation& presentation);
		void build_algorithms(const model::Presentation& presentation);
		struct Running { const core::Program* program; std::unique_ptr<core::Thread> thread; };
		Running* find(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control);
		double probe(const void* widget) const;

		ChannelManager& _app;
		CoreDevices& _devices;
		std::unique_ptr<core::Channels> _channels;
		std::unique_ptr<core::Mirror> _mirror;
		std::unique_ptr<core::Loaded> _loaded;
		std::unique_ptr<core::Thread> _thread;
		std::string _source;						// what the widgets were made from
		std::unique_ptr<core::Loaded> _algorithms;
		std::vector<Running> _running;				// one thread by program
		std::string _algorithm_source;
		std::map<const void*, std::string> _probes;	// widget of the presentation -> channel of what is drawn of it
	};
}
