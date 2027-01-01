// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/database.h"
#include "devices/module_install.h"
#include "common/portable.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <utility>
#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace net
{
	namespace platform = imgui_app::platform;
}

namespace net
{
	namespace
	{
		constexpr const char* prefix = "evisto-db-";
		constexpr size_t max_answer = 8u << 20;

		std::string modules_folder() { return platform::combine(platform::executable_folder(), "connectors"); }

		// The module and its two pipes
		class Module
		{
		public:
			~Module() { stop(); }

			bool start(const std::string& program)
			{
#ifdef _WIN32
				SECURITY_ATTRIBUTES inherit{ sizeof(inherit), nullptr, TRUE };
				HANDLE in_read = nullptr, out_write = nullptr;
				if (!CreatePipe(&in_read, &_in, &inherit, 0) || !CreatePipe(&_out, &out_write, &inherit, 0))
					return false;
				SetHandleInformation(_in, HANDLE_FLAG_INHERIT, 0);
				SetHandleInformation(_out, HANDLE_FLAG_INHERIT, 0);
				STARTUPINFOW startup{};
				startup.cb = sizeof(startup);
				startup.dwFlags = STARTF_USESTDHANDLES;
				startup.hStdInput = in_read, startup.hStdOutput = out_write;
				std::wstring line = L"\"" + portable::utf8_path(program).wstring() + L"\"";
				PROCESS_INFORMATION info{};
				const bool started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &info);
				CloseHandle(in_read), CloseHandle(out_write);
				if (!started)
					return false;
				CloseHandle(info.hThread);
				_process = info.hProcess;
				return true;
#else
				int in[2], out[2];
				if (pipe(in) != 0 || pipe(out) != 0)
					return false;
				std::signal(SIGPIPE, SIG_IGN);
				_process = fork();
				if (_process == 0)
				{
					dup2(in[0], 0), dup2(out[1], 1);
					close(in[0]), close(in[1]), close(out[0]), close(out[1]);
					execl(program.c_str(), program.c_str(), (char*)nullptr);
					_exit(127);
				}
				close(in[0]), close(out[1]);
				_in = in[1], _out = out[0];
				return _process > 0;
#endif
			}

			bool write(const std::string& line)
			{
				const std::string text = line + "\n";
#ifdef _WIN32
				DWORD done = 0;
				return WriteFile(_in, text.data(), (DWORD)text.size(), &done, nullptr) && done == text.size();
#else
				return ::write(_in, text.data(), text.size()) == (ssize_t)text.size();
#endif
			}

			// The next line; false when the module is gone, too slow, or when `stop` is raised
			bool read(std::string& line, const std::atomic<bool>& stop)
			{
				const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
				for (;;)
				{
					if (const size_t at = _buffer.find('\n'); at != std::string::npos)
					{
						line = _buffer.substr(0, at);
						_buffer.erase(0, at + 1);
						return true;
					}
					if (stop || _buffer.size() > max_answer || std::chrono::steady_clock::now() > end)
						return false;
					char chunk[4096];
#ifdef _WIN32
					DWORD ready = 0, done = 0;
					if (!PeekNamedPipe(_out, nullptr, 0, nullptr, &ready, nullptr))
						return false;
					if (!ready)
					{
						Sleep(5);
						continue;
					}
					if (!ReadFile(_out, chunk, (DWORD)std::min<size_t>(ready, sizeof(chunk)), &done, nullptr) || !done)
						return false;
#else
					pollfd wait{ _out, POLLIN, 0 };
					if (poll(&wait, 1, 5) == 0)
						continue;
					const ssize_t done = ::read(_out, chunk, sizeof(chunk));
					if (done <= 0)
						return false;
#endif
					_buffer.append(chunk, done);
				}
			}

