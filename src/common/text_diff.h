// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <string>
#include <vector>

// What was removed from a text and added to it, by words inside the lines that changed
namespace text_diff
{
	struct Piece
	{
		enum Kind { Same, Removed, Added, Gap } kind = Same;	// Gap: lines that did not change, left out
		std::string text;									// the line breaks are in it
	};
	// The pieces in reading order, what was removed before what replaces it, with one line around each change
	std::vector<Piece> compare(const std::string& before, const std::string& after);
}
