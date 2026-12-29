// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The presentation restored from the copy of another session, and the files a presentation names and does not hold

#include "data/summary.h"
#include "app/app.h"
#include "settings/preferences.h"
#include "app/recovery.h"
#include "app/script_manager.h"
#include "common/i18n.h"
#include "common/json.h"
#include "common/logger.h"
#include "common/portable.h"
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace ui
{
	void App::restore_recovery(const std::string& file)
	{
		std::ifstream in(portable::utf8_path(file), std::ios::binary);
		std::stringstream text;
		text << in.rdbuf();
		in.close();
		json::Value copy;
		if (!json::parse(text.str(), copy) || copy.get("presentation").type != json::Value::Object)
		{
			status(i18n::fmt(TR("MSG_OPEN_FAILED"), file.c_str()), true);
			return;
		}
		const std::string path = copy.str("document");
		if (path.empty() || !can_open(path) || !open(path))
			new_presentation();
		_presentation.read(copy.get("presentation"));
		_slide = _widget = -1;
		_editing = true;
		// the restored scripts may differ from those of the file: trusted by their own hash
		_script_manager->scripts_trusted = script_count() == 0 || _prefs.trusts(scripts_hash());
		_script_manager->scripts_allowed = _script_manager->scripts_trusted;
		_script_manager->open_scripts_dialog = !_script_manager->scripts_allowed;
		reset_channels();
		refresh_fields();
		touch();
		check_files();
		_recovery->taken_over(file);
	}

	// ---- Missing files ----

	// Every text of the presentation which names a file of assets/
	static void named_files(const json::Value& value, std::set<std::string>& files)
	{
		if (value.type == json::Value::String && value.string.rfind(std::string(model::Presentation::assets_folder) + "/", 0) == 0
			&& value.string.find('\n') == std::string::npos)
			files.insert(value.string);
		for (const json::Value& item : value.items)
			named_files(item, files);
		for (const auto& [name, member] : value.members)
		{
			// a join names its file before its columns
			if (data::Join keys; name == "join" && member.type == json::Value::String && data::parse_join(member.string, keys))
				named_files(json::Value::of(keys.file), files);
			else
				named_files(member, files);
		}
	}

	void App::check_files()
	{
		if (_presentation.folder().empty())
			return;
		std::set<std::string> files;
		named_files(_presentation.to_json(), files);
		std::string missing;
		int count = 0;
		for (const std::string& file : files)
		{
			std::error_code error;
			if (model::Presentation::inside(file) && !fs::exists(portable::utf8_path(_presentation.path_of(file)), error))
			{
				Logger::warning("Missing file: " + file);
				missing = file;
				count++;
			}
		}
		if (count)
			status(i18n::fmt(TR("MSG_MISSING_FILES"), std::to_string(count).c_str(), missing.c_str()), true);
	}
}
