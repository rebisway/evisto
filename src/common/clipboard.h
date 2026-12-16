// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Picture put in the clipboard of the system, for the other programs. The texts go through the one of ImGui.

#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace clipboard
{
	// `rgba`: opaque pixels, the first row at the top; `png`: the same picture, encoded. False when the clipboard refuses it
	bool set_picture(const std::vector<uint8_t>& rgba, int width, int height, const std::string& png);
}
