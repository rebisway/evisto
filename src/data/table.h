// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Tables of data read from a CSV file: separator, decimal sign, row of titles, units and type of each column are detected,
// and can be imposed.

#pragma once
#ifndef _TABLE_H
#define _TABLE_H

#include <cstddef>
#include <string>
#include <vector>

namespace data
{
	// How to read a file
	struct Format
	{
		char separator = 0;							// 0 = detected
		char decimal = 0;							// '.' or ','; 0 = detected
		int header = -1;							// row of the titles, from 1; 0 = none, -1 = detected
		int units = -1;								// 1: the row under the titles holds the units; 0: it does not; -1 = detected
		int day_first = -1;							// 1: 31/12/2026, 0: 12/31/2026, -1 = detected
		std::string types;							// per column: n number, d date, t text; anything else, or beyond the end: detected
		bool operator==(const Format& f) const
		{
			return separator == f.separator && decimal == f.decimal && header == f.header && units == f.units && day_first == f.day_first && types == f.types;
		}
	};

	struct Column
	{
		enum class Kind { Text, Number, Date };
		std::string name, unit;
		Kind kind = Kind::Text;
		// One per row for the numbers and the dates (seconds since 1970-01-01); NaN where the cell is empty or not readable
		std::vector<double> values;
	};

	struct Table
	{
		Format format;								// as used: nothing left to detect
		std::vector<Column> columns;
		std::string warning;						// a formula or a filter which cannot be read (derive)
		std::vector<std::vector<std::string>> rows;	// the cells as written, without the titles; as many as columns in each row
		size_t size() const { return rows.size(); }
		bool is_number(int column) const { return column >= 0 && column < (int)columns.size() && columns[column].kind == Column::Kind::Number; }
		// Name and unit: "Speed (m/s)"
		static std::string label(const std::string& name, const std::string& unit) { return unit.empty() ? name : name + " (" + unit + ")"; }
	};

	// Cells of a CSV text, quotes removed; the empty lines are skipped, unless they matter
	std::vector<std::vector<std::string>> split(const std::string& text, char separator, bool keep_empty = false);
	// The text of these cells, cut by semicolons
	std::string join(const std::vector<std::vector<std::string>>& rows);
	// Kind and values of the columns from the cells of a table; what its format does not tell (0 or -1) is detected
	void measure(Table& table);
	// False, with a message, when nothing can be read as a table
	bool read(const std::string& text, const Format& format, Table& table, std::string& error);
	bool load(const std::string& path, const Format& format, Table& table, std::string& error);
	// Adds the computed columns, one "name = formula" per line, then keeps the rows which satisfy the filter: a formula,
	// or "column ~ text" (contains) and "column !~ text". A column is named c1, c2... or by its title, each sign other than a
	// letter or a digit of ASCII written _; row is the number of the line. A cell computed from an empty one stays empty.
	void derive(Table& table, const std::string& computed, const std::string& filter);
	// Text of a data file as written, UTF-16 brought to UTF-8
	bool load_text(const std::string& path, std::string& text);

	// A number with its sign, its thousands and its exponent; a percent or currency sign around it is given in `unit`
	bool parse_number(const std::string& cell, char decimal, double& value, std::string* unit = nullptr);
	// A date, a time or both, in seconds since 1970-01-01
	bool parse_date(const std::string& cell, bool day_first, double& value);
	// A date for a scale whose graduations are `step` seconds apart
	std::string date_text(double seconds, double step, bool day_first);
	std::string number_text(double value, int decimals, char decimal);
	// Year, month and day of a number of days since 1970-01-01, and back
	void civil(long long days, int& y, int& m, int& d);
	long long days_from(int y, int m, int d);
}

#endif
