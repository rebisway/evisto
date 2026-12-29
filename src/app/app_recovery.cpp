// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Recovery of the work of a session which did not end: while a presentation has unsaved changes, a copy of it is kept
// beside the preferences, one by process, deleted when the changes are saved or given up. Also the files a
// presentation names and does not hold.

#include "data/summary.h"
#include "app/app.h"
#include "settings/preferences.h"
#include "app/document_manager.h"
#include "app/script_manager.h"
#include "common/i18n.h"
#include "common/json.h"
#include "common/logger.h"
#include "common/portable.h"
#include "imgui_app_platform.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	static constexpr double recovery_interval = 20.0;		// seconds between two copies
	static const std::string recovery_prefix = "recovery-";

	std::string App::recovery_path() const
	{
		return platform::combine(platform::parent_path(_prefs_path), recovery_prefix + std::to_string(DocumentManager::this_process()) + ".json");
	}

	void App::recovery_tick()
	{
		if (!_modified)
		{
			_recovery_due = ImGui::GetTime() + recovery_interval;
			if (_recovery_written)
				forget_recovery();
			return;
		}
		if (ImGui::GetTime() < _recovery_due)
			return;
		_recovery_due = ImGui::GetTime() + recovery_interval;
		const json::Value copy = json::Value::object().set("document", json::Value::of(document())).set("presentation", _presentation.to_json());
		// written beside then renamed: a crash while writing keeps the former copy
		const fs::path file = portable::utf8_path(recovery_path()), temporary = portable::utf8_path(recovery_path() + ".tmp");
		std::ofstream out(temporary, std::ios::binary);
		out << json::dump(copy, false);
		out.close();
		std::error_code error;
		if (out)
			fs::rename(temporary, file, error);
		if (!out || error)
			Logger::warning("cannot write " + recovery_path());
		else
			_recovery_written = true;
	}

	void App::forget_recovery()
	{
		std::error_code ignored;
		fs::remove(portable::utf8_path(recovery_path()), ignored);
		_recovery_written = false;
	}

	// The copy left by a process which is gone; empty when there is none
	void App::find_recovery()
	{
		std::error_code error;
		for (fs::directory_iterator it(portable::utf8_path(platform::parent_path(_prefs_path)), error), end; !error && it != end; it.increment(error))
		{
			const std::u8string name8 = it->path().filename().u8string();
			const std::string name(name8.begin(), name8.end());
			if (name.rfind(recovery_prefix, 0) != 0 || it->path().extension() != ".json")
				continue;
			const long process = std::atol(name.c_str() + recovery_prefix.size());
			if (process > 0 && !DocumentManager::process_runs(process))
			{
				const std::u8string path = it->path().u8string();
				_recovery_found.assign(path.begin(), path.end());
				return;
			}
		}
	}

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
		std::error_code ignored;
		fs::remove(portable::utf8_path(file), ignored);
		_recovery_due = 0.0;							// copied again under this process at once
	}

	void App::recovery_popup()
	{
		const char* id = "###recovery";
		if (!_recovery_found.empty() && !ImGui::IsPopupOpen(id) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId))
			ImGui::OpenPopup(id);
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal((std::string(TR("DLG_RECOVERY")) + id).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			return;
		ImGui::TextUnformatted(TR("MSG_RECOVERY"));
		ImGui::Spacing();
		if (ImGui::Button(TR("BTN_RESTORE")))
		{
			const std::string file = _recovery_found;
			_recovery_found.clear();
			ImGui::CloseCurrentPopup();
			restore_recovery(file);
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE")))
		{
			std::error_code ignored;
			fs::remove(portable::utf8_path(_recovery_found), ignored);
			_recovery_found.clear();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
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
