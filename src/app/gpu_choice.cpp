// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/gpu_choice.h"
#include "imgui_app.h"
#include "imgui_app_render.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace gpu_choice
{
	namespace
	{
		// The names come with a Vulkan device, which needs a window: a small one, closed before its first frame
		std::vector<std::string> cards()
		{
			std::vector<std::string> found;
			imgui_app::Config config;
			config.title = "Evisto";
			config.width = 320, config.height = 200;
			config.renderer = imgui_app::Renderer::Vulkan;
			config.log = [](const std::string&) {};
			imgui_app::run(config, [&found](imgui_app::Window&) {
				found = imgui_app::render::device_names();
				return std::unique_ptr<imgui_app::Application>();
			});
			return found;
		}

		// A program with windows has no output of its own in a console: it borrows the one it was started from.
		// An output which is redirected is kept
		void open_output()
		{
#ifdef _WIN32
			const bool out = GetStdHandle(STD_OUTPUT_HANDLE) != nullptr, err = GetStdHandle(STD_ERROR_HANDLE) != nullptr;
			if ((out && err) || !AttachConsole(ATTACH_PARENT_PROCESS))
				return;
			FILE* file = nullptr;
			if (!out)
				freopen_s(&file, "CONOUT$", "w", stdout);
			if (!err)
				freopen_s(&file, "CONOUT$", "w", stderr);
#endif
		}

		void print(FILE* to, const std::vector<std::string>& names)
		{
			for (size_t i = 0; i < names.size(); i++)
				std::fprintf(to, "%d\t%s\n", (int)i + 1, names[i].c_str());
			std::fflush(to);
		}

		std::string lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return s;
		}
	}

	int print_cards()
	{
		open_output();
		const std::vector<std::string> names = cards();
		if (names.empty())
			std::fprintf(stderr, "No graphics card with Vulkan\n");
		print(stdout, names);
		return names.empty() ? 1 : 0;
	}

	bool take(std::vector<char*>& arguments, std::string& card)
	{
		const auto at = std::find_if(arguments.begin(), arguments.end(), [](const char* s) { return std::string(s) == "--gpu"; });
		if (at == arguments.end())
			return true;
		if (at + 1 == arguments.end() || !*at[1])
		{
			open_output();
			std::fprintf(stderr, "--gpu CARD: a number of evisto --gpus, or a part of the name\n");
			return false;
		}
		const std::string asked = at[1];
		arguments.erase(at, at + 2);

		const std::vector<std::string> names = cards();
		std::vector<std::string> matching;
		if (asked.size() < 4 && std::all_of(asked.begin(), asked.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
		{
			const size_t number = (size_t)std::atoi(asked.c_str());
			if (number >= 1 && number <= names.size())
				matching = { names[number - 1] };
		}
		else
			for (const std::string& name : names)
			{
				// a whole name wins over the longer ones which hold it
				if (name == asked)
				{
					matching = { name };
					break;
				}
				if (lower(name).find(lower(asked)) != std::string::npos)
					matching.push_back(name);
			}
		if (matching.size() != 1)
		{
			open_output();
			std::fprintf(stderr, "%s graphics card for \"%s\". Cards:\n", matching.empty() ? "No" : "More than one", asked.c_str());
			print(stderr, names);
			return false;
		}
		card = matching[0];
		return true;
	}
}
