// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Spelling and grammar of the texts of a presentation: Hunspell, the C++ rules, and the Python engine when it can run

#pragma once
#include "analysis/grammar.h"
#include "analysis/lexicon.h"
#include "analysis/spell.h"
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace analysis
{
	class Checker
	{
	public:
		// language: of the texts ("fr", "en-US"...); ui: of the messages; ignored: grammar rules separated by commas.
		// Dictionaries and caches are loaded again only when something changed.
		void configure(const std::string& language, bool spelling, bool grammar, const std::string& ignored, const std::string& ui);
		bool spelling() const { return _spelling && _spell.available(); }
		bool grammar() const { return _grammar; }
		const std::string& ignored_rules() const { return _ignored; }
		// Changes when the result of a check may differ (configuration, words added or ignored): the editors draw their marks again
		int version() const { return _version; }

		// Misspelled words of a line: [start, end) in bytes; fenced code and inline code are skipped in Markdown
		void spelling_errors(const char* line, int length, bool markdown, std::vector<std::pair<int, int>>& out);
		std::vector<std::string> suggest(const std::string& word);
		void ignore_word(const std::string& word);
		void add_word(const std::string& word);

		// Issues of a paragraph (cached by text)
		const std::vector<grammar::Issue>& issues(const std::string& paragraph);
		std::string message(const grammar::Issue& issue) const;		// translated
		void ignore_rule(const std::string& rule);					// the caller saves ignored_rules()

	private:
		Spell _spell;
		lexicon::Lexicon _lexicon;
		grammar::Engine _engine;
		std::string _language, _spell_code, _ignored, _ui;
		bool _spelling = false, _grammar = false, _python = false, _lexicon_tried = false;
		int _version = 0;
		std::unordered_map<std::string, std::vector<grammar::Issue>> _cache;
		void reset_grammar();
	};
}
