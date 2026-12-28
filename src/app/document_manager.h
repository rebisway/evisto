// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/presentation.h"
#include <functional>
#include <string>

namespace model { class Recording; }

namespace ui
{
	// The current document and its storage, whether a folder or an Evisto archive.
	class DocumentManager
	{
	public:
		model::Presentation& presentation() { return _presentation; }
		const std::string& path() const;
		void reset();
		void use_archive(const std::string& path) { _archive = path; }
		bool open(const std::string& path, model::Recording& recording, std::string& target, std::string& error);
		bool save(const std::string& path, model::Recording& recording, const std::function<bool(const std::string&)>& thumbnail, std::string& error, bool& moved);
		// Replaces what an opened data file shows by its model, with the data of the file; the path stays the data file's
		bool rebase(const std::string& model, std::string& error);
		// The model of the data file at `path`, when it was changed after it; empty otherwise
		std::string newer_model(const std::string& path) const;
		static bool can_open(const std::string& path);
		static bool has_extension(const std::string& path);
		static bool is_archive(const std::string& path);
		static std::string new_work_folder();
		static void remove_work_folders(bool own);
		static long this_process();
		static bool process_runs(long process);
		static constexpr const char* extension = ".evo";

	private:
		model::Presentation _presentation;
		std::string _archive;
	};
}
