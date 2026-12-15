// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// String resources of a language. A language file (lang/<code>.txt) holds one KEY=value per line;
// escapes \n, \t and \\ are decoded. The key "@lang" is the name of the language written in that language.

#pragma once
#ifndef _LANG_H
#define _LANG_H

#include <map>
#include <string>
#include <vector>

class Lang
{
public:
	// Code of the loaded language
	static std::string name() { return _name; }
	// Codes of the language files of a folder
	static std::vector<std::string> languages(const std::string& folder);
	// "@lang" value of a language file, empty if the file has none
	static std::string language_name(const std::string& file);
	// Loads a language file; `code` is remembered as the current language
	static void load(const std::string& code, const std::string& file);
	// Value of a key; a missing key answers the key itself
	static const char* l(const std::string& key);
	static std::string t(const std::string& key) { return l(key); }

private:
	static std::map<std::string, std::string> read(const std::string& file);
	static std::map<std::string, std::string> _values;
	static std::string _name;
};

#endif
