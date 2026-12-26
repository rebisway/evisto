// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Renaming of a channel wherever the presentation names it

#pragma once
#include <string>
#include <vector>
#include <utility>

namespace model
{
	class Presentation;
	class Widget;

	// A name a channel can take: no space and none of the signs of the conditions, substitutions and expressions
	bool channel_name(const std::string& name);
	// Renames `from` in the widgets, their conditions, texts, expressions and scripts, and in the kept data.
	// Returns the number of places changed
	int rename_channel(Widget& widget, const std::string& from, const std::string& to);	// in one widget
	int rename_channel(Presentation& presentation, const std::string& from, const std::string& to);
	// The renames it makes: a channel of a project takes the other four with it, or none when its suffix changes
	std::vector<std::pair<std::string, std::string>> renamed_with(const Presentation& presentation, const std::string& from, const std::string& to);
}
