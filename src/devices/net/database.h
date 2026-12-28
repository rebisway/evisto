// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Database connector: it runs the module of a database system (connectors/evisto-db-<driver>), a program apart which talks
// one JSON object per line (see modules/sqlite). From a thread of its own it asks the queries again at each period and
// executes the statements which write as soon as they are given.

#pragma once
#ifndef _NET_DATABASE_H
#define _NET_DATABASE_H

#include "common/json.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace net
{
	class Database
	{
	public:
		struct Result
		{
			std::string sql, error;
			std::vector<std::string> columns;
			std::vector<json::Value> row;			// the first one; empty when there is none
		};

		Database(const std::string& driver, const std::string& source, std::vector<std::string> queries, double period, bool writing);
		~Database();

		// 1 connecting, 2 connected, 3 failed
		int state() const { return _state; }
		std::string error() const;
		// Executes a statement with the value of its channel; only when the base was opened for writing
		void write(const std::string& sql, double value);
		// The results read since the last call
		std::vector<Result> take();

		// The drivers whose module is delivered
		static std::vector<std::string> drivers();

	private:
		void run(std::string program, std::string source, std::vector<std::string> queries, double period, bool writing);
		void fail(const std::string& why);

		std::atomic<bool> _stop{ false };
		std::atomic<int> _state{ 1 };
		mutable std::mutex _lock;
		std::string _error;
		std::vector<Result> _results;
		std::vector<std::pair<std::string, double>> _writes;
		std::thread _thread;
	};
}

#endif
