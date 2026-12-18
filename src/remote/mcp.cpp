// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "remote/mcp.h"
#include "common/portable.h"
#include "common/json.h"
#include "common/version.h"
#include "imgui_app_platform.h"
#include "remote/channel.h"
#include "remote/tools.h"
#include <chrono>
#include <iostream>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <climits>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace platform = imgui_app::platform;

namespace remote
{
	static constexpr int start_timeout = 20;			// seconds for a window just started to listen
	static const char* const protocols[] = { "2025-06-18", "2025-03-26", "2024-11-05" };	// the latest first

	static const char* const off_text = "Evisto does not accept outside commands. The user must tick \"Let an assistant drive Evisto\" "
		"in its preferences (Ctrl+,), then try again.";

	static std::string executable()
	{
#ifdef _WIN32
		return platform::combine(platform::executable_folder(), "evisto.exe");
#else
		return platform::combine(platform::executable_folder(), "evisto");
#endif
	}

	std::string client_settings()
	{
		json::Value server = json::Value::object();
		server.set("command", executable()).set("args", json::Value::array().add(json::Value::of("--mcp")));
		return json::dump(json::Value::object().set("mcpServers", json::Value::object().set("evisto", std::move(server))));
	}

	// The choice of the user, read again at each time: it changes while this program runs
	static bool allowed()
	{
		std::string text;
		json::Value root;
		return platform::read_text(platform::combine(portable::data_folder(), "preferences.json"), text)
			&& json::parse(text, root) && root.flag("remote_control");
	}

	// Starts the window apart from this process: it stays open when the assistant ends
	static bool start_window()
	{
#ifdef _WIN32
		wchar_t path[MAX_PATH * 4];
		const DWORD n = GetModuleFileNameW(nullptr, path, (DWORD)std::size(path));
		if (n == 0 || n >= std::size(path))
			return false;
		std::wstring line = L"\"" + std::wstring(path) + L"\"";
		STARTUPINFOW info{ sizeof(info) };
		PROCESS_INFORMATION process{};
		for (const DWORD flags : { (DWORD)(DETACHED_PROCESS | CREATE_BREAKAWAY_FROM_JOB), (DWORD)DETACHED_PROCESS })
			if (CreateProcessW(path, line.data(), nullptr, nullptr, FALSE, flags, nullptr, nullptr, &info, &process))
			{
				CloseHandle(process.hThread);
				CloseHandle(process.hProcess);
				return true;
			}
		return false;
#else
		const std::string path = executable();
		const pid_t child = fork();
		if (child < 0)
			return false;
		if (child == 0)
		{
			setsid();
			if (fork() != 0)
				_exit(0);
			// the standard output belongs to the protocol
			const int none = open("/dev/null", O_RDWR);
			dup2(none, 0), dup2(none, 1), dup2(none, 2);
			execl(path.c_str(), path.c_str(), (char*)nullptr);
			_exit(1);
		}
		int status = 0;
		waitpid(child, &status, 0);
		return true;
#endif
	}

	static CallResult ask(const std::string& tool, const json::Value& arguments, std::string& answer)
	{
		return call(json::dump(json::Value::object().set("tool", tool).set("arguments", arguments), false), answer);
	}

