// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The widget files (.evw): the ones of the user, kept in the folder "widgets" of the data, and the ones delivered with Evisto

#pragma once
#include "model/plugin_info.h"
#include <map>
#include <string>
#include <vector>

namespace ui
{
	class WidgetFiles
	{
	public:
		static constexpr const char* extension = ".evw";
		// Inside a file
		static constexpr const char* manifest_name = "manifest.json";
		static constexpr const char* thumbnail_name = "thumbnail.png";
		struct Meta { model::PluginInfo info; std::string thumbnail; };	// thumbnail: extracted PNG, empty = none

		void load();
		void load_once();
		const std::vector<std::string>& own() const { return _own; }	// sorted by name
		const std::vector<std::string>& delivered() const { return _delivered; }
		// The manifest and the thumbnail of a file, read once: the thumbnail is extracted into a working folder of the
		// session. The reference holds until the next load(), find() or forget()
		const Meta& meta(const std::string& file);
		void forget(const std::string& file) { _meta.erase(file); }	// changed: its manifest is read again
		std::string find(std::string id);			// the file of the user with this system name, or empty; by value: it may come from meta(), which this clears
		// Copies a file into the library: a new version of a component replaces it, another one of the same name gets a number
		bool keep(const std::string& file);
		// Where a component is written in the library, under its name in `language`
		std::string place_for(const model::PluginInfo& info, const std::string& language);

	private:
		static std::string root();

		std::vector<std::string> _own, _delivered;
		std::map<std::string, Meta> _meta;			// by file; cleared when the library is read again
		std::string _cache;							// working folder of the extracted manifests and thumbnails
		int _serial = 0;							// their names: the textures are kept by path
		bool _loaded = false;
	};
}
