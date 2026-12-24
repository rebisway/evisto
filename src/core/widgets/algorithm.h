// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The algorithms: their nodes are linked by name, and each start node makes a program run by its own thread

#pragma once
#include "core/load.h"

namespace json
{
	struct Value;
}

namespace core
{
	// Adds the programs of a slide; `names` holds the program names already taken in the presentation
	void add_algorithms(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out);
}
