// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Window that names the selected widgets, in each language, and gives them a picture before they are written to a file (.evw)

#pragma once
#include "model/plugin_info.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace view { class Textures; }

namespace ui
{
	class WidgetExportWindow
	{
	public:
		enum class Choice { None, Keep, SaveAs };	// Keep: in the library of the user
		// `settle`: frames the controls of the scripts need before a picture of them is taken
		explicit WidgetExportWindow(int settle) : _settle(settle) {}
		void open(const model::PluginInfo& info, const std::string& language);
		void close() { _open = false; }
		bool is_open() const { return _open; }
		Choice draw(view::Textures& textures, const std::function<void(const std::string&)>& failed);
		model::PluginInfo info() const;				// without the empty texts
		const std::string& language() const { return _language; }	// of the texts being written
		const std::string& picture() const { return _picture; }	// PNG file, empty = none

		// The application draws the widgets for a few frames, then gives their picture
		bool capturing() const { return _open && _capture_until >= 0; }
		bool capture_due() const;
		void set_picture(const std::vector<uint8_t>& rgba, int width, int height);
		void end_capture() { _capture_until = -1; }

	private:
		void capture();
		void choose_picture(const std::function<void(const std::string&)>& failed);	// a file of the user
		bool write_picture(const uint8_t* rgba, int width, int height);

		int _settle;
		bool _open = false;
		model::PluginInfo _info;
		std::string _language, _picture, _folder;	// folder: a working one, for the pictures
		int _capture_until = -1;					// frame up to which the picture is taken again; -1 = kept as it is
		int _serial = 0;
	};
}
