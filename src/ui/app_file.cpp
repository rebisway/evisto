// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Opening and saving. A presentation is a folder, or one .evo file: the same folder, compressed. A file is extracted into a
// working folder of the system's temporary folder, where the rest of the application finds it as any other one.

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/portable.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include "script/pyscript.h"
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
	static constexpr const char* extension = ".evo";

	static std::string to_utf8(const fs::path& path)
	{
		const std::u8string s = path.generic_u8string();
		return std::string(s.begin(), s.end());
	}

	// True for a path that ends with ".evo", in any case
	static bool has_extension(const std::string& path)
	{
		const size_t n = std::string(extension).size();
		if (path.size() <= n)
			return false;
		std::string end = path.substr(path.size() - n);
		std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return end == extension;
	}

	static bool is_archive(const std::string& path)
	{
		return has_extension(path) && !platform::is_directory(path);
	}

	// ---- Working folders: <temporary folder>/evisto/<process>-<number> ----

	static long process_id()
	{
#ifdef _WIN32
		return (long)GetCurrentProcessId();
#else
		return (long)getpid();
#endif
	}

	// Whether a process still exists: the working folders of the others can be deleted
	static bool is_running(long process)
	{
#ifdef _WIN32
		HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)process);
		if (!h)
			return GetLastError() == ERROR_ACCESS_DENIED;
		DWORD code = 0;
		const bool running = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
		CloseHandle(h);
		return running;
#else
		return kill((pid_t)process, 0) == 0 || errno == EPERM;
