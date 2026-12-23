// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Execution of the algorithms: a program is the nodes of a slide which share a program name, run from its start node.
// The state of a run is kept in the start node; the errors are keys of the language files.

#pragma once
#include <map>
#include <string>

namespace model
{
	class AlgorithmWidget;
	struct Slide;
}

namespace engine
{
	class Channels;

	struct Program
	{
		model::AlgorithmWidget* start = nullptr;				// null when the control leads to no start, or to several
		std::map<std::string, model::AlgorithmWidget*> nodes;
		bool duplicate = false;									// two nodes without a name of their own
	};

	// The program a start node or a controller of the slide drives
	Program find_program(model::Slide& slide, model::AlgorithmWidget& control);

	// Applies the buttons pressed, then runs the instructions due at the time `now` (speed: see AlgorithmWidget::speed)
	void advance(Program& program, Channels& channels, bool reset, bool step, bool run, int speed, double now);
}
