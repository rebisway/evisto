// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/i18n.h"
#include "common/lang.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#ifdef _WIN32
#include <Windows.h>
#endif

namespace platform = imgui_app::platform;

namespace i18n
{
	static const char* fallback_language = "en-us";
	static std::map<std::string, std::string> cache;			// key -> translation; std::map keeps the pointers valid

	// Folder of the language files: beside the executable, else up the tree (run from a build folder of the sources)
	static std::string lang_folder()
	{
		static std::string found;
		if (!found.empty())
			return found;
		const std::string exe = platform::executable_folder();
		const std::string candidates[] = { platform::combine(exe, "lang"), platform::combine(exe, "../lang"),
			platform::combine(exe, "../../lang"), platform::combine(exe, "../../../lang") };
		for (const std::string& c : candidates)
			if (platform::exists(platform::combine(c, std::string(fallback_language) + ".txt")))
				return found = c;
		return found = candidates[0];
	}

	// Language of the system as "xx-yy"
	static std::string system_language()
	{
		std::string code = fallback_language;
#ifdef _WIN32
		wchar_t name[LOCALE_NAME_MAX_LENGTH];
		if (GetUserDefaultLocaleName(name, LOCALE_NAME_MAX_LENGTH) > 0)
		{
			code.clear();
			for (wchar_t* p = name; *p; p++)
				code += (char)std::tolower(*p);
		}
#else
		const char* lang = std::getenv("LANG");
		if (lang && std::strlen(lang) >= 5)
		{
			code = std::string(lang, 5);
			std::replace(code.begin(), code.end(), '_', '-');
			std::transform(code.begin(), code.end(), code.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		}
#endif
		return code;
	}

	std::vector<std::pair<std::string, std::string>> languages()
	{
		std::vector<std::pair<std::string, std::string>> result;
		for (const std::string& code : Lang::languages(lang_folder()))
		{
			const std::string name = Lang::language_name(platform::combine(lang_folder(), code + ".txt"));
			result.push_back({ code, name.empty() ? code : name });
		}
		std::sort(result.begin(), result.end());
		return result;
	}

	// A missing language falls back on another country of the same language ("fr-ca" -> "fr-fr"), else English
	void load(const std::string& requested)
	{
		cache.clear();
		const auto available = languages();
		auto has = [&](const std::string& c) { return std::any_of(available.begin(), available.end(), [&](const auto& l) { return l.first == c; }); };
		std::string code = requested.empty() ? system_language() : requested;
		if (!has(code))
		{
			const std::string prefix = code.substr(0, 2);
			code = fallback_language;
			for (const auto& l : available)
				if (l.first.rfind(prefix, 0) == 0)
					code = l.first;
		}
		Logger::log("Language " + code + " from " + lang_folder());
		Lang::load(code, platform::combine(lang_folder(), code + ".txt"));
	}

	std::string current() { return Lang::name(); }

	std::string tr(const std::string& key)
	{
		const size_t id = key.find("##");
		if (id == std::string::npos)
			return Lang::t(key);
		if (id == 0)
			return key;
		return Lang::t(key.substr(0, id)) + key.substr(id);
	}

	const char* tr(const char* key)
	{
		auto it = cache.find(key);
		if (it == cache.end())
			it = cache.insert({ key, tr(std::string(key)) }).first;
		return it->second.c_str();
	}

	static const Texts* presented = nullptr;

	static std::string chosen_language;

	void set_texts(const Texts* texts) { presented = texts; }
	void set_text_language(const std::string& code) { chosen_language = code; }
	std::string text_language() { return chosen_language.empty() ? current() : chosen_language; }

	std::string shown_language()
	{
		const std::string wanted = text_language();
		return !presented || presented->count(wanted) ? wanted : "en-us";
	}

	const char* local(const std::string& text)
	{
		if (text.size() < 2 || text[0] != '@')
			return text.c_str();
		if (presented)
			for (const std::string& language : { text_language(), std::string("en-us") })
				if (const auto texts = presented->find(language); texts != presented->end())
					if (const auto found = texts->second.find(text.substr(1)); found != texts->second.end())
						return found->second.c_str();
		if (presented)
			for (const auto& [language, texts] : *presented)
				if (const auto found = texts.find(text.substr(1)); found != texts.end())
					return found->second.c_str();
		return tr(text.c_str() + 1);
	}

	std::string fmt(const char* format, ...)
	{
		char buf[2048];
		va_list args;
		va_start(args, format);
		vsnprintf(buf, sizeof(buf), format, args);
		va_end(args);
		return buf;
	}
}
