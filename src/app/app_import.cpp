// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Import of the presentations of other programs: the file is read into a new presentation, opened as unsaved next to the
// original under the name of an .evo file.

#include "app/app.h"
#include "settings/preferences.h"
#include "common/portable.h"
#include "app/document_manager.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "import/importer.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <filesystem>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	void App::ask_import()
	{
		const std::string filter = std::string(TR("FILTER_OFFICE")) + '\0' + "*.pptx;*.odp" + '\0' + '\0';
		const std::string file = platform::open_file_dialog(filter.c_str());
		if (!file.empty())
			request(Pending::Import, file);
	}

	bool App::import_office(const std::string& path)
	{
		std::string ext = import::extension(path), error;
		const std::string scratch = new_work_folder(), folder = new_work_folder();
		model::Presentation imported;
		imported.use_folder(folder);
		imported.language = _presentation.language;
		bool ok = false;
		if (ext == ".pptx")
			ok = import::import_pptx(path, scratch, imported, error);
		else if (ext == ".odp")
			ok = import::import_odp(path, scratch, imported, error);
		else
			error = "unknown format";
		std::error_code ignored;
		fs::remove_all(portable::utf8_path(scratch), ignored);
		if (ok)
		{
			if (imported.title.empty())
			{
				imported.title = platform::file_name(path);
				imported.title.resize(imported.title.size() - ext.size());
			}
			ok = imported.save(folder, error);
		}
		if (!ok)
		{
			Logger::error("Import of " + path + ": " + error);
			status(i18n::fmt(TR("MSG_IMPORT_DOCUMENT_FAILED"), path.c_str()), true);
			return false;
		}
		if (!open(folder))
			return false;
		// it will be saved as an .evo file beside the original, under a name not taken yet
		std::string target = path.substr(0, path.size() - ext.size());
		for (int i = 2; platform::exists(target + ".evo"); i++)
			target = path.substr(0, path.size() - ext.size()) + "-" + std::to_string(i);
		_document_manager->use_archive(target + ".evo");
		_prefs.recent.erase(std::remove(_prefs.recent.begin(), _prefs.recent.end(), folder), _prefs.recent.end());
		_prefs.last_document.clear();
		save_preferences();
		if (_presentation.styles.empty())
			default_styles();
		_modified = true;
		status(i18n::fmt(TR("MSG_IMPORTED_DOCUMENT"), platform::file_name(path).c_str(), (int)_presentation.slides.size()));
		return true;
	}
}
