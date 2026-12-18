// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets as plugins: the selected widgets, with their scripts and the files they use, are written into one .evw file (a zip
// holding widgets.json and assets/), and read back into the slide of another presentation. The scripts of a plugin wait for
// the review of the user, as every script that comes from outside.

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include <filesystem>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	static constexpr const char* plugin_file = "widgets.json";
	static constexpr const char* plugin_extension = ".evw";

	static bool has_extension(const std::string& path)
	{
		const size_t n = std::char_traits<char>::length(plugin_extension);
		if (path.size() <= n)
			return false;
		std::string end = path.substr(path.size() - n);
		std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return end == plugin_extension;
	}

	bool App::export_plugin(const std::string& path)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return false;
		const std::vector<int> selected = selection();
		if (selected.empty())
		{
			status(TR("MSG_PLUGIN_SELECT"), true);
			return false;
		}
		std::string file = path;
		if (file.empty())
		{
			const std::string filter = std::string(TR("FILTER_PLUGIN")) + '\0' + "*" + plugin_extension + '\0' + '\0';
			file = platform::save_file_dialog(filter.c_str(), "widget" + std::string(plugin_extension));
			if (file.empty())
				return false;
		}
		if (!has_extension(file))
			file += plugin_extension;

		// the widgets, and a copy of the files they use in a working folder that is packed
		model::Presentation holder;
		const std::string folder = new_work_folder();
		holder.use_folder(folder);
		json::Value list = json::Value::array();
		for (int i : selected)
		{
			json::Value w = _presentation.slides[_slide].widgets[i]->to_json();
			bring_files(w, _presentation.folder(), holder);
			list.add(std::move(w));
		}
		json::Value root = json::Value::object();
		root.set("format", 1).set("widgets", std::move(list));
		std::string error;
		bool ok = platform::make_directories(platform::combine(folder, model::Presentation::assets_folder))
			&& platform::write_text(platform::combine(folder, plugin_file), json::dump(root) + "\n");
		if (ok)
			ok = zip::pack(folder, file, error);
		std::error_code ignored;
		fs::remove_all(fs::u8path(folder), ignored);
		if (!ok)
		{
			Logger::error("Widget file: " + error);
			status(i18n::fmt(TR("MSG_PLUGIN_EXPORT_FAILED"), file.c_str()), true);
			return false;
		}
		status(i18n::fmt(TR("MSG_PLUGIN_EXPORTED"), file.c_str()));
		return true;
	}

	bool App::import_plugin(const std::string& path)
	{
		std::string file = path;
		if (file.empty())
		{
			const std::string filter = std::string(TR("FILTER_PLUGIN")) + '\0' + "*" + plugin_extension + '\0' + '\0';
			file = platform::open_file_dialog(filter.c_str());
			if (file.empty())
				return false;
		}
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			status(TR("MSG_PASTE_SLIDE_FIRST"), true);
			return false;
		}
		// the files are copied into the presentation, which must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return false;
		}
		const std::string folder = new_work_folder();
		std::string error, text;
		json::Value root;
		bool ok = zip::unpack(file, folder, plugin_file, error) && platform::read_text(platform::combine(folder, plugin_file), text) && json::parse(text, root);
		if (!ok || root.get("widgets").items.empty())
		{
			std::error_code ignored;
			fs::remove_all(fs::u8path(folder), ignored);
			Logger::error("Widget file " + file + ": " + (error.empty() ? "not a widget file" : error));
			status(i18n::fmt(TR("MSG_PLUGIN_IMPORT_FAILED"), file.c_str()), true);
			return false;
		}
		std::vector<std::unique_ptr<model::Widget>> added;
		for (json::Value w : root.get("widgets").items)
		{
			bring_files(w, folder, _presentation);
			if (auto widget = model::Widget::from_json(w))
				added.push_back(std::move(widget));
		}
		std::error_code ignored;
		fs::remove_all(fs::u8path(folder), ignored);
		if (added.empty())
			return false;
		const bool scripts = has_script(root);
		insert_widgets(std::move(added));
		_presentation.apply_styles();
		touch();
		if (scripts)
			_scripts_allowed = _scripts_trusted = false, _open_scripts_dialog = true;	// the scripts of others are reviewed first
		status(i18n::fmt(TR("MSG_PLUGIN_IMPORTED"), platform::file_name(file).c_str()));
		return true;
	}
}
