// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Opening of the .evo files by this copy of Evisto, for the current user. Windows only: elsewhere the package does it.

#pragma once

namespace association
{
	bool available();
	// The system opens the .evo files with this executable
	bool active();
	// Writes or removes what the installer writes, for this executable; false when the system refuses
	bool set(bool on);
}
