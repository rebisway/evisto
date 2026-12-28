// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Database module of Evisto for PostgreSQL, with libpq. The protocol is that of modules/sqlite; "open" takes
// {"host", "port", "base", "user", "password", "write"}. The session is read only unless "write" is true.

#include "common/json.h"
#include <libpq-fe.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <sstream>

namespace
{
	constexpr int max_rows = 1000;

	bool open(PGconn*& base, const json::Value& p, std::string& error)
	{
		const std::string host = p.str("host"), port = std::to_string((int)p.num("port", 5432)), name = p.str("base"), user = p.str("user"), password = p.str("password");
		// a statement lasts 5 s at most
		const std::string options = std::string("-c statement_timeout=5000 -c default_transaction_read_only=") + (p.get("write").boolean ? "off" : "on");
		const char* keys[] = { "host", "port", "dbname", "user", "password", "options", "connect_timeout", "client_encoding", nullptr };
		const char* values[] = { host.c_str(), port.c_str(), name.c_str(), user.c_str(), password.c_str(), options.c_str(), "5", "UTF8", nullptr };
		base = PQconnectdbParams(keys, values, 0);
		if (PQstatus(base) == CONNECTION_OK)
			return true;
		error = PQerrorMessage(base);
		PQfinish(base), base = nullptr;
		return false;
	}

	// Numbers and booleans as numbers, everything else as text
	json::Value cell(PGresult* r, int row, int column)
	{
		if (PQgetisnull(r, row, column))
			return json::Value();
		const char* text = PQgetvalue(r, row, column);
		switch (PQftype(r, column))
		{
		case 16: return json::Value::of(text[0] == 't' ? 1.0 : 0.0);
		case 20: case 21: case 23: case 700: case 701: case 1700: return json::Value::of(std::atof(text));
		default: return json::Value::of(std::string(text));
		}
	}

	bool query(PGconn* base, const std::string& sql, json::Value& result, std::string& error)
	{
		// PQexecParams takes one statement only
		PGresult* r = PQexecParams(base, sql.c_str(), 0, nullptr, nullptr, nullptr, nullptr, 0);
		if (PQresultStatus(r) != PGRES_TUPLES_OK)
			error = PQresultStatus(r) == PGRES_COMMAND_OK ? "a SELECT is expected" : PQresultErrorMessage(r);
		else
		{
			json::Value columns = json::Value::array(), rows = json::Value::array();
			for (int i = 0; i < PQnfields(r); i++)
				columns.items.push_back(json::Value::of(std::string(PQfname(r, i))));
			for (int k = 0; k < PQntuples(r) && k < max_rows; k++)
			{
				json::Value row = json::Value::array();
				for (int i = 0; i < PQnfields(r); i++)
					row.items.push_back(cell(r, k, i));
				rows.items.push_back(row);
			}
			result.set("columns", columns).set("rows", rows);
		}
		PQclear(r);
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

	bool execute(PGconn* base, std::string sql, double value, const json::Value& channels, json::Value& result, std::string& error)
	{
		if (!writes(sql))
			return error = "an INSERT, an UPDATE, a DELETE, a CREATE TABLE or a DROP TABLE is expected", false;
		// {value}, {on} and the other channels named become parameters, typed by the server from where they stand
		std::vector<std::string> texts;
		auto mark = [&](const std::string& name, double number) {
			const std::string text = "{" + name + "}";
			size_t at = sql.find(text);
			if (at == std::string::npos)
				return;
			char figure[32];
			std::snprintf(figure, sizeof(figure), "%.17g", number);
			texts.push_back(figure);
			for (; at != std::string::npos; at = sql.find(text))
				sql.replace(at, text.size(), "$" + std::to_string(texts.size()));
		};
		mark("value", value), mark("on", value >= 0.5 ? 1.0 : 0.0);
		for (const auto& [name, v] : channels.members)
			mark(name, v.number);
		std::vector<const char*> values;
		for (const std::string& text : texts)
			values.push_back(text.c_str());
		PGresult* r = PQexecParams(base, sql.c_str(), (int)values.size(), nullptr, values.data(), nullptr, nullptr, 0);
		if (PQresultStatus(r) != PGRES_COMMAND_OK && PQresultStatus(r) != PGRES_TUPLES_OK)
			error = PQresultErrorMessage(r);
		else
			result.set("changes", std::atoi(PQcmdTuples(r)));
		PQclear(r);
		return error.empty();
	}
}

int main()
{
	PGconn* base = nullptr;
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
			result.set("protocol", 1).set("name", "PostgreSQL");
		else if (method == "open")
		{
			PQfinish(base), base = nullptr;
			open(base, params, error);
		}
		else if (method == "query" && base)
			query(base, params.str("sql"), result, error);
		else if (method == "execute" && base)
			execute(base, params.str("sql"), params.num("value"), params.get("values"), result, error);
		else if (method == "close")
			break;
		else
			error = "unknown method";
		// a lost connection ends the module: Evisto starts it again
		const bool lost = base && PQstatus(base) != CONNECTION_OK;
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
		if (lost)
			break;
	}
	PQfinish(base);
}
