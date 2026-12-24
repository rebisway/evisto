// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Reads the presentations of the application into the core, without changing their format. The algorithms, the logic
// and the gears are read so far: the other widgets are counted.

#pragma once
#include "core/sequence.h"
#include <memory>
#include <string>
#include <vector>

namespace core
{
	struct Program
	{
		std::string name;						// its variables are the channels "name/variable"
		std::unique_ptr<Sequence> sequence;		// for one thread
	};

	struct Loaded
	{
		std::vector<Program> programs;			// one per start node
		std::vector<Program> groups;			// the continuous nodes, one per slide which has some
		std::map<std::string, int> ignored;		// widgets left out, by type ("algorithm/KIND" for a node of an algorithm)
	};

	// `text`: content of presentation.json. False when it cannot be read.
	bool load(const std::string& text, Loaded& out);
}
