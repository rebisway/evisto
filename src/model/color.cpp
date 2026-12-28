// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Colours as written in the files. Apart from the widgets, the core reads them too (see model/project.h).

#include "model/widget.h"
#include <cstdio>
#include <cstdlib>

namespace model
{
	std::string color_to_text(uint32_t rgba)
	{
		char b[16];
		snprintf(b, sizeof(b), "#%08X", rgba);
		return b;
	}

	// "#RRGGBBAA" or "#RRGGBB" (opaque)
	uint32_t color_from_text(const std::string& text, uint32_t fallback)
	{
		if ((text.size() != 7 && text.size() != 9) || text[0] != '#')
			return fallback;
		char* end = nullptr;
		const uint32_t value = (uint32_t)std::strtoul(text.c_str() + 1, &end, 16);
		if (*end != '\0')
			return fallback;
		return text.size() == 7 ? (value << 8) | 0xFF : value;
	}
}
