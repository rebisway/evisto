// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The lines of the log file, read again when it changes: filter, errors only, selection and copy

#pragma once
#include "imgui.h"
#include <functional>
#include <string>
#include <vector>

namespace ui
{
	class LogView
	{
	public:
		// Reads the file again when it changed, at most once per second
		void update();
		// `buttons`: drawn at the right of the first line, by the panel which holds the log
		void draw(ImFont* mono, bool light, const std::function<void()>& buttons);

	private:
		std::vector<std::string> _lines;
		ImGuiTextFilter _filter;
		double _checked = 0.0;						// ImGui time the file was looked at last
		long long _stamp = -1;						// write time of the file when it was read
		int _from = -1, _to = -1;					// selected lines, in either order
		bool _scroll = false, _errors_only = false;
	};
}
