// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "imgui_app.h"
#include <string>
#include <vector>

namespace ui
{
	struct Preferences;

	// Preferences window and interface themes.
	class PreferencesEditor
	{
	public:
		bool open = false;
		bool draw(Preferences& prefs);
		static void set_theme(Preferences& prefs, int theme);
		static imgui_app::Theme theme_of(int theme);
	};
}