	// Does a tool in the window; returns its answer {"text", "error", "image"}
	static json::Value run_tool(const std::string& tool, const json::Value& arguments)
	{
		auto failure = [](const std::string& text) { return json::Value::object().set("text", text).set("error", true); };
		if (tool == "get_guide")
		{
			const std::string topic = arguments.str("topic", "format"), text = guide(topic);
			return text.empty() ? failure("no topic \"" + topic + "\": format, scripts or live") : json::Value::object().set("text", text);
		}
		if (!allowed())
			return failure(off_text);
		std::string answer;
		CallResult result = ask(tool, arguments, answer);
		if (result == CallResult::NobodyListens)
		{
			if (!start_window())
				return failure("Evisto cannot be started");
			for (int i = 0; i < start_timeout * 5 && result == CallResult::NobodyListens; i++)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
				result = ask(tool, arguments, answer);
			}
		}
		json::Value value;
		if (result != CallResult::Done || !json::parse(answer, value) || value.type != json::Value::Object)
			return failure("Evisto does not answer");
		return value;
	}

	static void send(const json::Value& message)
	{
		std::cout << json::dump(message, false) << '\n' << std::flush;
	}

	static json::Value reply_to(const json::Value& id)
	{
		return json::Value::object().set("jsonrpc", "2.0").set("id", id);
	}

	static void send_error(const json::Value& id, int code, const std::string& text)
	{
		send(reply_to(id).set("error", json::Value::object().set("code", code).set("message", text)));
	}

	static void handle(const json::Value& message)
	{
		const json::Value& id = message.get("id");
		const std::string method = message.str("method");
		if (id.type == json::Value::Null)
			return;												// a notification, or nothing to answer to
		const json::Value& params = message.get("params");
		if (method == "initialize")
		{
			const std::string wanted = params.str("protocolVersion");
			std::string version = protocols[0];
			for (const char* p : protocols)
				if (wanted == p)
					version = p;
			send(reply_to(id).set("result", json::Value::object().set("protocolVersion", version)
				.set("capabilities", json::Value::object().set("tools", json::Value::object()))
				.set("serverInfo", json::Value::object().set("name", "evisto").set("title", "Evisto").set("version", EVISTO_VERSION))
				.set("instructions", instructions())));
		}
		else if (method == "ping")
			send(reply_to(id).set("result", json::Value::object()));
		else if (method == "tools/list")
		{
			json::Value list;
			json::parse(tools(), list);
			send(reply_to(id).set("result", json::Value::object().set("tools", std::move(list))));
		}
		else if (method == "tools/call")
		{
			json::Value arguments = params.get("arguments");
			if (arguments.type != json::Value::Object)
				arguments = json::Value::object();
			const json::Value answer = run_tool(params.str("name"), arguments);
			json::Value content = json::Value::array();
			if (!answer.str("image").empty())
				content.add(json::Value::object().set("type", "image").set("data", answer.str("image")).set("mimeType", "image/png"));
			if (!answer.str("text").empty() || content.items.empty())
				content.add(json::Value::object().set("type", "text").set("text", answer.str("text")));
			send(reply_to(id).set("result", json::Value::object().set("content", std::move(content)).set("isError", answer.flag("error"))));
		}
		else
			send_error(id, -32601, "unknown method " + method);
	}

	int serve_mcp()
	{
#ifdef _WIN32
		_setmode(_fileno(stdin), _O_BINARY);
		_setmode(_fileno(stdout), _O_BINARY);
#endif
		std::string line;
		while (std::getline(std::cin, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.empty())
				continue;
			json::Value message;
			if (!json::parse(line, message))
				send_error(json::Value(), -32700, "invalid JSON");
			else if (message.type != json::Value::Object)
				send_error(json::Value(), -32600, "one message per line");
			else
				handle(message);
		}
		return 0;
	}

	int set_values(const std::vector<std::string>& pairs)
	{
		json::Value values = json::Value::object();
		for (const std::string& pair : pairs)
		{
			const size_t equal = pair.find('=');
			if (equal == std::string::npos || equal == 0)
			{
				std::cerr << "NAME=VALUE expected: " << pair << "\n";
				return 2;
			}
			// a number, true, false, null, a list or an object in JSON; anything else is a text
			const std::string text = pair.substr(equal + 1);
			json::Value value;
			if (text.empty() || !json::parse_all(text, value))
				value = json::Value::of(text);
			values.set(pair.substr(0, equal), std::move(value));
		}
		std::string answer;
		json::Value result;
		const CallResult done = ask("set_data", json::Value::object().set("values", std::move(values)), answer);
		if (done == CallResult::Done && json::parse(answer, result) && !result.flag("error"))
			return 0;
		std::cerr << (done == CallResult::NobodyListens ? "Evisto is not open, or does not accept outside commands" : result.str("text", "Evisto does not answer")) << "\n";
		return 1;
	}
}
