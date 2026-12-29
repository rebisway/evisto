// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks, truth tables, gears, algorithms, sounds and connections, run by the core on the channels of the application

#pragma once
#include "core/load.h"

namespace model
{
	class ScriptWidget;
	class AlgorithmWidget;
	class BlockWidget;
	class GearWidget;
}
#include <map>
#include <memory>
#include <span>

namespace physics
{
	class Worlds;
}

namespace pyscript
{
	class CoreRuntime;
}

namespace model
{
	class Presentation;
	class BlockWidget;
	class AlgorithmWidget;
	class GearWidget;
	class PhysicsWidget;
}
struct Transform;

namespace ui
{
	class ChannelManager;
	class CoreDevices;

	class CoreSimulation
	{
	public:
		CoreSimulation(ChannelManager& channels, CoreDevices& devices);
		~CoreSimulation();
		// Every block, gear and algorithm starts again; before the channels are reset
		void reset();
		// Runs `steps` steps of `dt` seconds, the last one at the time `now`; `scripts`: those allowed to run step(io)
		void run(const model::Presentation& presentation, int steps, double dt, double now, bool scripts);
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
		// The display only sends commands and reads the state; the programs advance in run_programs(), drawn or not
		// `button`: "reset", "step", "run" (stops when running), or null when the speed of `control` changes
		void command(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control, const char* button);
		// Runs the instructions due at the time `now` and frames the node each program is about to run
		void run_programs(model::Presentation& presentation, double now);
		Algorithm algorithm(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control);

		// The next step() of the script is recorded line by line, under the key of the widget
		void record_step(const model::ScriptWidget& script);
		// Measures the time of the widgets simulated, from when it is asked
		void profile(bool on);
		std::map<std::string, double> costs() const;		// mean milliseconds of a tick, by "slide/widget" from 1
		// Real seconds a step takes, all the widgets and worlds together; 0: nothing to run
		double cost() const { return _cost; }
		double step_time(const std::string& code) const;	// see pyscript::CoreRuntime::time
		double block_output(const model::BlockWidget& block) const;
		double gear_angle(const model::GearWidget& gear) const;			// radians
		// Places of the bodies of a physics widget; empty before its first step. Valid until the next one
		std::span<const Transform> bodies(const std::string& world, const std::string& body) const;
		std::string physics_error(const model::PhysicsWidget& widget) const;	// why its world is not whole; empty: it is

	private:
		void build(const model::Presentation& presentation, bool scripts);
		void build_algorithms(const model::Presentation& presentation);
		struct Running { const core::Program* program; std::unique_ptr<core::Thread> thread; };
		Running* find(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control);
		double probe(const void* widget) const;

		ChannelManager& _app;
		CoreDevices& _devices;
		std::unique_ptr<physics::Worlds> _worlds;			// outlives the scripts which own some
		std::unique_ptr<pyscript::CoreRuntime> _runtime;	// outlives the widgets and the thread which use it
		std::unique_ptr<core::Loaded> _loaded;
		std::unique_ptr<core::Thread> _thread;
		bool _profiling = false;
		double _cost = 0.0;
		std::string _source;						// what the widgets were made from
		std::unique_ptr<core::Loaded> _algorithms;
		std::vector<Running> _running;				// one thread by program
		std::string _algorithm_source;
		std::map<const void*, std::string> _probes;	// widget of the presentation -> channel of what is drawn of it
	};
}
