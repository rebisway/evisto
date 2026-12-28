// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Grouping and pivot of a table, without code

#pragma once
#include "data/table.h"

namespace data
{
	// "by region: sum sales, mean price, count" gives one row per region; "pivot region, year: sum sales" gives one row per
	// region and one column per year. Operations: sum, mean, min, max, count. A column is named by its title or c1, c2...
	// An empty query changes nothing; one which cannot be read leaves the table and sets its warning.
	void summarize(Table& table, const std::string& query);

	// "cities.csv on region" or "cities.csv on region = name": the file, the column of the table and the column of the file
	struct Join
	{
		std::string file, left, right;
	};
	bool parse_join(const std::string& text, Join& join);
	// Adds the columns of `other` to the rows whose key is the same, one row per match; a row without match keeps empty
	// cells. An unknown column leaves the table and sets its warning.
	void join(Table& table, const Table& other, const Join& keys);
}
