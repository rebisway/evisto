// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Opening and saving. A presentation is a folder, or one .evo file: the same folder, compressed. A file is extracted into a
// working folder of the system's temporary folder, where the rest of the application finds it as any other one.

#include "ui/document_manager.h"
#include "model/recording.h"
#include "common/logger.h"
#include "common/portable.h"
#include "common/zip.h"
#include "imgui_app_platform.h"
#include <algorithm>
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
	static std::string to_utf8(const fs::path& path)
	{
		const std::u8string s = path.generic_u8string();
		return std::string(s.begin(), s.end());
	}

	// True for a path that ends with ".evo", in any case
	bool DocumentManager::has_extension(const std::string& path)
	{
		const size_t n = std::string(extension).size();
		if (path.size() <= n)
			return false;
		std::string end = path.substr(path.size() - n);
		std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return end == extension;
	}

	bool DocumentManager::is_archive(const std::string& path)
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

	std::string DocumentManager::new_work_folder()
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

	void DocumentManager::remove_work_folders(bool own)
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

	const std::string& DocumentManager::path() const
	{
		return _archive.empty() ? _presentation.folder() : _archive;
	}

	bool DocumentManager::can_open(const std::string& path)
	{
		return is_archive(path) ? platform::exists(path) : platform::exists(platform::combine(path, model::Presentation::file_name));
	}

	void DocumentManager::reset()
	{
		_presentation = model::Presentation();
		_archive.clear();
	}

	bool DocumentManager::open(const std::string& path, model::Recording& recording, std::string& target, std::string& error)
	{
		std::error_code ec;
		target = to_utf8(fs::absolute(fs::path(std::u8string(path.begin(), path.end())), ec));
		if (ec || target.empty())
			target = path;
		if (platform::file_name(target) == model::Presentation::file_name)
			target = platform::parent_path(target);
		const bool archive = is_archive(target);
		std::string folder = target;
		bool ok = true;
		if (archive)
		{
			folder = new_work_folder();
			ok = zip::unpack(target, folder, model::Presentation::file_name, error);
		}
		if (!ok || !_presentation.load(folder, error))
			return false;
		recording.load(folder);
		_archive = archive ? target : std::string();
		return true;
	}

	bool DocumentManager::save(const std::string& path, model::Recording& recording, const std::function<bool(const std::string&)>& thumbnail, std::string& error, bool& moved)
	{
		const bool archive = is_archive(path);
		const std::string former = _presentation.folder();
		// a file already has its working folder; a folder is copied into one
		const std::string folder = !archive ? path : _archive.empty() ? new_work_folder() : former;
		bool ok = _presentation.save(folder, error);
		if (ok && !thumbnail(folder))
			Logger::warning(std::string("cannot write ") + model::Presentation::thumbnail_name);
		if (ok && !recording.save(folder))
			error = std::string("cannot write ") + model::Recording::file_name, ok = false;
		if (ok && archive && !zip::pack(folder, path, error))
		{
			_presentation.use_folder(former);			// the next save must not stop at the working folder
			ok = false;
		}
		if (!ok)
			return false;
		moved = path != this->path();
		_archive = archive ? path : std::string();
		return true;
	}
}
