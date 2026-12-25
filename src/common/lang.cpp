// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/lang.h"
#include "imgui_app_platform.h"

namespace platform = imgui_app::platform;

std::map<std::string, std::string> Lang::_values;
std::string Lang::_name;

// Decodes \n, \t and \\; any other escaped character is kept as it is
static std::string unescape(const std::string& s)
{
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] != '\\' || i + 1 == s.size())
		{
			out += s[i];
			continue;
		}
		const char c = s[++i];
		out += c == 'n' ? '\n' : c == 't' ? '\t' : c;
	}
	return out;
}

std::vector<std::string> Lang::languages(const std::string& folder)
{
	std::vector<std::string> result;
	for (const std::string& file : platform::list_files(folder))
		if (file.size() > 4 && file.compare(file.size() - 4, 4, ".txt") == 0)
			result.push_back(file.substr(0, file.size() - 4));
	return result;
}

std::map<std::string, std::string> Lang::read(const std::string& file)
{
	std::map<std::string, std::string> result;
	std::string text;
	if (!platform::read_text(file, text))
		return result;
	for (const std::string& line : platform::split_lines(text))
	{
		// a line without '=' (blank, comment) is not a key
		const size_t index = line.find('=');
		if (index != std::string::npos && index > 0)
			result[line.substr(0, index)] = unescape(line.substr(index + 1));
	}
	return result;
}

std::string Lang::language_name(const std::string& file)
{
	// cached: the language combo of the preferences asks at every frame
	static std::map<std::string, std::string> names;
	auto it = names.find(file);
	if (it == names.end())
	{
		const auto values = read(file);
		const auto name = values.find("@lang");
		it = names.insert({ file, name == values.end() ? std::string() : name->second }).first;
	}
	return it->second;
}

void Lang::load(const std::string& code, const std::string& file)
{
	_name = code;
	_values = read(file);
}

const char* Lang::l(const std::string& key)
{
	// std::map keeps the strings in place: the pointer stays valid
	auto it = _values.find(key);
	if (it == _values.end())
		it = _values.insert({ key, key }).first;
	return it->second.c_str();
}
