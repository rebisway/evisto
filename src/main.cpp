// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Start: log, preferences, language, window. Usage: evisto [--script FILE] [FILE.evo | FOLDER]
// Without a window: evisto --mcp (server for an assistant), evisto --set NAME=VALUE... (values for the open presentation)
// Graphics card: evisto --gpus (their list), evisto --gpu CARD ... (starts on this one)

#include "app/gpu_choice.h"
#include "app/gpu_test.h"
#include "analysis/pygrammar.h"
#include "common/portable.h"
#include "script/pyhost.h"
#include "imgui_app_render.h"
#include "script/pyscript.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app.h"
#include "imgui_app_platform.h"
#include "remote/mcp.h"
#include "app/app.h"
#include "settings/preferences.h"

namespace platform = imgui_app::platform;

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

// The arguments in UTF-8: argv has them in the ANSI code page, which loses characters of the paths
static std::vector<std::string> utf8_arguments()
{
	std::vector<std::string> out;
	int count = 0;
	if (LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &count))
	{
		for (int i = 0; i < count; i++)
		{
			const int size = WideCharToMultiByte(CP_UTF8, 0, args[i], -1, nullptr, 0, nullptr, nullptr);
			std::string s(size > 0 ? size : 1, '\0');
			WideCharToMultiByte(CP_UTF8, 0, args[i], -1, s.data(), size, nullptr, nullptr);
			s.pop_back();							// the final NUL
			out.push_back(std::move(s));
		}
		LocalFree(args);
	}
	return out;
}
#endif

int main(int argc, char** argv)
{
#ifdef _WIN32
	SetDllDirectoryW(L"");						// no library from the current folder, which may be the one of a presentation received
	std::vector<std::string> arguments = utf8_arguments();
	std::vector<char*> pointers;
	for (std::string& s : arguments)
		pointers.push_back(s.data());
	if (!pointers.empty())
		argc = (int)pointers.size(), argv = pointers.data();
#endif
	// before the log starts: it belongs to the window
	if (argc > 1 && std::string(argv[1]) == "--mcp")
		return remote::serve_mcp();
	if (argc > 1 && std::string(argv[1]) == "--set")
		return remote::set_values(std::vector<std::string>(argv + 2, argv + argc));
	if (argc > 3 && std::string(argv[1]) == "--gpu-test")
		return gpu_test::run(argv[2], argv[3]);
	if (argc > 1 && std::string(argv[1]) == "--gpus")
		return gpu_choice::print_cards();
	std::string card;
	std::vector<char*> kept(argv, argv + argc);
	if (!gpu_choice::take(kept, card))
		return 2;
	argc = (int)kept.size(), argv = kept.data();
	const std::string data = portable::data_folder();
	Logger::start(platform::combine(data, "log.txt"));
	imgui_app::render::set_shader_cache(platform::combine(data, "shaders"));

	ui::Preferences prefs;
	const std::string prefs_path = platform::combine(data, "preferences.json");
	prefs.load(prefs_path);
	i18n::load(prefs.language);

	imgui_app::Config config;
	config.title = "Evisto";
	config.graphics_card = card.empty() ? prefs.graphics_card : card;
	config.ini_file = platform::combine(data, "imgui.ini");
	const std::string fonts = platform::combine(platform::executable_folder(), "fonts");
	// "ui" for the interface; "text" and "mono" are drawn on the slides at any size (dynamic font sizes of ImGui 1.92)
	config.fonts = {
		{ "ui", platform::combine(fonts, "Roboto-Medium.ttf"), prefs.ui_font_size, platform::combine(fonts, "DejaVuSans.ttf") },
		{ "text", platform::combine(fonts, "DejaVuSans.ttf"), 32.0f },
		{ "mono", platform::combine(fonts, "DejaVuSansMono.ttf"), 32.0f },
	};
	config.log = [](const std::string& s) { Logger::warning(s); };
	std::vector<std::string> rest;
	const int width = config.width, height = config.height;
	imgui_app::parse_args(argc, argv, config, rest);
	const std::string folder = rest.empty() ? std::string() : rest[0];

	const int code = imgui_app::run(config, [&](imgui_app::Window& window) {
		const bool own_size = config.width != width || config.height != height;	// given on the command line
		const bool keep = config.script.empty() && !own_size;
		if (keep)
			ui::restore_window(window.handle(), prefs.window);
		auto app = std::make_unique<ui::App>(window, prefs, prefs_path, folder);
		if (keep)
			app->keep_window();
		// a double click on a presentation opens it at once
		if (config.script.empty() && folder.empty() && prefs.splash)
			app->show_splash();
		if (config.script.empty())
			app->ask_for_updates();				// never during the test scripts
		return app;
	});
	pyscript::clear();
	pygrammar::finalize();
	pyhost::finalize();
	Logger::stop();
	return code;
}