#endif
	}

	static fs::path work_root()
	{
		return fs::u8path(portable::temp_folder()) / "evisto";
	}

	// A share of the network (two slashes, then the server): looking for such a file sends the credentials of the session to the server
	static bool is_network(const std::string& path)
	{
		return path.size() > 1 && (path[0] == '/' || path[0] == '\\') && (path[1] == '/' || path[1] == '\\');
	}

	// Writes the thumbnail of a presentation (an archive or a folder) to `copy`
	static bool extract_thumbnail(const std::string& file, const std::string& copy)
	{
		if (is_archive(file))
		{
			std::string error;
			if (zip::extract_file(file, model::Presentation::thumbnail_name, copy, error))
				return true;
			Logger::warning(error);
			return false;
		}
		std::error_code ec;
		return fs::copy_file(fs::u8path(platform::combine(file, model::Presentation::thumbnail_name)), fs::u8path(copy), ec);
	}

	// Modification time of what holds the thumbnail of a presentation
	static bool thumbnail_time(const std::string& file, fs::file_time_type& time)
	{
		std::error_code ec;
		time = fs::last_write_time(fs::u8path(is_archive(file) ? file : platform::combine(file, model::Presentation::thumbnail_name)), ec);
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
				const fs::path asset = fs::u8path(_presentation.path_of(image.file));
				fs::file_time_type from;
				std::error_code ec;
				if (!platform::exists(source) || !thumbnail_time(source, from) || (fs::exists(asset, ec) && fs::last_write_time(asset, ec) == from))
					continue;
				const std::string copy = platform::combine(new_work_folder(), "thumbnail.png");
				if (!extract_thumbnail(source, copy))
					continue;
				fs::copy_file(fs::u8path(copy), asset, fs::copy_options::overwrite_existing, ec);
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

	std::string App::new_work_folder()
	{
		static int count = 0;
		const fs::path folder = work_root() / (std::to_string(process_id()) + "-" + std::to_string(++count));
		std::error_code ec;
		fs::remove_all(folder, ec);						// left by a former process of the same number
		fs::create_directories(folder, ec);
#ifndef _WIN32
		fs::permissions(folder, fs::perms::owner_all, ec);	// the temporary folder may be shared between users
#endif
		return to_utf8(folder);
	}

	void App::remove_work_folders(bool own)
	{
		std::error_code ec;
		for (fs::directory_iterator it(work_root(), ec), end; !ec && it != end; it.increment(ec))
		{
			const long process = std::atol(to_utf8(it->path().filename()).c_str());
			std::error_code ignored;
			if (process > 0 && (process == process_id() ? own : !is_running(process)))
				fs::remove_all(it->path(), ignored);
		}
	}

	// ---- Opening ----

	const std::string& App::document() const
	{
		return _archive.empty() ? _presentation.folder() : _archive;
	}

	bool App::can_open(const std::string& path)
	{
		return is_archive(path) ? platform::exists(path) : platform::exists(platform::combine(path, model::Presentation::file_name));
	}

	std::string App::ask_presentation()
	{
		// presentation.json stands for its folder
		const std::string filter = std::string("Evisto") + '\0' + "*" + extension + ";" + model::Presentation::file_name + '\0' + '\0';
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
		std::error_code ec;
		std::string target = to_utf8(fs::absolute(fs::path(std::u8string(path.begin(), path.end())), ec));
		if (ec || target.empty())
			target = path;
		if (platform::file_name(target) == model::Presentation::file_name)
			target = platform::parent_path(target);
		const bool archive = is_archive(target);
		std::string error, folder = target;
		bool ok = true;
		if (archive)
		{
			folder = new_work_folder();
			ok = zip::unpack(target, folder, model::Presentation::file_name, error);
		}
		if (!ok || !_presentation.load(folder, error))
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_OPEN_FAILED"), target.c_str()), true);
			return false;
		}
		_recording.load(folder);
		_archive = archive ? target : std::string();
		media_clear();
		camera_clear();
		_textures.clear();
		_renderer.clear_drawings();
		_fit_pending = true;
		_slide = _widget = -1;
		_arrive_slide = _arrive_widget = -1;
		_then_slide = _then_widget = -1;
		if (!_following)
			_callers.clear();
		_links_trusted = _trust_choice = false;
		_scripts_used = _used_in_creation = _talk_changed = false;
		if (_following)
			restore_talk_state();
		else
			_talk_states.clear();
		pyscript::forget_all();
		pyscript::set_data(_presentation.script_data);
		_shared_start.clear();
		refresh_fields();									// before a widget takes the values of the former presentation for its own
		_unreviewed.clear();
		_step_key = nullptr;
		// scripts known by their hash run at once; the others wait for the review
		_scripts_trusted = script_count() == 0 || _prefs.trusts(scripts_hash());
		_scripts_allowed = _scripts_trusted;
		// the connections to the outside wait for the user's consent, each time
		_connections_allowed = false, _connections.clear(), _connection_values.clear(), _fields.clear_live();
		_open_scripts_dialog = !_scripts_allowed;
		_trust_scripts_choice = false;
		if (script_count() > 0 && _scripts_trusted)
			Logger::log("Scripts trusted: " + scripts_hash());
		reset_history();
		_modified = false;
		update_thumbnails();								// not a change of the presentation: it is done again at the next opening if not saved
		_prefs.add_recent(target);
		save_preferences();
		add_version("open");							// a change made outside Evisto becomes a version
		Logger::log("Opened " + target);
		status(i18n::fmt(TR("MSG_OPENED"), target.c_str()));
		return true;
	}

	// ---- Saving ----

	bool App::save()
	{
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
		if (!has_extension(name))
			name += extension;
		const std::string filter = std::string("Evisto (*") + extension + ")" + '\0' + "*" + extension + '\0' + '\0';
		std::string file = platform::save_file_dialog(filter.c_str(), name);
		// typed without the extension: the dialog has not asked whether to replace the file which has it
		while (!file.empty() && !has_extension(file))
		{
			file += extension;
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

	bool App::save_to(const std::string& path)
	{
		keep_script_data(true);
		if (_presentation.meta.dates && _modified && _presentation.meta.modified != model::Meta::today())
		{
			// not a step of undo
			if (_changed)
				commit();
			_presentation.meta.modified = model::Meta::today();
			_state = json::dump(_presentation.to_json(), false);
		}
		const bool archive = is_archive(path);
		const std::string former = _presentation.folder();
		// a file already has its working folder; a folder is copied into one
		const std::string folder = !archive ? path : _archive.empty() ? new_work_folder() : former;
		std::string error;
		bool ok = _presentation.save(folder, error);
		if (ok && !write_thumbnail(folder))
			Logger::warning(std::string("cannot write ") + model::Presentation::thumbnail_name);
		if (ok && !_recording.save(folder))
			error = std::string("cannot write ") + model::Recording::file_name, ok = false;
		if (ok && archive && !zip::pack(folder, path, error))
		{
			_presentation.use_folder(former);			// the next save must not stop at the working folder
			ok = false;
		}
		if (!ok)
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_SAVE_FAILED"), path.c_str()), true);
			return false;
		}
		const bool moved = path != document();
		_archive = archive ? path : std::string();
		_modified = _talk_changed = _used_in_creation = false;
		_talk_states.erase(talk_key());
		trust_scripts();
		add_version("save");
		if (moved)
		{
			_prefs.add_recent(path);
			save_preferences();
		}
		status(i18n::fmt(TR("MSG_SAVED"), path.c_str()));
		return true;
	}
}
