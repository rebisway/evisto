// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/prose_field.h"
#include "analysis/checker.h"
#include "common/i18n.h"
#include "imgui_prose.h"
#include "view/highlight.h"
#include <algorithm>
#include <cstring>

namespace ui
{
	static const ImU32 spelling_color = IM_COL32(230, 60, 60, 255);
	static const ImU32 grammar_color = IM_COL32(60, 140, 240, 255);

	// Lines which are not prose in Markdown: fences and the code between them, headings
	struct MarkdownSkip
	{
		bool fence = false;
		bool skip(const char* s, int len, bool headings)
		{
			int a = 0;
			while (a < len && (s[a] == ' ' || s[a] == '\t'))
				a++;
			if (len - a >= 3 && (std::strncmp(s + a, "```", 3) == 0 || std::strncmp(s + a, "~~~", 3) == 0))
			{
				fence = !fence;
				return true;
			}
			return fence || (headings && a < len && s[a] == '#');
		}
	};

	ProseField::ProseField() : _editor(ImGuiProse::CreateEditor()) {}

	ProseField::~ProseField()
	{
		ImGuiProse::DestroyEditor(_editor);
	}

	void ProseField::set_language(const std::string& language)
	{
		if (language != _language)
		{
			_language = language;
			_marked_version = -1;
		}
	}

	bool ProseField::focused() const
	{
		// A field that was hidden or closed may still hold its last focus state.
		return _drawn_frame >= ImGui::GetFrameCount() - 1 && ImGuiProse::HasFocus(_editor);
	}

	void ProseField::insert(const std::string& text)
	{
		const ImGuiProsePos caret = ImGuiProse::GetCaret(_editor);
		ImGuiProse::Replace(_editor, caret, caret, text.c_str(), text.c_str() + text.size());
	}

	std::pair<int, int> ProseField::caret() const
	{
		const ImGuiProsePos p = ImGuiProse::GetCaret(_editor);
		return { p.Line, p.Column + 1 };
	}

	void ProseField::go_to_line(int line)
	{
		int len = 0;
		line = std::clamp(line, 1, ImGuiProse::GetLineCount(_editor));
		const char* s = ImGuiProse::GetLine(_editor, line, &len);
		int col = 0;
		while (col < len && s[col] == ' ')
			col++;
		ImGuiProse::SetCaret(_editor, ImGuiProsePos(line, col));
	}

