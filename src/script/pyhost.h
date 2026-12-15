// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The embedded Python 3.12 or later, shared by the grammar engine and the scripts of the slides. It is loaded the first
// time it is needed (on Windows python3.dll is delay loaded) and used from the main thread only.

#pragma once
#include <string>

namespace pyhost
{
	// Loads Python the first time; false when it is missing or disabled (EVISTO_NO_PYTHON), with the reason in `error`
	bool initialize(std::string& error);
	bool initialized();
	// "3.12.7", empty when Python is not loaded
	std::string version();
	void finalize();
}
