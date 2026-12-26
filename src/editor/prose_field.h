// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Multiline field on a std::string (imgui-prose): word wrap, own undo, spelling and grammar marks with their context menus

#pragma once
#include <imgui.h>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "analysis/grammar.h"

struct ImGuiProseEditor;

namespace analysis { class Checker; }

namespace ui
{
	// A member offered after "owner." in Python code, with its help
	struct Completion
	{
		std::string owner, name, help;
	};

	class ProseField
	{
	public:
		ProseField();
		~ProseField();
		ProseField(const ProseField&) = delete;
		ProseField& operator=(const ProseField&) = delete;

		// Edits text in a box of the given size, with the current font. checker: null for no marks (code).
		// markdown: headings, code blocks and code spans are not checked. A right click on a mark opens its menu of corrections.
		// Returns true when the text changed (typing or correction).
		bool edit(const char* id, std::string& text, ImVec2 size, analysis::Checker* checker, bool markdown);
		// Code: colours of its syntax (view::highlight languages); empty for none
		void set_language(const std::string& language);
		bool focused() const;
		// Line (from 1) and column (from 1) of the caret
		std::pair<int, int> caret() const;
		// The caret at the start of a line, in view
		void go_to_line(int line);
		// Code in a window of its own
		struct CodeView
		{
			bool on = false;							// line numbers, long lines not wrapped
			bool read_only = false;
			int current = 0;							// line run by a test, highlighted; 0 = none
			int error = 0;								// line underlined in red, with its message on hover; 0 = none
			std::string message;
			std::set<int>* breakpoints = nullptr;			// marked in the margin, a click there sets or clears one
			const std::vector<Completion>* completions = nullptr;	// offered while typing, and shown on hover
		} view;
		// Inserts text at the caret; edit() gives it at its next call
		void insert(const std::string& text);
		bool format_buttons(std::string& text);
		// Font size of the menus of corrections, for a field in another font than the interface; 0 = the current font
		float menu_size = 0.0f;

	private:
		ImGuiProseEditor* _editor;
		int _drawn_frame = -2;
		std::string _text;							// the text as the editor holds it
		int _marked_version = -1, _marked_checker = -1;
		int _read_version = -1;
		bool _marked_light = false;						// version of the editor _text was read at
		bool _markdown = false;
		std::string _language;
		// context menu: a misspelled word, or a grammar issue
		bool _open_spell = false, _open_grammar = false;
		std::string _word;
		int _line = 0, _start = 0, _end = 0;
		std::vector<std::string> _suggestions;
		grammar::Issue _issue;
		std::string _message;

		int _marked_error = 0, _shown_current = 0;
		std::vector<int> _marks;			// the dots of the margin
		bool read(std::string& text);
		void md_wrap(const char* left, const char* right);
		void md_lines(int kind, int level);
		void md_link();
		void md_code_block();
		void md_rule();
		bool code_keys();
		// Completion: the members matching what is typed before the caret, and the one selected
		std::vector<const Completion*> _matches;
		int _match = 0, _typed_length = 0;
		bool completion_keys();
		void find_matches();
		void draw_matches(ImVec2 min, ImVec2 max);
		const Completion* member_at(ImVec2 screen) const;
		void mark(analysis::Checker* checker);
		void open_menu(analysis::Checker* checker, ImVec2 mouse);
		bool draw_menus(analysis::Checker* checker);
	};
}
