// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/fonts.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <cctype>
#include <cstring>

namespace platform = imgui_app::platform;

namespace view
{
	static const char* assets_prefix = "assets/";

	static bool is_font(const std::string& file)
	{
		std::string ext = file.size() > 4 ? file.substr(file.size() - 4) : "";
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return ext == ".ttf" || ext == ".otf";
	}

	static std::string path_of(const std::string& name, const model::Presentation& p)
	{
		if (name.rfind(assets_prefix, 0) == 0)
			return p.folder().empty() ? std::string() : p.path_of(name);
		return platform::combine(platform::combine(platform::executable_folder(), "fonts"), name);
	}

	ImFont* FontCache::get(const std::string& name, const model::Presentation& p, ImFont* fallback)
	{
		if (name.empty())
			return fallback;
		const std::string path = path_of(name, p);
		auto it = _fonts.find(path);
		if (it == _fonts.end())
		{
			ImFont* font = nullptr;
			// the dynamic atlas of ImGui 1.92 accepts fonts at any time; the size only matters to legacy calls
			if (!path.empty() && platform::exists(path))
				font = ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), 32.0f);
			if (!font)
				Logger::error("cannot load the font " + name);
			it = _fonts.insert({ path, font }).first;
		}
		return it->second ? it->second : fallback;
	}

	// Bold or italic file of the same family, found by its name; null when there is none
	ImFont* FontCache::variant(const std::string& name, Style style, const model::Presentation& p)
	{
		const std::string base_name = name.empty() ? "DejaVuSans.ttf" : name;
		const std::string key = base_name + "|" + std::to_string((int)style);
		auto it = _variants.find(key);
		if (it != _variants.end())
			return it->second;
		// "Dir/Name-Regular.ttf" -> "Dir/Name" and ".ttf"
		const size_t dot = base_name.find_last_of('.');
		const std::string ext = dot == std::string::npos ? std::string() : base_name.substr(dot);
		std::string stem = base_name.substr(0, dot);
		for (const char* regular : { "-Regular", "-Book", "-Roman" })
			if (stem.size() > std::strlen(regular) && stem.compare(stem.size() - std::strlen(regular), std::string::npos, regular) == 0)
			{
				stem.resize(stem.size() - std::strlen(regular));
				break;
			}
		static const std::vector<const char*> bold = { "-Bold", "Bold", "-Bd", "bd" }, italic = { "-Italic", "-Oblique", "Italic", "-It", "i" },
			bold_italic = { "-BoldItalic", "-BoldOblique", "BoldItalic", "-BdIt", "bi", "z" };
		const std::vector<const char*>& suffixes = style == Style::Bold ? bold : style == Style::Italic ? italic : bold_italic;
		ImFont* font = nullptr;
		for (const char* suffix : suffixes)
		{
			const std::string candidate = stem + suffix + ext;
			const std::string path = path_of(candidate, p);
			if (!path.empty() && platform::exists(path))
			{
				font = get(candidate, p, nullptr);
				break;
			}
		}
		_variants[key] = font;
		return font;
	}

	std::vector<std::string> FontCache::available(const model::Presentation& p)
	{
		std::vector<std::string> names;
		for (const std::string& f : platform::list_files(platform::combine(platform::executable_folder(), "fonts")))
			if (is_font(f))
				names.push_back(f);
		if (!p.folder().empty())
			for (const std::string& f : platform::list_files(p.path_of(model::Presentation::assets_folder)))
				if (is_font(f))
					names.push_back(assets_prefix + f);
		return names;
	}
}
