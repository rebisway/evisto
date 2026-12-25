// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Projects of the presentation: each one with a prefix gives its figures to channels, shown by its Gantt and Kanban

#pragma once
#include "core/load.h"

namespace json
{
	struct Value;
}

namespace core
{
	// `all`: the sequence of the slides, which also takes the projects when everything runs in one thread
	void add_projects(const json::Value& presentation, Loaded& out, Sequence& all);
}
