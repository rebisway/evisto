// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Data of a presentation encrypted with a passphrase: AES-256-GCM, the key derived by PBKDF2-SHA256. The passphrase lives
// in memory for the session and is never written. Windows only: elsewhere nothing can be sealed nor opened.

#pragma once
#include <string>

namespace secret
{
	void set_passphrase(const std::string& passphrase);
	bool has_passphrase();
	void forget();

	// The text sealed with the passphrase, in hexadecimal; empty without a passphrase
	std::string seal(const std::string& plain);
	// False when the passphrase is not the one which sealed, or the data were altered
	bool open(const std::string& sealed, std::string& plain);
}
