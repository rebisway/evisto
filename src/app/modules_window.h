// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The window of the modules: those installed and those of the list of evisto-modules

#pragma once
#include <set>
#include <string>

namespace model { class Presentation; }

namespace ui
{
	class ModulesWindow
	{
	public:
		void open() { _requested = true; }
		// The modules of a presentation are the drivers of its database connections; a missing one is offered at its opening
		void check(const model::Presentation& presentation);
		void draw(bool wait);						// wait: another question of the opening comes first

	private:
		bool _requested = false;
		std::set<std::string> _missing;				// used by the presentation, not installed
		std::string _failure;						// of the last removal or installation from a file
		std::string _unsigned;						// package waiting for the confirmation of the user
	};
}
