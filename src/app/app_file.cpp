// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Opening and saving. A presentation is a folder, or one .evo file: the same folder, compressed. A file is extracted into a
// working folder of the system's temporary folder, where the rest of the application finds it as any other one.

#include "app/app.h"
#include "editor/wires.h"
#include "app/modules_window.h"
#include "model/recording.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "app/link_manager.h"
#include "app/camera_controller.h"
#include "app/recording_manager.h"
#include "app/script_manager.h"
#include "app/history_manager.h"
#include "app/document_manager.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/portable.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include "script/pyscript.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <set>
#include <filesystem>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <csignal>
#include <unistd.h>
#endif

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	// A share of the network (two slashes, then the server): looking for such a file sends the credentials of the session to the server
	static bool is_network(const std::string& path)
	{
		return path.size() > 1 && (path[0] == '/' || path[0] == '\\') && (path[1] == '/' || path[1] == '\\');
	}

	// Writes the thumbnail of a presentation (an archive or a folder) to `copy`
	static bool extract_thumbnail(const std::string& file, const std::string& copy)
	{
		if (DocumentManager::is_archive(file))
		{
			std::string error;
			if (zip::extract_file(file, model::Presentation::thumbnail_name, copy, error))
				return true;
			Logger::warning(error);
			return false;
		}
		std::error_code ec;
		return fs::copy_file(portable::utf8_path(platform::combine(file, model::Presentation::thumbnail_name)), portable::utf8_path(copy), ec);
	}

	// Modification time of what holds the thumbnail of a presentation
	static bool thumbnail_time(const std::string& file, fs::file_time_type& time)
	{
		std::error_code ec;
		time = fs::last_write_time(portable::utf8_path(DocumentManager::is_archive(file) ? file : platform::combine(file, model::Presentation::thumbnail_name)), ec);
		return !ec;
	}

	// Brings the thumbnails of the linked presentations up to date. Each copy in the assets takes the modification time
	// of its source, so it is out of date exactly when the two differ. Only the thumbnail file of a linked presentation
	// is read, never the presentation itself: links between presentations (A to B to A) cannot loop, and each
	// image of the assets is handled once. Returns the number of images replaced.
	int App::update_thumbnails()
	{
		if (_presentation.folder().empty())
			return 0;
		int count = 0;
		std::set<std::string> done;
		for (const model::Slide& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() != model::WidgetType::Image || widget->link != model::LinkKind::Presentation)
					continue;
				const auto& image = static_cast<const model::ImageWidget&>(*widget);
				if (!image.thumbnail || !done.insert(image.file).second)
					continue;
				// done at the opening, before any consent: it writes in the assets alone, and calls no server of the network
				if (image.file.rfind(std::string(model::Presentation::assets_folder) + "/", 0) != 0 || !model::Presentation::inside(image.file) || is_network(image.target))
					continue;
				int ignored;
				const std::string source = linked_path(image.target, ignored);
				const fs::path asset = portable::utf8_path(_presentation.path_of(image.file));
				fs::file_time_type from;
				std::error_code ec;
				if (!platform::exists(source) || !thumbnail_time(source, from) || (fs::exists(asset, ec) && fs::last_write_time(asset, ec) == from))
					continue;
				const std::string copy = platform::combine(new_work_folder(), "thumbnail.png");
				if (!extract_thumbnail(source, copy))
					continue;
				fs::copy_file(portable::utf8_path(copy), asset, fs::copy_options::overwrite_existing, ec);
				if (ec)
					continue;
				fs::last_write_time(asset, from, ec);
				count++;
			}
		if (count > 0)
			_textures.clear();								// the next frame reads the new images
		return count;
	}

	std::string App::import_thumbnail(const std::string& file)
	{
		// named after the presentation, which names the image in the assets
		std::string stem = platform::file_name(file);
		if (const size_t dot = stem.rfind('.'); dot != std::string::npos && dot > 0)
			stem.resize(dot);
		const std::string copy = platform::combine(new_work_folder(), stem + ".png");
		std::string error;
		if (!extract_thumbnail(file, copy))
			return std::string();
		const std::string relative = _presentation.import_asset(copy, error);
		if (relative.empty())
			Logger::error(error);
		return relative;
	}

	std::string App::new_work_folder() { return DocumentManager::new_work_folder(); }
	void App::remove_work_folders(bool own) { DocumentManager::remove_work_folders(own); }
	const std::string& App::document() const { return _document_manager->path(); }
	bool App::can_open(const std::string& path) { return DocumentManager::can_open(path); }

	std::string App::ask_presentation()
	{
		// presentation.json stands for its folder
		const std::string filter = std::string("Evisto") + '\0' + "*" + DocumentManager::extension + ";" + model::Presentation::file_name + '\0' + '\0';
		const std::string file = platform::open_file_dialog(filter.c_str());
		return platform::file_name(file) == model::Presentation::file_name ? platform::parent_path(file) : file;
	}

	void App::ask_open()
	{
		const std::string file = ask_presentation();
		if (!file.empty())
			request(Pending::Open, file);
	}

	void App::ask_open_folder()
	{
		const std::string folder = platform::open_folder_dialog();
		if (!folder.empty())
			request(Pending::Open, folder);
	}

	bool App::open(const std::string& path)
	{
		std::string target, error;
		if (!_document_manager->open(path, _recording_manager->recording, target, error))
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_OPEN_FAILED"), target.c_str()), true);
			return false;
		}
		// a data file whose model has moved on shows the model, with its own data
		if (const std::string model = _document_manager->newer_model(target); !model.empty())
		{
			if (_document_manager->rebase(model, error))
				Logger::log("Model updated from " + model);
			else
				Logger::warning(error);
		}
		_app_data = false;
		_recording_manager->before_cut = model::Recording();		// of the presentation just left
		_wires->forget_talk_mode();
		media_clear();
		camera_clear();
		_textures.clear();
		_renderer->clear_drawings();
		_camera_controller->fit_pending = true;
		_slide = _widget = -1;
		_link_manager->arrive_slide = _link_manager->arrive_widget = -1;
		_link_manager->then_slide = _link_manager->then_widget = -1;
		if (!_link_manager->following)
			_link_manager->callers.clear();
		_link_manager->links_trusted = _link_manager->trust_choice = false;
		_script_manager->scripts_used = _script_manager->used_in_creation = _script_manager->talk_changed = false;
		if (_link_manager->following)
			restore_talk_state();
		else
			_script_manager->talk_states.clear();
		close_module();
		pyscript::forget_all();
		pyscript::set_data(_presentation.script_data);
		reset_channels();
		refresh_fields();									// before a widget takes the values of the former presentation for its own
		_script_manager->unreviewed.clear();
		_script_manager->step_key = nullptr;
		// scripts known by their hash run at once; the others wait for the review
		_script_manager->scripts_trusted = script_count() == 0 || _prefs.trusts(scripts_hash());
		_script_manager->scripts_allowed = _script_manager->scripts_trusted;
		_script_manager->open_scripts_dialog = !_script_manager->scripts_allowed;
		_script_manager->trust_scripts_choice = false;
		_modules->check(_presentation);
		if (script_count() > 0 && _script_manager->scripts_trusted)
			Logger::log("Scripts trusted: " + scripts_hash());
		reset_history();
		_modified = false;
		_autostart = _presentation.autostart && !_link_manager->following;	// a followed link keeps the current mode
		update_thumbnails();								// not a change of the presentation: it is done again at the next opening if not saved
		_prefs.add_recent(target);
		save_preferences();
		add_version("open");							// a change made outside Evisto becomes a version
		Logger::log("Opened " + target);
		status(i18n::fmt(TR("MSG_OPENED"), target.c_str()));
		check_files();
		return true;
	}

	// ---- Saving ----

	bool App::save()
	{
		// data entered in an application does not go into the model
		if (_app_data && !document().empty() && _presentation.model_file.empty())
			return save_data_file();
		return document().empty() ? save_as() : save_to(document());
	}

	// Asks for a file and saves there. False when cancelled or failed
	bool App::save_as()
	{
		std::string name = _presentation.title;
		if (name.empty() && !document().empty())
			name = platform::file_name(document());
		if (name.empty())
			name = "presentation";
		for (char& c : name)
			if (std::string("\\/:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32)
				c = '_';
		if (!DocumentManager::has_extension(name))
			name += DocumentManager::extension;
		const std::string filter = std::string("Evisto (*") + DocumentManager::extension + ")" + '\0' + "*" + DocumentManager::extension + '\0' + '\0';
		std::string file = platform::save_file_dialog(filter.c_str(), name);
		// typed without the extension: the dialog has not asked whether to replace the file which has it
		while (!file.empty() && !DocumentManager::has_extension(file))
		{
			file += DocumentManager::extension;
			if (platform::exists(file))
				file = platform::save_file_dialog(filter.c_str(), platform::file_name(file));
		}
		return !file.empty() && save_to(file);
	}

	// Same as save_as() for a presentation kept as a folder
	bool App::save_as_folder()
	{
		const std::string folder = platform::open_folder_dialog();
		if (folder.empty())
			return false;
		// never overwrite another presentation
		if (folder != document() && platform::exists(platform::combine(folder, model::Presentation::file_name)))
		{
			status(i18n::fmt(TR("MSG_FOLDER_HAS_PRESENTATION"), folder.c_str()), true);
			return false;
		}
		return save_to(folder);
	}

	bool App::save_to(std::string path)
	{
		keep_script_data(true);
		if (_script_manager->module_dirty && _script_manager->module_folder == _presentation.folder() && !write_module())
			return false;
		const std::string today = model::Meta::today();
		if (_presentation.meta.created.empty() || ((_modified || _presentation.meta.modified.empty()) && _presentation.meta.modified != today))
		{
			// not a step of undo
			if (_history->changed())
				commit();
			if (_presentation.meta.created.empty())
				_presentation.meta.created = today;
			_presentation.meta.modified = today;
			_history->replace_current(json::dump(_presentation.to_json(), false));
		}
		std::string error;
		bool moved = false;
		if (!_document_manager->save(path, _recording_manager->recording, [this](const std::string& folder) { return write_thumbnail(folder); }, error, moved))
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_SAVE_FAILED"), path.c_str()), true);
			return false;
		}
		_modified = _script_manager->talk_changed = _script_manager->used_in_creation = _app_data = false;
		_script_manager->talk_states.erase(talk_key());
		trust_scripts();
		add_version("save");
		if (moved || _prefs.last_document != path)
		{
			_prefs.add_recent(path);
			save_preferences();
		}
		status(i18n::fmt(TR("MSG_SAVED"), path.c_str()));
		return true;
	}
}