	// The keys that follow the indentation of code: Enter keeps it (one more level after a colon in Python), Tab and
	// Shift+Tab move the lines selected, Backspace goes back one level, Ctrl+K comments (Ctrl+/ too: no such key on many layouts). True when the key was handled:
	// the editor must not see it in this frame.
	bool ProseField::code_keys()
	{
		static constexpr int tab = 4;
		const ImGuiIO& io = ImGui::GetIO();
		for (const ImWchar c : io.InputQueueCharacters)
			if (c >= 0x20 && c != 0x7F && c != '/')
				return false;									// typed in the same frame: nothing must be lost
		const bool ctrl = io.KeyCtrl && !io.KeyAlt;
		ImGuiProsePos a, b;
		const bool selected = ImGuiProse::GetSelection(_editor, &a, &b);
		if (!selected)
			a = b = ImGuiProse::GetCaret(_editor);
		auto line_text = [&](int line) {
			int len = 0;
			const char* s = ImGuiProse::GetLine(_editor, line, &len);
			return std::string(s, (size_t)len);
		};
		auto indent_of = [](const std::string& s) { return (int)std::min(s.find_first_not_of(' '), s.size()); };

		if (!ctrl && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)))
		{
			const std::string before = line_text(a.Line).substr(0, (size_t)a.Column);
			int indent = indent_of(before);
			const size_t last = before.find_last_not_of(' ');
			if (_language == "python" && last != std::string::npos)
			{
				const std::string code = before.substr((size_t)indent, last + 1 - (size_t)indent);
				if (code.back() == ':' && code[0] != '#')
					indent += tab;
				else if (code == "return" || code.rfind("return ", 0) == 0 || code == "pass" || code == "break" || code == "continue")
					indent = std::max(indent - tab, 0);			// nothing runs after it in this block
			}
			const std::string text = "\n" + std::string((size_t)indent, ' ');
			ImGuiProse::Replace(_editor, a, b, text.c_str());
			return true;
		}
		if (!selected && !ctrl && ImGui::IsKeyPressed(ImGuiKey_Backspace))
		{
			const int indent = indent_of(line_text(a.Line).substr(0, (size_t)a.Column));
			if (indent != a.Column || a.Column < 2)
				return false;
			ImGuiProse::Replace(_editor, ImGuiProsePos(a.Line, (a.Column - 1) / tab * tab), a, "");
			return true;
		}
		const bool move = !ctrl && ImGui::IsKeyPressed(ImGuiKey_Tab) && (io.KeyShift || (selected && a.Line != b.Line));
		const bool comment = ctrl && _language == "python" && (ImGui::IsKeyPressed(ImGuiKey_K, false) || ImGui::IsKeyPressed(ImGuiKey_Slash, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadDivide, false));
		if (!move && !comment)
			return false;
		// a selection that ends before the first character of a line does not hold this line
		const int first = a.Line, end = b.Line > a.Line && b.Column == 0 ? b.Line - 1 : b.Line;
		bool all_commented = true;
		int least = 1000;
		for (int l = first; l <= end; l++)
		{
			const std::string s = line_text(l);
			const int indent = indent_of(s);
			if (indent == (int)s.size())
				continue;
			least = std::min(least, indent);
			all_commented = all_commented && s[indent] == '#';
		}
		std::string text;
		for (int l = first; l <= end; l++)
		{
			std::string s = line_text(l);
			const int indent = indent_of(s);
			if (indent < (int)s.size())
			{
				if (comment && all_commented)
					s.erase((size_t)indent, s.compare((size_t)indent, 2, "# ") == 0 ? 2 : 1);
				else if (comment)
					s.insert((size_t)least, "# ");
				else if (io.KeyShift)
					s.erase(0, (size_t)std::min(indent, tab));
				else
					s.insert(0, (size_t)tab, ' ');
			}
			text += (l > first ? "\n" : "") + s;
		}
		const int before = (int)line_text(first).size(), width = (int)line_text(end).size();
		ImGuiProse::Replace(_editor, ImGuiProsePos(first, 0), ImGuiProsePos(end, width), text.c_str());
		if (selected)
			ImGuiProse::SetSelection(_editor, ImGuiProsePos(first, 0), ImGuiProse::GetCaret(_editor));
		else
			ImGuiProse::SetCaret(_editor, ImGuiProsePos(first, std::max(a.Column + (int)text.size() - before, 0)));
		return true;
	}

	// The text of the editor into `text` when the editor changed since it was read last
	bool ProseField::read(std::string& text)
	{
		const int version = ImGuiProse::GetVersion(_editor);
		if (version == _read_version)
			return false;
		_read_version = version;
		ImVector<char> out;
		ImGuiProse::GetText(_editor, &out);
		std::string now(out.Data, out.Data && out.Size > 0 ? out.Data + out.Size - 1 : out.Data);
		if (now == _text)
			return false;
		_text = now;
		text = std::move(now);
		return true;
	}

	bool ProseField::edit(const char* id, std::string& text, ImVec2 size, analysis::Checker* checker, bool markdown)
	{
		bool changed = read(text);					// an insertion since the last frame
		// a text changed elsewhere (another widget, undo) replaces the one of the editor
		if (!changed && text != _text)
		{
			_text = text;
			ImGuiProse::SetText(_editor, _text.data(), _text.data() + _text.size());
			_read_version = ImGuiProse::GetVersion(_editor);
			_marked_version = -1;
		}
		_markdown = markdown;
		const bool handled = !_language.empty() && !view.read_only && focused() && code_keys();
		changed |= handled && read(text);
		mark(checker);

		ImGuiProseConfig config;
		config.ShowLineNumbers = false;
		config.ShowParagraphNumbers = false;
		config.HighlightCaretParagraph = false;
		config.Padding = ImGui::GetStyle().FramePadding.x;
		config.LineSpacing = 1.2f;
		config.ReadOnly = view.read_only || handled;
		if (view.on)
		{
			config.ShowLineNumbers = true;
			config.WordWrap = false;
			config.HighlightLine = view.current;
			if (view.current != _shown_current && view.current > 0)
				ImGuiProse::ScrollToLine(_editor, view.current);
			_shown_current = view.current;
		}
		ImGuiProse::Render(_editor, id, config, size);
		_drawn_frame = ImGui::GetFrameCount();
		if (view.error > 0 && ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
		{
			ImGuiProsePos pos;
			if (ImGuiProse::GetPositionFromScreen(_editor, ImGui::GetIO().MousePos, &pos) && pos.Line == view.error)
				ImGui::SetTooltip("%s", view.message.c_str());
		}
		if (checker && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()))
			open_menu(checker, ImGui::GetIO().MousePos);
		ImGui::PushID(id);
		if (menu_size > 0.0f)
			ImGui::PushFont(ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : ImGui::GetIO().Fonts->Fonts[0], menu_size);
		draw_menus(checker);
		if (menu_size > 0.0f)
			ImGui::PopFont();
		ImGui::PopID();

		return read(text) || changed;
	}

	// Wavy underlines of the misspelled words (red) and of the grammar issues (blue), made again when the text or the checker changed
	void ProseField::mark(analysis::Checker* checker)
	{
		const int version = ImGuiProse::GetVersion(_editor);
		const int checker_version = checker ? checker->version() : -1;
		const ImVec4 bg = ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
		const bool light = bg.x + bg.y + bg.z > 1.5f;		// colours of the syntax for the background of the field
		if (version == _marked_version && checker_version == _marked_checker && light == _marked_light && view.error == _marked_error)
			return;
		_marked_version = version;
		_marked_checker = checker_version;
		_marked_light = light;
		_marked_error = view.error;
		std::vector<ImGuiProseSpan> spans;
		if (!_language.empty())
		{
			// colours of the syntax, split at the line ends (a block comment spans several lines)
			std::vector<int> starts = { 0 };
			for (int i = 0; i < (int)_text.size(); i++)
				if (_text[i] == '\n')
					starts.push_back(i + 1);
			for (const view::highlight::Span& s : view::highlight::spans(_text, _language))
			{
				int line = (int)(std::upper_bound(starts.begin(), starts.end(), s.start) - starts.begin()) - 1;
				for (int a = s.start; a < s.end && line < (int)starts.size(); line++)
				{
					const int line_end = line + 1 < (int)starts.size() ? starts[line + 1] - 1 : (int)_text.size();
					const int b = std::min(s.end, line_end);
					if (b > a)
						spans.push_back(ImGuiProseSpan(line + 1, a - starts[line], b - starts[line], view::highlight::color(s.kind, light), ImGuiProseSpanKind_TextColor));
					a = line_end + 1;
				}
			}
		}
		if (checker)
		{
			const int lines = ImGuiProse::GetLineCount(_editor);
			MarkdownSkip md;
			std::vector<std::pair<int, int>> errors;
			for (int i = 1; i <= lines; i++)
			{
				int len = 0;
				const char* s = ImGuiProse::GetLine(_editor, i, &len);
				if (_markdown && md.skip(s, len, false))
					continue;
				checker->spelling_errors(s, len, _markdown, errors);
				for (const auto& e : errors)
					spans.push_back(ImGuiProseSpan(i, e.first, e.second, spelling_color, ImGuiProseSpanKind_Squiggle));
				if (_markdown && len > 0 && s[0] == '#')
					continue;
				for (const grammar::Issue& is : checker->issues(std::string(s, (size_t)len)))
					spans.push_back(ImGuiProseSpan(i, is.start, is.end, grammar_color, ImGuiProseSpanKind_Squiggle));
			}
		}
		if (view.error > 0 && view.error <= ImGuiProse::GetLineCount(_editor))
		{
			int len = 0;
			const char* s = ImGuiProse::GetLine(_editor, view.error, &len);
			int start = 0;
			while (start < len && s[start] == ' ')
				start++;
			spans.push_back(ImGuiProseSpan(view.error, -1, -1, IM_COL32(230, 60, 60, 40)));
			if (len > start)
				spans.push_back(ImGuiProseSpan(view.error, start, len, spelling_color, ImGuiProseSpanKind_Squiggle));
		}
		ImGuiProse::SetGutterMarks(_editor, &view.error, view.error > 0 ? 1 : 0);
		ImGuiProse::SetSpans(_editor, spans.data(), (int)spans.size());
	}

	// The grammar issue under the mouse comes first, else the misspelled word
	void ProseField::open_menu(analysis::Checker* checker, ImVec2 mouse)
	{
		ImGuiProsePos pos;
		if (!ImGuiProse::GetPositionFromScreen(_editor, mouse, &pos))
			return;
		int len = 0;
		const char* s = ImGuiProse::GetLine(_editor, pos.Line, &len);
		if (_markdown)
		{
			MarkdownSkip md;
			bool skipped = false;
			for (int i = 1; i <= pos.Line; i++)
			{
				int l = 0;
				const char* t = ImGuiProse::GetLine(_editor, i, &l);
				skipped = md.skip(t, l, false);
			}
			if (skipped)
				return;
		}
		if (!(_markdown && len > 0 && s[0] == '#'))
			for (const grammar::Issue& is : checker->issues(std::string(s, (size_t)len)))
				if (pos.Column >= is.start && pos.Column <= is.end)
				{
					ImGuiProse::SetCaret(_editor, pos, false);
					_issue = is;
					_line = pos.Line;
					_message = checker->message(is);
					_open_grammar = true;
					return;
				}
		std::vector<std::pair<int, int>> errors;
		checker->spelling_errors(s, len, _markdown, errors);
		for (const auto& e : errors)
			if (pos.Column >= e.first && pos.Column <= e.second)
			{
				ImGuiProse::SetCaret(_editor, pos, false);
				_word.assign(s + e.first, (size_t)(e.second - e.first));
				_line = pos.Line;
				_start = e.first;
				_end = e.second;
				_suggestions = checker->suggest(_word);
				_open_spell = true;
				return;
			}
	}

	// Menus of a misspelled word and of a grammar issue. True when the text has changed
	bool ProseField::draw_menus(analysis::Checker* checker)
	{
		bool changed = false;
		if (_open_spell)
			ImGui::OpenPopup("##spelling"), _open_spell = false;
		if (ImGui::BeginPopup("##spelling"))
		{
			ImGui::TextDisabled("%s", _word.c_str());
			ImGui::Separator();
			if (_suggestions.empty())
				ImGui::TextDisabled("%s", TR("SPELL_NO_SUGGESTION"));
			for (const std::string& s : _suggestions)
				if (ImGui::MenuItem(s.c_str()))
					ImGuiProse::Replace(_editor, ImGuiProsePos(_line, _start), ImGuiProsePos(_line, _end), s.c_str()), changed = true;
			ImGui::Separator();
			if (ImGui::MenuItem(TR("SPELL_IGNORE")) && checker)
				checker->ignore_word(_word);
			if (ImGui::MenuItem(TR("SPELL_ADD")) && checker)
				checker->add_word(_word);
			ImGui::EndPopup();
		}
		if (_open_grammar)
			ImGui::OpenPopup("##grammar"), _open_grammar = false;
		if (ImGui::BeginPopup("##grammar"))
		{
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
			ImGui::TextWrapped("%s", _message.c_str());
			ImGui::PopTextWrapPos();
			ImGui::Separator();
			for (const std::string& s : _issue.suggestions)
				if (ImGui::MenuItem(s.empty() ? TR("GRAM_DELETE") : s.c_str()))
					ImGuiProse::Replace(_editor, ImGuiProsePos(_line, _issue.start), ImGuiProsePos(_line, _issue.end), s.c_str()), changed = true;
			ImGui::Separator();
			if (ImGui::MenuItem(TR("GRAM_IGNORE_RULE")) && checker)
				checker->ignore_rule(_issue.rule);
			ImGui::EndPopup();
		}
		return changed;
	}
}
