// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "data/live.h"
#include <map>

namespace data::live
{
	namespace
	{
		std::map<std::string, std::string> tables;
		int changes = 0;
	}

	void set(const std::string& name, const std::string& csv)
	{
		std::string& table = tables[name];
		if (table != csv)
			table = csv, changes++;
	}

	const std::string* find(const std::string& name)
	{
		const auto found = tables.find(name);
		return found == tables.end() ? nullptr : &found->second;
	}

	std::vector<std::string> names()
	{
		std::vector<std::string> out;
		for (const auto& [name, csv] : tables)
			out.push_back(name);
		return out;
	}

	void clear() { tables.clear(), changes++; }
	int version() { return changes; }
}
