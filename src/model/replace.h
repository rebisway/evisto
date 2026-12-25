// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Search and replacement in the texts, notes and scripts of a presentation

#pragma once
#include <string>
#include <vector>

namespace model
{
	class Presentation;

	struct TextMatch
	{
		int slide, widget;			// widget -1: the title or the notes of the slide
		std::string excerpt;		// the line of the first occurrence in this text
		int count;					// occurrences in this text
	};

	// The texts which contain `find`; with `with`, every occurrence is replaced by it. `match_case` false ignores the
	// case of the ASCII letters.
	// The substitutions {{...}} are left alone
	std::vector<TextMatch> replace_text(Presentation& presentation, const std::string& find, const std::string* with, bool match_case);
}
