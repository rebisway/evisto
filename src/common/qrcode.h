// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// QR codes (ISO/IEC 18004, model 2): a text becomes a square of dark and light modules, in the smallest version that
// holds it. One segment, numeric, alphanumeric or bytes (UTF-8), whichever the text allows.

#pragma once
#ifndef _QRCODE_H
#define _QRCODE_H

#include <cstdint>
#include <string>
#include <vector>

namespace qr
{
	// Part of the code that can be hidden or damaged: about 7, 15, 25 and 30 %
	enum class Level { Low, Medium, Quartile, High };

	struct Code
	{
		int size = 0;								// modules on a side, 21 to 177; 0 = no code
		std::vector<uint8_t> dark;					// row by row
		bool at(int x, int y) const { return dark[(size_t)y * size + x] != 0; }
	};

	// No code when the text is empty or too long (2953 bytes at most, 1273 at the highest level)
	Code encode(const std::string& text, Level level);
}

#endif
