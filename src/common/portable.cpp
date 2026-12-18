// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/portable.h"
#include "imgui_app_platform.h"
#include <filesystem>

namespace platform = imgui_app::platform;

namespace portable
{
	bool active()
	{
		static const bool found = platform::exists(platform::combine(platform::executable_folder(), marker));
		return found;
	}

	std::string data_folder()
	{
		if (!active())
			return platform::data_folder("Evisto");
		const std::string dir = platform::combine(platform::executable_folder(), "data");
		platform::make_directories(dir);
		return dir;
	}

	std::string temp_folder()
	{
		if (active())
		{
			const std::string dir = platform::combine(data_folder(), "tmp");
			platform::make_directories(dir);
			return dir;
		}
		std::error_code ec;
		const std::filesystem::path p = std::filesystem::temp_directory_path(ec);
		const std::u8string s = p.generic_u8string();
		return std::string(s.begin(), s.end());
	}
}
