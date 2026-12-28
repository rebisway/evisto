// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Languages of the interface. The code only knows English keys (MENU_FILE, BTN_SAVE...); every language has its
// file in the lang folder. A key missing from a file is shown as the key itself.

#pragma once
#ifndef _I18N_H
#define _I18N_H

#include <string>
#include <utility>
#include <vector>

namespace i18n
{
	// The languages available (code, name written in that language), sorted by code
	std::vector<std::pair<std::string, std::string>> languages();
	// Loads a language by its code; an empty code is the language of the system
	void load(const std::string& requested);
	// Code of the language in use
	std::string current();
	// Translation of a key; a suffix "##id" (ImGui identifier) is kept
	std::string tr(const std::string& key);
	const char* tr(const char* key);
	// A text of a presentation: "@KEY" is shown in the language of the interface, anything else as written
	const char* local(const std::string& text);
	// printf-like formatting
	std::string fmt(const char* format, ...);
}

#define TR(key) i18n::tr(key)

#endif
