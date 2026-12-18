// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "analysis/checker.h"
#include "analysis/pygrammar.h"
#include "common/i18n.h"
#include "common/json.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <set>

namespace platform = imgui_app::platform;

namespace analysis
{
	static constexpr size_t max_cached_paragraphs = 20000;

	// Code of a Hunspell dictionary for a language: "fr", "en-US" -> "fr", "en_US"
	static std::string dictionary_code(const std::string& language)
	{
		std::string code = language;
		std::replace(code.begin(), code.end(), '-', '_');
		return code;
	}

	// The French lexicon, delivered with grammar-engine: beside the executable or in a source tree up the folders
	static std::string lexicon_file(const std::string& language)
	{
		const std::string file = language.substr(0, 2) + ".lex";
		std::string dir = platform::executable_folder();
		for (int up = 0; up < 5; up++, dir = platform::combine(dir, ".."))
			for (const char* sub : { "grammar-engine/data", "grammar-engine/grammar_engine/data", "third/grammar-engine/grammar_engine/data" })
			{
				const std::string path = platform::combine(platform::combine(dir, sub), file);
				if (platform::exists(path))
					return path;
			}
		return "";
	}

	void Checker::configure(const std::string& language, bool spelling, bool grammar, const std::string& ignored, const std::string& ui)
	{
		const std::string code = dictionary_code(language);
		if (spelling && code != _spell_code)
		{
			_spell_code = code;
			_spell.load(code);
			_version++;
		}
		if (spelling != _spelling || grammar != _grammar)
			_version++;
		_spelling = spelling;
		_grammar = grammar && pygrammar::installed();		// the default edition checks the spelling only
		if (language != _language || ignored != _ignored || ui != _ui)
		{
			if (language.substr(0, 2) != _language.substr(0, 2))
				_lexicon_tried = false;
			_language = language;
			_ignored = ignored;
			_ui = ui;
			reset_grammar();
		}
	}

	// Reads the rules ignored for the current language and empties the cache: every paragraph is checked again
	void Checker::reset_grammar()
	{
		_cache.clear();
		_version++;
		const std::string lang = _language.substr(0, 2);
		_engine.set_language(lang);
		std::set<std::string> rules;
		for (size_t pos = 0; pos < _ignored.size();)
		{
			size_t comma = _ignored.find(',', pos);
			if (comma == std::string::npos)
				comma = _ignored.size();
			if (comma > pos)
				rules.insert(_ignored.substr(pos, comma - pos));
			pos = comma + 1;
		}
		_engine.set_ignored(rules);
		if (!_lexicon_tried && lang == "fr")
		{
			_lexicon_tried = true;
			const std::string file = lexicon_file(lang);
			if (!file.empty() && _lexicon.load(file))
				Logger::log("Lexicon: " + file);
		}
		_engine.set_lexicon(lang == "fr" && _lexicon.loaded() ? &_lexicon : nullptr);
		_engine.set_dictionary([this](const std::string& w) { return _spell.available() && _spell.check(w); });
	}

	void Checker::spelling_errors(const char* line, int length, bool markdown, std::vector<std::pair<int, int>>& out)
	{
		out.clear();
		if (spelling())
			_spell.find_errors(line, length, markdown, out);
	}

	std::vector<std::string> Checker::suggest(const std::string& word)
	{
		return _spell.available() ? _spell.suggest(word) : std::vector<std::string>();
	}

	void Checker::ignore_word(const std::string& word)
	{
		_spell.ignore(word);
		_cache.clear();
		_version++;
	}

	void Checker::add_word(const std::string& word)
	{
		_spell.add(word);
		_cache.clear();
		_version++;
	}

	const std::vector<grammar::Issue>& Checker::issues(const std::string& paragraph)
	{
		static const std::vector<grammar::Issue> none;
		if (!_grammar)
			return none;
		// the Python engine when it can run, else the rules written in C++
		const bool python = pygrammar::available([this](const std::string& w) { return _spell.available() && _spell.check(w); });
		if (python != _python)
		{
			_python = python;
			_cache.clear();
		}
		if (_cache.size() > max_cached_paragraphs)
			_cache.clear();
		auto it = _cache.find(paragraph);
		if (it != _cache.end())
			return it->second;
		std::vector<grammar::Issue> found;
		json::Value root;
		if (python && json::parse(pygrammar::check(_language.substr(0, 2), _ui, _ignored, paragraph), root))
		{
			for (const json::Value& v : root.items)
			{
				grammar::Issue is;
				is.rule = v.str("rule");
				is.start = (int)v.get("start").number;
				is.end = (int)v.get("end").number;
				is.arg = v.str("arg");
				is.message = v.str("message");
				is.confidence = (float)v.get("confidence").number;
				for (const json::Value& s : v.get("suggestions").items)
					is.suggestions.push_back(s.string);
				found.push_back(is);
			}
			// the extra spaces are only looked for by the C++ rules
			for (const grammar::Issue& is : _engine.check_paragraph(paragraph))
				if (is.rule == "any.spaces" && std::none_of(found.begin(), found.end(), [&](const grammar::Issue& o) { return is.start < o.end && o.start < is.end; }))
					found.push_back(is);
			std::sort(found.begin(), found.end(), [](const grammar::Issue& a, const grammar::Issue& b) { return a.start < b.start; });
		}
		else
			found = _engine.check_paragraph(paragraph);
		return _cache.emplace(paragraph, std::move(found)).first->second;
	}

	std::string Checker::message(const grammar::Issue& issue) const
	{
		return !issue.message.empty() ? issue.message : i18n::fmt(TR(grammar::message_key(issue.rule).c_str()), issue.arg.c_str());
	}

	void Checker::ignore_rule(const std::string& rule)
	{
		_ignored += (_ignored.empty() ? "" : ",") + rule;
		reset_grammar();
	}
}
