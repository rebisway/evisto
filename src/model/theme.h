// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Colour themes: a palette given to the whole presentation in one click

#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace model
{
	class Presentation;

	struct Theme
	{
		const char* name;							// saved in the presentation; the key of its label is THEME_ + name in capitals
		uint32_t slide, border, ring, title;		// 0xRRGGBB
		uint32_t text, muted;						// texts, and texts in the background
		uint32_t accents[5];
	};

	const std::vector<Theme>& themes();
	// The theme of that name; the first one, the default look, when there is none
	const Theme& theme_named(const std::string& name);

	// Gives the presentation the colours of `to`. The colours close to a role of its former theme take the same role
	// in the new one, so the slides keep their meaning; the colours chosen by hand stay
	void apply_theme(Presentation& p, const Theme& to);
}