			void stop()
			{
#ifdef _WIN32
				if (_in)
					CloseHandle(_in);				// end of its input: the module leaves
				if (_process)
				{
					if (WaitForSingleObject(_process, 200) != WAIT_OBJECT_0)
						TerminateProcess(_process, 1);
					CloseHandle(_process);
				}
				if (_out)
					CloseHandle(_out);
				_in = _out = _process = nullptr;
#else
				if (_in >= 0)
					close(_in);
				if (_process > 0)
				{
					kill(_process, SIGKILL);
					waitpid(_process, nullptr, 0);
				}
				if (_out >= 0)
					close(_out);
				_in = _out = -1, _process = 0;
#endif
				_buffer.clear();
			}

		private:
#ifdef _WIN32
			HANDLE _in = nullptr, _out = nullptr, _process = nullptr;
#else
			int _in = -1, _out = -1;
			pid_t _process = 0;
#endif
			std::string _buffer;
		};

		// A request and its answer; false with why
		bool ask(Module& module, const std::atomic<bool>& stop, const char* method, const json::Value& params, json::Value& result, std::string& error, bool& alive)
		{
			static std::atomic<int> last{ 0 };
			json::Value request = json::Value::object(), answer;
			const int id = ++last;
			request.set("id", id).set("method", method).set("params", params);
			std::string line;
			alive = module.write(json::dump(request, false)) && module.read(line, stop) && json::parse(line, answer) && (int)answer.num("id") == id;
			if (!alive)
				return error = "the database module does not answer", false;
			if (answer.get("error").type == json::Value::Object)
				return error = answer.get("error").str("message"), false;
			result = answer.get("result");
			return true;
		}
	}

	// The module beside the application (a build of the sources), else the installed one; empty when there is none
	static std::string program_of(const std::string& driver)
	{
		std::string name = prefix + driver;
#ifdef _WIN32
		name += ".exe";
#endif
		for (const std::string& folder : { modules_folder(), platform::combine(modules::folder(), driver) })
		{
			const std::string program = platform::combine(folder, name);
			std::error_code failed;
			if (std::filesystem::exists(portable::utf8_path(program), failed))
				return program;
		}
		return {};
	}

	std::vector<std::string> Database::drivers()
	{
		// beside the application every file is a module; installed, every folder is one
		std::vector<std::string> names;
		std::error_code failed;
		for (const auto& entry : std::filesystem::directory_iterator(portable::utf8_path(modules_folder()), failed))
			if (const std::string name = entry.path().stem().string(); name.rfind(prefix, 0) == 0)
				names.push_back(name.substr(std::string(prefix).size()));
		for (const auto& entry : std::filesystem::directory_iterator(portable::utf8_path(modules::folder()), failed))
			names.push_back(entry.path().filename().string());
		std::sort(names.begin(), names.end());
		names.erase(std::unique(names.begin(), names.end()), names.end());
		std::erase_if(names, [](const std::string& name) { return program_of(name).empty(); });
		return names;
	}

	Database::Database(const std::string& driver, const json::Value& open, std::vector<std::string> queries, double period, bool writing)
	{
		// a presentation names the driver: only a known module can be run
		const std::vector<std::string> known = drivers();
		if (std::find(known.begin(), known.end(), driver) == known.end())
		{
			fail("the database module \"" + driver + "\" is not installed");
			return;
		}
		const std::string program = program_of(driver);
		if (driver == "sqlite")
			_listing = "SELECT m.name, p.name FROM sqlite_master m JOIN pragma_table_info(m.name) p WHERE m.type IN ('table', 'view') ORDER BY m.name, p.cid";
		else if (driver == "postgresql")
			_listing = "SELECT CASE WHEN table_schema = 'public' THEN table_name::text ELSE table_schema || '.' || table_name END, column_name FROM information_schema.columns "
				"WHERE table_schema NOT IN ('pg_catalog', 'information_schema') ORDER BY 1, ordinal_position";
		else if (driver == "sqlserver")
			_listing = "SELECT CASE WHEN TABLE_SCHEMA = 'dbo' THEN TABLE_NAME ELSE TABLE_SCHEMA + '.' + TABLE_NAME END, COLUMN_NAME FROM INFORMATION_SCHEMA.COLUMNS "
				"ORDER BY TABLE_SCHEMA, TABLE_NAME, ORDINAL_POSITION";
		_thread = std::thread(&Database::run, this, program, open, std::move(queries), period, writing);
	}

	Database::~Database()
	{
		_stop = true;
		if (_thread.joinable())
			_thread.join();
	}

	std::string Database::error() const
	{
		const std::lock_guard guard(_lock);
		return _error;
	}

	void Database::write(const std::string& sql, double value, const json::Value& values)
	{
		json::Value statement = json::Value::object();
		statement.set("sql", sql).set("value", value).set("values", values);
		const std::lock_guard guard(_lock);
		if (_writes.size() < 100)
			_writes.push_back(statement);
	}

	Database::Schema Database::schema() const
	{
		const std::lock_guard guard(_lock);
		return _schema;
	}

	std::vector<Database::Result> Database::take()
	{
		const std::lock_guard guard(_lock);
		return std::exchange(_results, {});
	}

	void Database::fail(const std::string& why)
	{
		const std::lock_guard guard(_lock);
		_error = why;
		_state = 3;
	}

	void Database::run(std::string program, json::Value open, std::vector<std::string> queries, double period, bool writing)
	{
		// waits, or less: a statement to execute ends the wait
		auto wait = [this](double seconds) {
			const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
			while (!_stop && std::chrono::steady_clock::now() < end)
			{
				{
					const std::lock_guard guard(_lock);
					if (!_writes.empty() && _state == 2)
						return;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(20));
			}
		};
		while (!_stop)
		{
			Module module;
			json::Value params = open, result;
			params.set("write", writing);
			std::string error;
			bool alive = false;
			if (!module.start(program))
				fail("the database module cannot be started");
			else if (!ask(module, _stop, "open", params, result, error, alive))
				fail(error);
			else
			{
				bool list = !_listing.empty();
				while (!_stop && alive)
				{
					std::string first_error;
					std::vector<json::Value> writes;
					{
						const std::lock_guard guard(_lock);
						writes.swap(_writes);
					}
					for (const json::Value& statement : writes)
					{
						Result done;
						done.sql = statement.str("sql");
						if (!ask(module, _stop, "execute", statement, result, done.error, alive) && first_error.empty())
							first_error = done.error;
						const std::lock_guard guard(_lock);
						_results.push_back(std::move(done));
						if (!alive)
							break;
						list = !_listing.empty();
					}
					if (list && alive)
					{
						list = false;
						json::Value query = json::Value::object();
						query.set("sql", _listing);
						std::string ignored;
						if (ask(module, _stop, "query", query, result, ignored, alive))
						{
							Schema found;
							for (const json::Value& row : result.get("rows").items)
								if (row.items.size() == 2)
								{
									if (found.empty() || found.back().first != row.items[0].string)
										found.push_back({ row.items[0].string, {} });
									found.back().second.push_back(row.items[1].string);
								}
							const std::lock_guard guard(_lock);
							_schema = std::move(found);
						}
					}
					for (const std::string& sql : queries)
					{
						json::Value query = json::Value::object();
						query.set("sql", sql);
						Result read;
						read.sql = sql;
						if (ask(module, _stop, "query", query, result, read.error, alive))
						{
							for (const json::Value& name : result.get("columns").items)
								read.columns.push_back(name.string);
							read.rows = result.get("rows").items;
						}
						else if (first_error.empty())
							first_error = read.error;
						const std::lock_guard guard(_lock);
						if (_results.size() < 1000)
							_results.push_back(std::move(read));
						if (!alive)
							break;
					}
					if (first_error.empty())
					{
						const std::lock_guard guard(_lock);
						_error.clear();
						_state = 2;
					}
					else
						fail(first_error);
					wait(period);
				}
			}
			// a module which failed or crashed is started again a little later
			wait(3.0);
		}
	}
}
