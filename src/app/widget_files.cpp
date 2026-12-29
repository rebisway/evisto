// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/widget_files.h"
#include "app/document_manager.h"
#include "common/json.h"
#include "common/logger.h"
#include "common/portable.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	static std::string lower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return s;
	}

	static bool is_evw(const fs::path& path)
	{
		return lower(path.extension().string()) == WidgetFiles::extension;
	}

	static std::string to_utf8(const fs::path& path)
	{
		const std::u8string s = path.generic_u8string();
		return std::string(s.begin(), s.end());
	}

	std::string WidgetFiles::root()
	{
		return platform::combine(portable::data_folder(), "widgets");
	}

	void WidgetFiles::load_once()
	{
		if (!_loaded)
			load();
	}

	// The .evw files of the user, sorted by name
	void WidgetFiles::load()
	{
		_own.clear();
		_delivered.clear();
		_meta.clear();
		std::error_code error;
		// the ones delivered, in templates/widgets beside the program
		const std::string exe = platform::executable_folder();
		for (const char* up : { "", "../", "../../", "../../../" })
		{
			const std::string delivered = platform::combine(exe, std::string(up) + "templates/widgets");
			if (!platform::exists(delivered))
				continue;
			for (const auto& file : fs::directory_iterator(portable::utf8_path(delivered), error))
				if (file.is_regular_file(error) && is_evw(file.path()))
					_delivered.push_back(to_utf8(file.path()));
			break;
		}
		std::sort(_delivered.begin(), _delivered.end());
		for (const auto& file : fs::directory_iterator(portable::utf8_path(root()), error))
			if (file.is_regular_file(error) && is_evw(file.path()))
				_own.push_back(to_utf8(file.path()));
		std::sort(_own.begin(), _own.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
		_loaded = true;
	}

	std::string WidgetFiles::find(std::string id)
	{
		if (!id.empty())
		{
			load();
			for (const std::string& file : _own)
				if (meta(file).info.id == id)
					return file;
		}
		return {};
	}

	// Copies a widget file into the library: a new version of a component replaces it, another one of the same name gets a number
	bool WidgetFiles::keep(const std::string& file)
	{
		if (!platform::make_directories(root()))
			return false;
		const fs::path source = portable::utf8_path(file);
		const std::string previous = find(meta(file).info.id);
		forget(file);				// the file may be read again once changed
		fs::path target = portable::utf8_path(previous);
		if (previous.empty())
		{
			target = portable::utf8_path(platform::combine(root(), source.filename().string()));
			for (int n = 2; fs::exists(target); n++)
				target = portable::utf8_path(platform::combine(root(), source.stem().string() + "-" + std::to_string(n) + ".evw"));
		}
		std::error_code error;
		if (!fs::equivalent(source, target, error))
		{
			error.clear();
			fs::copy_file(source, target, fs::copy_options::overwrite_existing, error);
			if (error)
			{
				Logger::error("Widget library: " + error.message());
				return false;
			}
			forget(previous);
		}
		load();
		return true;
	}

	std::string WidgetFiles::place_for(const model::PluginInfo& info, const std::string& language)
	{
		std::string stem;
		for (char c : model::PluginInfo::pick(info.name, language))
			stem += std::strchr("<>:\"/\\|?*", c) || (unsigned char)c < 32 ? '-' : c;
		std::error_code ignored;
		fs::create_directories(portable::utf8_path(root()), ignored);
		// a new version takes the place of the previous one
		std::string target = find(info.id);
		if (target.empty())
		{
			target = platform::combine(root(), stem + extension);
			for (int n = 2; platform::exists(target); n++)
				target = platform::combine(root(), stem + "-" + std::to_string(n) + extension);
		}
		return target;
	}

	const WidgetFiles::Meta& WidgetFiles::meta(const std::string& file)
	{
		if (const auto it = _meta.find(file); it != _meta.end())
			return it->second;
		Meta& meta = _meta[file];
		if (_cache.empty())
			_cache = DocumentManager::new_work_folder();
		const std::string stem = std::to_string(_meta.size()) + "-" + std::to_string(_serial++);
		std::string error, text;
		json::Value value;
		const std::string manifest = platform::combine(_cache, stem + ".json");
		if (zip::extract_file(file, manifest_name, manifest, error) && platform::read_text(manifest, text) && json::parse(text, value))
			meta.info = model::PluginInfo::from_json(value);
		const std::string picture = platform::combine(_cache, stem + ".png");
		if (zip::extract_file(file, thumbnail_name, picture, error))
			meta.thumbnail = picture;
		return meta;
	}
}
