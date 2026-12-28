// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "editor/panels/panel_host.h"
#include <string>
#include <vector>

namespace ui
{
	// A text of a widget which may be translated
	struct Translatable
	{
		std::string title;				// shown above it in the window
		std::string* text = nullptr;	// the text of the widget: as written, or "@KEY"
		std::string fallback;			// what is shown when the text is empty (the name of a form field)
		bool multiline = false;
	};

	// A small button opening the window of the translations of these texts, kept in the presentation
	void translations_button(PanelHost& host, const std::vector<Translatable>& items);
}
