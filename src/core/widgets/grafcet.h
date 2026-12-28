// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#ifndef _CORE_GRAFCET_H
#define _CORE_GRAFCET_H

#include "core/load.h"
#include "common/json.h"
#include <set>

namespace core
{
	// The grafcets of one slide (steps, transitions and actions among the algorithm widgets): a program each, which judges
	// every transition at each tick. A step writes 1 or 0 on the channel "program.name".
	void add_grafcets(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out);
}

#endif
