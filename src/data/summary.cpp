// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "data/summary.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>

namespace data
{
	namespace
	{
		std::string trimmed(const std::string& s)
		{
			const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
			return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
		}
		std::string lower(std::string s)
		{
			for (char& c : s)
				c = (char)std::tolower((unsigned char)c);
			return s;
		}
		std::vector<std::string> parts(const std::string& s)
		{
			std::vector<std::string> list;
			for (size_t start = 0; start <= s.size();)
			{
				const size_t end = std::min(s.find(',', start), s.size());
				if (std::string item = trimmed(s.substr(start, end - start)); !item.empty())
					list.push_back(item);
				start = end + 1;
			}
			return list;
		}
		int column_of(const Table& table, const std::string& name)
		{
			for (size_t i = 0; i < table.columns.size(); i++)
				if (lower(table.columns[i].name) == lower(name) || "c" + std::to_string(i + 1) == lower(name))
					return (int)i;
			return -1;
		}

		struct Total
		{
			double sum = 0.0, low = 0.0, high = 0.0;
			int numbers = 0, rows = 0;
			void add(double v)
			{
				rows++;
				if (std::isnan(v))
					return;
				low = numbers ? std::min(low, v) : v, high = numbers ? std::max(high, v) : v;
				sum += v, numbers++;
			}
			std::string result(const std::string& operation) const
			{
				double v = sum;
				if (operation == "count") v = rows;
				else if (!numbers) return std::string();
				else if (operation == "mean") v = sum / numbers;
				else if (operation == "min") v = low;
				else if (operation == "max") v = high;
				char text[32];
				std::snprintf(text, sizeof(text), "%.10g", v);
				return text;
			}
		};
		struct Measure { std::string operation; int column; std::string name, unit; };
	}

	void summarize(Table& table, const std::string& query)
	{
		const std::string text = trimmed(query);
		if (text.empty())
			return;
		const size_t colon = text.find(':'), space = text.find(' ');
		const std::string mode = lower(text.substr(0, std::min(space, text.size())));
		std::vector<int> keys;
		std::vector<Measure> measures;
		bool ok = colon != std::string::npos && space < colon && (mode == "by" || mode == "pivot");
		if (ok)
		{
			for (const std::string& name : parts(text.substr(space, colon - space)))
				keys.push_back(column_of(table, name)), ok &= keys.back() >= 0;
			for (const std::string& item : parts(text.substr(colon + 1)))
			{
				const size_t gap = item.find(' ');
				const std::string operation = lower(item.substr(0, std::min(gap, item.size())));
				const int column = gap == std::string::npos ? -1 : column_of(table, trimmed(item.substr(gap)));
				ok &= (operation == "count" && gap == std::string::npos) || ((operation == "sum" || operation == "mean" || operation == "min" || operation == "max" || operation == "count") && column >= 0);
				if (ok)
					measures.push_back({ operation, column, column < 0 ? operation : operation + " " + table.columns[column].name, column < 0 || operation == "count" ? std::string() : table.columns[column].unit });
			}
		}
		ok &= !keys.empty() && !measures.empty() && (mode == "by" || (keys.size() == 2 && measures.size() == 1));
		if (!ok)
		{
			table.warning = query;
			return;
		}
		// the groups and the pivot columns keep the order in which they appear
		const size_t fixed = mode == "pivot" ? 1 : keys.size();
		std::vector<std::vector<std::string>> groups;
		std::map<std::vector<std::string>, size_t> index;
		std::vector<std::string> across;
		std::map<std::pair<size_t, size_t>, Total> totals;
		for (size_t r = 0; r < table.size(); r++)
		{
			std::vector<std::string> key;
			for (size_t k = 0; k < fixed; k++)
				key.push_back(table.rows[r][keys[k]]);
			auto [it, added] = index.emplace(key, groups.size());
			if (added)
				groups.push_back(key);
			auto value = [&](const Measure& m) { return m.column >= 0 && table.is_number(m.column) ? table.columns[m.column].values[r] : NAN; };
			if (mode == "pivot")
			{
				const std::string& head = table.rows[r][keys[1]];
				size_t c = std::find(across.begin(), across.end(), head) - across.begin();
				if (c == across.size())
					across.push_back(head);
				totals[{ it->second, c }].add(value(measures[0]));
			}
			else
				for (size_t m = 0; m < measures.size(); m++)
					totals[{ it->second, m }].add(value(measures[m]));
		}
		Table result;
		result.format = table.format;
		result.format.decimal = '.';
		for (size_t k = 0; k < fixed; k++)
			result.columns.push_back({ table.columns[keys[k]].name, table.columns[keys[k]].unit, table.columns[keys[k]].kind, {} });
		const size_t values = mode == "pivot" ? across.size() : measures.size();
		for (size_t v = 0; v < values; v++)
			result.columns.push_back({ mode == "pivot" ? across[v] : measures[v].name, mode == "pivot" ? measures[0].unit : measures[v].unit, Column::Kind::Number, {} });
		for (size_t g = 0; g < groups.size(); g++)
		{
			std::vector<std::string> row = groups[g];
			for (size_t v = 0; v < values; v++)
			{
				const auto it = totals.find({ g, v });
				row.push_back(it == totals.end() ? std::string() : it->second.result(measures[mode == "pivot" ? 0 : v].operation));
			}
			result.rows.push_back(row);
		}
		result.format.types = std::string(fixed, ' ') + std::string(values, 'n');
		measure(result);
		table = std::move(result);
	}
}
