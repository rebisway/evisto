// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// SHA-256 (FIPS 180-4) of a byte string

#pragma once
#include <string>

namespace sha256
{
	// The digest as 64 lowercase hexadecimal digits
	std::string hex(const std::string& data);
}
