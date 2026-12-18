// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Grammar engine written in Python (grammar-engine), run by an embedded Python 3.12 or later loaded on first use

#pragma once
#include <functional>
#include <string>

namespace pygrammar
{
	// Loads Python and the engine the first time; false when either is missing (the C++ rules are used instead).
	// known: the spelling dictionary of the application, called by the engine.
	bool available(const std::function<bool(const std::string&)>& known);
	// Issues of a paragraph as a JSON array (rule, start, end, arg, message, confidence, suggestions); empty on failure.
	// language: of the text; ui: of the messages; ignored: rules separated by commas.
	std::string check(const std::string& language, const std::string& ui, const std::string& ignored, const std::string& text);
	// Whether the engine is shipped with this copy (its folder found beside the executable), without loading Python.
	// The default edition leaves it out: then only the spelling is checked.
	bool installed();
	std::string last_error();
	void finalize();
}
