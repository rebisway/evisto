// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Portable mode, for a USB key: a file named `portable` beside the executable. Everything the program keeps (preferences,
// history, libraries of the user, working files) is then in the `data` folder beside it, and nothing is written elsewhere
// on the computer: no folder of the user, no temporary folder of the system, no registry.

#pragma once
#ifndef _PORTABLE_H
#define _PORTABLE_H

#include <string>

namespace portable
{
	static constexpr const char* marker = "portable";

	bool active();
	// Folder of the data of the program: `data` beside the executable when portable, else the one of the system
	std::string data_folder();
	// Folder for temporary files: `data/tmp` when portable, else the one of the system
	std::string temp_folder();
}

#endif
