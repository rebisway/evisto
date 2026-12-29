// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Command palette (Ctrl+K): one search for the actions, the slides, the widgets and the channels

#pragma once
#include <functional>
#include <string>
#include <vector>

namespace ui
{
	struct PaletteEntry
	{
		std::string label, detail;					// detail: its kind or its shortcut
		std::function<void()> run;
	};

	class CommandPalette
	{
	public:
		void open(const std::string& query = {});
		// `list` gives the entries; called only while the palette is shown
		void draw(const std::function<std::vector<PaletteEntry>()>& list);

	private:
		std::string _query;
		int _index = 0;
		bool _requested = false;
	};
}
