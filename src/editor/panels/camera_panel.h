// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the camera widgets

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class CameraWidget;
}
#include <vector>

namespace ui
{
	// Combo of the cameras; the list is read again each time it opens
	bool camera_combo(const char* id, std::string& name, std::vector<std::string>& known, const char* none_label);

	class CameraPanel
	{
	public:
		CameraPanel(PanelHost& host, std::vector<std::string>& names, bool& preview) : _host(host), _names(names), _preview(preview) {}
		void draw(model::CameraWidget& c);

	private:
		PanelHost& _host;
		std::vector<std::string>& _names;
		bool& _preview;								// the camera is tried in creation mode
	};
}
