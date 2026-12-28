// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Database module of Evisto for SQLite. One JSON object per line on the standard input and output:
//   {"id": 1, "method": "hello"}                               -> {"id": 1, "result": {"protocol": 1, "name": "SQLite"}}
//   {"id": 2, "method": "open", "params": {"source": path}}    -> {"id": 2, "result": {}}
//   {"id": 3, "method": "query", "params": {"sql": "SELECT"}}  -> {"id": 3, "result": {"columns": [...], "rows": [[...]]}}
//   {"id": 4, "method": "execute", "params": {"sql": "UPDATE", "value": 2.5}} -> {"id": 4, "result": {"changes": 1}}
// A failure is answered {"id": n, "error": {"message": text}}. The base is opened read only unless "open" has "write": true.
// "execute" takes one UPDATE, DELETE, CREATE TABLE or DROP TABLE, where {value} and {on} are bound parameters.

#include "common/json.h"
#ifdef _WIN32
#include <winsqlite/winsqlite3.h>		// provided by Windows
#pragma comment(lib, "winsqlite3.lib")
#else
#include <sqlite3.h>
#endif
#include <cctype>
#include <chrono>
#include <iostream>
#include <vector>
#include <sstream>

namespace
{
	constexpr size_t max_rows = 1000;
	constexpr auto max_time = std::chrono::seconds(5);

	std::chrono::steady_clock::time_point deadline;
	int too_long(void*) { return std::chrono::steady_clock::now() > deadline; }

	bool query(sqlite3* base, const std::string& sql, json::Value& result, std::string& error)
	{
		sqlite3_stmt* statement = nullptr;
		deadline = std::chrono::steady_clock::now() + max_time;
		if (sqlite3_prepare_v2(base, sql.c_str(), -1, &statement, nullptr) != SQLITE_OK)
			return error = sqlite3_errmsg(base), false;
		if (!statement || !sqlite3_stmt_readonly(statement))
		{
			sqlite3_finalize(statement);
			return error = "read only: a SELECT is expected", false;
		}
		json::Value columns = json::Value::array(), rows = json::Value::array();
		const int count = sqlite3_column_count(statement);
		for (int i = 0; i < count; i++)
			columns.items.push_back(json::Value::of(sqlite3_column_name(statement, i)));
		int state = SQLITE_DONE;
		while (rows.items.size() < max_rows && (state = sqlite3_step(statement)) == SQLITE_ROW)
		{
			json::Value row = json::Value::array();
			for (int i = 0; i < count; i++)
			{
				const int type = sqlite3_column_type(statement, i);
				if (type == SQLITE_INTEGER || type == SQLITE_FLOAT)
					row.items.push_back(json::Value::of(sqlite3_column_double(statement, i)));
				else if (type == SQLITE_TEXT)
					row.items.push_back(json::Value::of(std::string((const char*)sqlite3_column_text(statement, i))));
				else
					row.items.push_back(json::Value());
			}
			rows.items.push_back(row);
		}
		if (state != SQLITE_DONE && state != SQLITE_ROW)
			error = sqlite3_errmsg(base);
		sqlite3_finalize(statement);
		result.set("columns", columns).set("rows", rows);
		return error.empty();
	}

	// The statements a sending row may run
	bool writes(const std::string& sql)
	{
		std::istringstream words(sql);
		std::string first, second;
		words >> first >> second;
		for (std::string* word : { &first, &second })
			for (char& c : *word)
				c = (char)std::toupper((unsigned char)c);
		return first == "INSERT" || first == "UPDATE" || first == "DELETE" || ((first == "CREATE" || first == "DROP") && second == "TABLE");
	}

	bool execute(sqlite3* base, std::string sql, double value, const json::Value& values, json::Value& result, std::string& error)
	{
		if (!writes(sql))
			return error = "an INSERT, an UPDATE, a DELETE, a CREATE TABLE or a DROP TABLE is expected", false;
		// {value}, {on} and the other channels named become parameters
		std::vector<std::pair<std::string, double>> bound;
		auto mark = [&](const std::string& name, double number) {
			const std::string text = "{" + name + "}";
			size_t at = sql.find(text);
			if (at == std::string::npos)
				return;
			bound.emplace_back(":p" + std::to_string(bound.size()), number);
			for (; at != std::string::npos; at = sql.find(text))
				sql.replace(at, text.size(), bound.back().first);
		};
		mark("value", value), mark("on", value >= 0.5 ? 1.0 : 0.0);
		for (const auto& [name, v] : values.members)
			mark(name, v.number);
		sqlite3_stmt* statement = nullptr;
		const char* rest = nullptr;
		deadline = std::chrono::steady_clock::now() + max_time;
		if (sqlite3_prepare_v2(base, sql.c_str(), -1, &statement, &rest) != SQLITE_OK || !statement)
			return error = sqlite3_errmsg(base), false;
		if (std::string(rest).find_first_not_of("; \t\r\n") != std::string::npos)
			error = "one statement at a time";
		else
		{
			for (const auto& [name, number] : bound)
				sqlite3_bind_double(statement, sqlite3_bind_parameter_index(statement, name.c_str()), number);
			if (sqlite3_step(statement) != SQLITE_DONE)
				error = sqlite3_errmsg(base);
			else
				result.set("changes", sqlite3_changes(base));
		}
		sqlite3_finalize(statement);
		return error.empty();
	}
}

int main()
{
	sqlite3* base = nullptr;
	std::string line;
	while (std::getline(std::cin, line))
	{
		json::Value request, result = json::Value::object(), answer = json::Value::object();
		if (!json::parse(line, request))
			continue;
		const std::string method = request.str("method");
		const json::Value& params = request.get("params");
		std::string error;
		if (method == "hello")
			result.set("protocol", 1).set("name", "SQLite");
		else if (method == "open")
		{
			sqlite3_close(base), base = nullptr;
			const int mode = params.get("write").boolean ? SQLITE_OPEN_READWRITE : SQLITE_OPEN_READONLY;
			if (sqlite3_open_v2(params.str("source").c_str(), &base, mode, nullptr) != SQLITE_OK)
				error = base ? sqlite3_errmsg(base) : "cannot open", sqlite3_close(base), base = nullptr;
			else
			{
				sqlite3_busy_timeout(base, 2000);
				sqlite3_progress_handler(base, 1000, too_long, nullptr);
			}
		}
		else if (method == "query" && base)
			query(base, params.str("sql"), result, error);
		else if (method == "execute" && base)
			execute(base, params.str("sql"), params.num("value"), params.get("values"), result, error);
		else if (method == "close")
			break;
		else
			error = "unknown method";
		answer.set("id", request.get("id"));
		if (error.empty())
			answer.set("result", result);
		else
		{
			json::Value failure = json::Value::object();
			failure.set("message", error);
			answer.set("error", failure);
		}
		std::cout << json::dump(answer, false) << std::endl;
	}
	sqlite3_close(base);
}
