// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Database module of Evisto for SQL Server, with the ODBC of Windows. The protocol is that of modules/sqlite; "open" takes
// {"host", "port", "base", "user", "password", "write"}. Without a user the Windows account is used. SQL Server has no read
// only session: unless "write" is true, every query runs in a transaction which is rolled back.

#include "common/json.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <cctype>
#include <iostream>
#include <sstream>
#include <vector>

namespace
{
	constexpr int max_rows = 1000;

	std::wstring wide(const std::string& text)
	{
		std::wstring out(MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0), 0);
		MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), out.data(), (int)out.size());
		return out;
	}

	std::string narrow(const wchar_t* text)
	{
		std::string out(WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr), 0);
		WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), (int)out.size(), nullptr, nullptr);
		if (!out.empty())
			out.pop_back();
		return out;
	}

	std::string message_of(SQLSMALLINT type, SQLHANDLE handle)
	{
		SQLWCHAR state[6] = {}, text[1024] = {};
		SQLINTEGER native = 0;
		SQLSMALLINT length = 0;
		if (!SQL_SUCCEEDED(SQLGetDiagRecW(type, handle, 1, state, &native, text, 1024, &length)))
			return "SQL Server does not answer";
		// without the names of the layers, "[Microsoft][...]"
		std::string out = narrow(text);
		if (const size_t at = out.rfind(']'); at != std::string::npos && out.front() == '[')
			out.erase(0, at + 1);
		return out;
	}

	// {value} of a connection string: braced, so that ; and = stay part of it
	std::string braced(const std::string& value)
	{
		std::string out = "{";
		for (char c : value)
			out += c == '}' ? "}}" : std::string(1, c);
		return out + "}";
	}

	struct Server
	{
		SQLHENV environment = SQL_NULL_HENV;
		SQLHDBC base = SQL_NULL_HDBC;
		bool write = false;

		void close()
		{
			if (base)
				SQLEndTran(SQL_HANDLE_DBC, base, SQL_ROLLBACK), SQLDisconnect(base), SQLFreeHandle(SQL_HANDLE_DBC, base), base = SQL_NULL_HDBC;
			if (environment)
				SQLFreeHandle(SQL_HANDLE_ENV, environment), environment = SQL_NULL_HENV;
		}

		bool open(const json::Value& p, std::string& error)
		{
			close();
			write = p.get("write").boolean;
			// a named or local instance, (localdb)\name for one, goes without a port
			std::string host = p.str("host");
			if (host.find('\\') == std::string::npos)
				host += "," + std::to_string((int)p.num("port", 1433));
			std::string rest = "Server=" + braced(host) + ";Database=" + braced(p.str("base")) + ";";
			rest += p.str("user").empty() ? std::string("Trusted_Connection=yes;") : "UID=" + braced(p.str("user")) + ";PWD=" + braced(p.str("password")) + ";";
			SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &environment);
			SQLSetEnvAttr(environment, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0);
			// the newest driver installed; the last one comes with Windows
			for (const char* driver : { "ODBC Driver 18 for SQL Server", "ODBC Driver 17 for SQL Server", "SQL Server" })
			{
				SQLAllocHandle(SQL_HANDLE_DBC, environment, &base);
				SQLSetConnectAttr(base, SQL_ATTR_LOGIN_TIMEOUT, (SQLPOINTER)8, 0);
				// the 18 asks for a certificate the usual server of a workshop has not: encrypted, the certificate not checked
				const std::wstring text = wide("Driver={" + std::string(driver) + "};" + rest + (std::string(driver).find("18") != std::string::npos ? "TrustServerCertificate=yes;" : ""));
				if (SQL_SUCCEEDED(SQLDriverConnectW(base, nullptr, (SQLWCHAR*)text.c_str(), SQL_NTS, nullptr, 0, nullptr, SQL_DRIVER_NOPROMPT)))
				{
					if (!write)
						SQLSetConnectAttr(base, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0);
					error.clear();		// of the drivers which are not installed
					return true;
				}
				SQLWCHAR state[6] = {};
				SQLGetDiagRecW(SQL_HANDLE_DBC, base, 1, state, nullptr, nullptr, 0, nullptr);
				error = message_of(SQL_HANDLE_DBC, base);
				SQLFreeHandle(SQL_HANDLE_DBC, base), base = SQL_NULL_HDBC;
				if (std::wstring(state) != L"IM002")		// IM002: this driver is not installed, try the next one
					break;
			}
			return false;
		}
	};

	std::vector<std::string> words_of(const std::string& sql)
	{
		std::istringstream in(sql);
		std::string first, second;
		in >> first >> second;
		for (std::string* word : { &first, &second })
			for (char& c : *word)
				c = (char)std::toupper((unsigned char)c);
		return { first, second };
	}

	// Numbers and bits as numbers, everything else as text
	json::Value cell(SQLHSTMT statement, SQLUSMALLINT column, SQLSMALLINT type)
	{
		SQLLEN length = 0;
		switch (type)
		{
		case SQL_BIT: case SQL_TINYINT: case SQL_SMALLINT: case SQL_INTEGER: case SQL_BIGINT:
		case SQL_DECIMAL: case SQL_NUMERIC: case SQL_REAL: case SQL_FLOAT: case SQL_DOUBLE:
		{
			double number = 0.0;
			if (!SQL_SUCCEEDED(SQLGetData(statement, column, SQL_C_DOUBLE, &number, 0, &length)) || length == SQL_NULL_DATA)
				return json::Value();
			return json::Value::of(number);
		}
		default:
		{
			SQLWCHAR text[2048] = {};			// a longer one is cut
			if (!SQL_SUCCEEDED(SQLGetData(statement, column, SQL_C_WCHAR, text, sizeof(text), &length)) || length == SQL_NULL_DATA)
				return json::Value();
			return json::Value::of(narrow(text));
		}
		}
	}

	bool query(Server& server, const std::string& sql, json::Value& result, std::string& error)
	{
		const std::string first = words_of(sql)[0];
		if (first != "SELECT" && first != "WITH")
			return error = "a SELECT is expected", false;
		SQLHSTMT statement = SQL_NULL_HSTMT;
		SQLAllocHandle(SQL_HANDLE_STMT, server.base, &statement);
		SQLSetStmtAttr(statement, SQL_ATTR_QUERY_TIMEOUT, (SQLPOINTER)5, 0);
		SQLSMALLINT count = 0;
		if (!SQL_SUCCEEDED(SQLExecDirectW(statement, (SQLWCHAR*)wide(sql).c_str(), SQL_NTS)) || !SQL_SUCCEEDED(SQLNumResultCols(statement, &count)) || count == 0)
			error = message_of(SQL_HANDLE_STMT, statement);
		else
		{
			json::Value columns = json::Value::array(), rows = json::Value::array();
			std::vector<SQLSMALLINT> types(count);
			for (SQLSMALLINT i = 0; i < count; i++)
			{
				SQLWCHAR name[256] = {};
				SQLSMALLINT length = 0, digits = 0, nullable = 0;
				SQLULEN size = 0;
				SQLDescribeColW(statement, i + 1, name, 256, &length, &types[i], &size, &digits, &nullable);
				columns.items.push_back(json::Value::of(narrow(name)));
			}
			while (rows.items.size() < max_rows && SQL_SUCCEEDED(SQLFetch(statement)))
			{
				json::Value row = json::Value::array();
				for (SQLSMALLINT i = 0; i < count; i++)
					row.items.push_back(cell(statement, i + 1, types[i]));
				rows.items.push_back(row);
			}
			result.set("columns", columns).set("rows", rows);
		}
		SQLFreeHandle(SQL_HANDLE_STMT, statement);
		if (!server.write)
			SQLEndTran(SQL_HANDLE_DBC, server.base, SQL_ROLLBACK);
		return error.empty();
	}

	bool execute(Server& server, const std::string& sql, double value, const json::Value& channels, json::Value& result, std::string& error)
	{
		const std::vector<std::string> words = words_of(sql);
		const std::string& first = words[0];
		if (!(first == "INSERT" || first == "UPDATE" || first == "DELETE" || ((first == "CREATE" || first == "DROP") && words[1] == "TABLE")))
			return error = "an INSERT, an UPDATE, a DELETE, a CREATE TABLE or a DROP TABLE is expected", false;
		if (!server.write)
			return error = "the base is opened read only", false;
		// {value}, {on} and the other channels named become parameters, in the order where they stand
		std::string text;
		std::vector<double> numbers;
		for (size_t at = 0; at < sql.size();)
		{
			const size_t end = sql[at] == '{' ? sql.find('}', at) : std::string::npos;
			if (end != std::string::npos)
			{
				const std::string name = sql.substr(at + 1, end - at - 1);
				bool known = true;
				if (name == "value")
					numbers.push_back(value);
				else if (name == "on")
					numbers.push_back(value >= 0.5 ? 1.0 : 0.0);
				else if (channels.get(name.c_str()).type == json::Value::Number)
					numbers.push_back(channels.num(name.c_str()));
				else
					known = false;
				if (known)
				{
					text += '?', at = end + 1;
					continue;
				}
			}
			text += sql[at++];
		}
		SQLHSTMT statement = SQL_NULL_HSTMT;
		SQLAllocHandle(SQL_HANDLE_STMT, server.base, &statement);
		SQLSetStmtAttr(statement, SQL_ATTR_QUERY_TIMEOUT, (SQLPOINTER)5, 0);
		for (size_t i = 0; i < numbers.size(); i++)
			SQLBindParameter(statement, (SQLUSMALLINT)(i + 1), SQL_PARAM_INPUT, SQL_C_DOUBLE, SQL_DOUBLE, 0, 0, &numbers[i], 0, nullptr);
		const SQLRETURN done = SQLExecDirectW(statement, (SQLWCHAR*)wide(text).c_str(), SQL_NTS);
		if (!SQL_SUCCEEDED(done) && done != SQL_NO_DATA)
			error = message_of(SQL_HANDLE_STMT, statement);
		else
		{
			SQLLEN changes = 0;
			SQLRowCount(statement, &changes);
			result.set("changes", (double)(changes > 0 ? changes : 0));
		}
		SQLFreeHandle(SQL_HANDLE_STMT, statement);
		return error.empty();
	}
}

int main()
{
	Server server;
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
			result.set("protocol", 1).set("name", "SQL Server");
		else if (method == "open")
			server.open(params, error);
		else if (method == "query" && server.base)
			query(server, params.str("sql"), result, error);
		else if (method == "execute" && server.base)
			execute(server, params.str("sql"), params.num("value"), params.get("values"), result, error);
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
	server.close();
}
