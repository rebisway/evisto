// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Multiline field on a std::string (imgui-prose): word wrap, own undo, spelling and grammar marks with their context menus

#pragma once
#include <imgui.h>
#include <string>
#include <utility>
#include <vector>
#include "analysis/grammar.h"

struct ImGuiProseEditor;

namespace analysis { class Checker; }

namespace ui
{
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
		// Inserts text at the caret; edit() gives it at its next call
		void insert(const std::string& text);
		// Font size of the menus of corrections, for a field in another font than the interface; 0 = the current font
		float menu_size = 0.0f;

	private:
		ImGuiProseEditor* _editor;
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

		bool read(std::string& text);
		void mark(analysis::Checker* checker);
		void open_menu(analysis::Checker* checker, ImVec2 mouse);
		bool draw_menus(analysis::Checker* checker);
	};
}
