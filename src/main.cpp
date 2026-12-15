// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Start: log, preferences, language, window. Usage: evisto [--script FILE] [FOLDER]

#include "analysis/pygrammar.h"
#include "script/pyhost.h"
#include "script/pyscript.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app.h"
#include "imgui_app_platform.h"
#include "ui/app.h"

namespace platform = imgui_app::platform;

int main(int argc, char** argv)
{
	const std::string data = platform::data_folder("Evisto");
	Logger::start(platform::combine(data, "log.txt"));

	ui::Preferences prefs;
	const std::string prefs_path = platform::combine(data, "preferences.json");
	prefs.load(prefs_path);
	i18n::load(prefs.language);

	imgui_app::Config config;
	config.title = "Evisto";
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
	imgui_app::parse_args(argc, argv, config, rest);
	const std::string folder = rest.empty() ? std::string() : rest[0];

	const int code = imgui_app::run(config, [&](imgui_app::Window& window) {
		auto app = std::make_unique<ui::App>(window, prefs, prefs_path, folder);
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
