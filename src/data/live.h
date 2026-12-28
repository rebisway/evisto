// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Tables filled while the presentation runs (the result of a database query), kept in memory as CSV text under a name. A
// data widget reads one with "db:<name>" as its file. Main thread only.

#pragma once
#include <string>
#include <vector>

namespace data::live
{
	constexpr const char* prefix = "db:";

	void set(const std::string& name, const std::string& csv);
	const std::string* find(const std::string& name);		// null before the first result
	std::vector<std::string> names();
	void clear();
	int version();											// changes with the content of any table
}
