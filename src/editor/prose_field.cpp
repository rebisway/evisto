// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/prose_field.h"
#include "analysis/checker.h"
#include "common/i18n.h"
#include "imgui_prose.h"
#include "view/highlight.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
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

	static bool is_name(char c) { return std::isalnum((unsigned char)c) || c == '_'; }

	// Arrows choose, Enter or Tab inserts, Escape closes. True when the key was handled: the editor must not see it
	bool ProseField::completion_keys()
	{
		const int count = (int)_matches.size();
		if (!count)
			return false;
		if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
			_match = (_match + 1) % count;
		else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
			_match = (_match + count - 1) % count;
		else if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			_matches.clear();
		else if (ImGui::IsKeyPressed(ImGuiKey_Tab, false) || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
		{
			const ImGuiProsePos caret = ImGuiProse::GetCaret(_editor);
			ImGuiProse::Replace(_editor, ImGuiProsePos(caret.Line, caret.Column - _typed_length), caret, _matches[_match]->name.c_str());
			_matches.clear();
		}
		else
			return false;
		return true;
	}

	void ProseField::find_matches()
	{
		const Completion* selected = _match < (int)_matches.size() ? _matches[_match] : nullptr;
		_matches.clear();
		_match = 0;
		const ImGuiProsePos caret = ImGuiProse::GetCaret(_editor);
		int len = 0;
		const char* s = ImGuiProse::GetLine(_editor, caret.Line, &len);
		int start = std::min(caret.Column, len);
		while (start > 0 && is_name(s[start - 1]))
			start--;
		if (start < 1 || s[start - 1] != '.')
			return;
		int owner = start - 1;
		while (owner > 0 && is_name(s[owner - 1]))
			owner--;
		const std::string of(s + owner, s + start - 1), typed(s + start, s + std::min(caret.Column, len));
		_typed_length = (int)typed.size();
		for (const Completion& c : *view.completions)
			if (c.owner == of && c.name.rfind(typed, 0) == 0 && c.name != typed)
			{
				if (&c == selected)
					_match = (int)_matches.size();
				_matches.push_back(&c);
			}
	}

	// The list under the caret. The editor gives the position under a point, not the point of a position: it is searched
	void ProseField::draw_matches(ImVec2 min, ImVec2 max)
	{
		const ImGuiProsePos caret = ImGuiProse::GetCaret(_editor);
		auto first = [](float a, float b, auto&& reached) {
			while (b - a > 0.5f)
				(reached((a + b) * 0.5f) ? b : a) = (a + b) * 0.5f;
			return b;
		};
		ImGuiProsePos at;
		const float top = first(min.y, max.y, [&](float y) { return !ImGuiProse::GetPositionFromScreen(_editor, ImVec2(min.x, y), &at) || at.Line >= caret.Line; });
		const float row = ImGui::GetFontSize() * 1.2f;
		const float x = first(min.x, max.x, [&](float v) { return !ImGuiProse::GetPositionFromScreen(_editor, ImVec2(v, top + row * 0.5f), &at) || at.Column >= caret.Column; });
		ImGui::SetNextWindowPos(ImVec2(x, top + row));
		if (!ImGui::BeginTooltip())
			return;
		const int shown = 8, from = std::max(0, std::min(_match - shown / 2, (int)_matches.size() - shown));
		for (int i = from; i < (int)_matches.size() && i < from + shown; i++)
			ImGui::Selectable(_matches[i]->name.c_str(), i == _match, 0, ImVec2(ImGui::GetFontSize() * 24.0f, 0.0f));
		ImGui::Separator();
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetFontSize() * 24.0f);
		ImGui::TextDisabled("%s", _matches[_match]->help.c_str());
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}

	const Completion* ProseField::member_at(ImVec2 screen) const
	{
		ImGuiProsePos pos;
		if (!view.completions || !ImGuiProse::GetPositionFromScreen(_editor, screen, &pos))
			return nullptr;
		int len = 0;
		const char* s = ImGuiProse::GetLine(_editor, pos.Line, &len);
		int a = std::min(pos.Column, len), b = a;
		while (a > 0 && is_name(s[a - 1]))
			a--;
		while (b < len && is_name(s[b]))
			b++;
		if (a == b || a < 1 || s[a - 1] != '.')
			return nullptr;
		int owner = a - 1;
		while (owner > 0 && is_name(s[owner - 1]))
			owner--;
		const std::string of(s + owner, s + a - 1), name(s + a, s + b);
		for (const Completion& c : *view.completions)
			if (c.owner == of && c.name == name)
				return &c;
		return nullptr;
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
		const bool writable = !_language.empty() && !view.read_only && focused();
		if (!writable || !view.completions)
			_matches.clear();
		// the editor read only does not move the text, but its caret: put back after the drawing
		const bool completing = writable && completion_keys();
		const ImGuiProsePos kept = ImGuiProse::GetCaret(_editor);
		const bool handled = completing || (writable && code_keys());
		changed |= handled && read(text);
		mark(checker);
		if (view.on)
		{
			std::vector<int> marks;
			if (view.breakpoints)
				marks.assign(view.breakpoints->begin(), view.breakpoints->end());
			if (view.error > 0)
				marks.push_back(view.error);
			if (marks != _marks)
				_marks = std::move(marks), ImGuiProse::SetGutterMarks(_editor, _marks.data(), (int)_marks.size());
		}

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
		const int before = ImGuiProse::GetVersion(_editor);
		const bool input = !ImGui::GetIO().InputQueueCharacters.empty();		// emptied by the editor
		ImGuiProse::Render(_editor, id, config, size);
		_drawn_frame = ImGui::GetFrameCount();
		const ImVec2 box_min = ImGui::GetItemRectMin(), box_max = ImGui::GetItemRectMax();
		if (const int line = view.breakpoints ? ImGuiProse::GetGutterClick(_editor) : 0; line > 0)
			if (!view.breakpoints->erase(line))
				view.breakpoints->insert(line);
		if (completing)
			ImGuiProse::SetCaret(_editor, kept);
		if (writable && view.completions)
		{
			// opened by typing or Ctrl+Space, then follows the caret until it leaves the name
			const bool typed = ImGuiProse::GetVersion(_editor) != before && input;
			const ImGuiProsePos caret = ImGuiProse::GetCaret(_editor);
			const bool moved = !completing && (caret.Line != kept.Line || std::abs(caret.Column - kept.Column) > 1);
			if (typed || (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Space, false)) || (!_matches.empty() && !completing && !moved))
				find_matches();
			else if (moved)
				_matches.clear();
			if (!_matches.empty())
				draw_matches(box_min, box_max);
		}
		if (view.error > 0 && ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
		{
			ImGuiProsePos pos;
			if (ImGuiProse::GetPositionFromScreen(_editor, ImGui::GetIO().MousePos, &pos) && pos.Line == view.error)
				ImGui::SetTooltip("%s", view.message.c_str());
		}
		if (_matches.empty() && ImGui::IsMouseHoveringRect(box_min, box_max) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
			if (const Completion* member = member_at(ImGui::GetIO().MousePos))
				ImGui::SetTooltip("%s.%s\n%s", member->owner.c_str(), member->name.c_str(), member->help.c_str());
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
		_marks = { -1 };					// the margin is marked again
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
	// Markdown formatting adapted from Binote, using the same undoable prose-editor operations.
	namespace
	{
		// The text of a line of the editor
		std::string line_of(ImGuiProseEditor* ed, int line)
		{
			int len = 0;
			const char* s = ImGuiProse::GetLine(ed, line, &len);
			return std::string(s ? s : "", (size_t)len);
		}

		bool is_word_byte(unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

		std::string trim_right(std::string s)
		{
			while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
				s.pop_back();
			return s;
		}

		bool starts_with(const std::string& s, const std::string& p) { return s.compare(0, p.size(), p) == 0; }
		bool ends_with(const std::string& s, const std::string& p) { return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0; }

		// A segment (a piece of a line) which already carries the marks
		bool wrapped(const std::string& s, const std::string& left, const std::string& right)
		{
			return s.size() >= left.size() + right.size() + 1 && starts_with(s, left) && ends_with(s, right);
		}

		// Leading and trailing spaces of a segment stay outside the marks
		void split_blanks(const std::string& s, std::string& before, std::string& core, std::string& after)
		{
			size_t a = 0, b = s.size();
			while (a < b && (s[a] == ' ' || s[a] == '\t'))
				a++;
			while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r'))
				b--;
			before = s.substr(0, a);
			core = s.substr(a, b - a);
			after = s.substr(b);
		}

		// The marks of a line of a list or of a quote at its start: [indent][marker][space]
		struct Marker
		{
			enum Kind { None, Heading, Bullet, Task, Numbered, Quote } kind = None;
			int level = 0;					// heading
			size_t length = 0;				// bytes of indent + marker + space
			std::string indent;
		};

		Marker marker_of(const std::string& line)
		{
			Marker m;
			size_t i = 0;
			while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
				i++;
			m.indent = line.substr(0, i);
			size_t j = i;
			if (j < line.size() && line[j] == '#')
			{
				int n = 0;
				while (j < line.size() && line[j] == '#')
				{
					n++;
					j++;
				}
				if (n <= 6 && j < line.size() && line[j] == ' ')
				{
					m.kind = Marker::Heading;
					m.level = n;
					m.length = j + 1;
					return m;
				}
				return m;
			}
			if (j < line.size() && line[j] == '>')
			{
				m.kind = Marker::Quote;
				m.length = j + 1 + (j + 1 < line.size() && line[j + 1] == ' ' ? 1 : 0);
				return m;
			}
			if (j + 1 < line.size() && (line[j] == '-' || line[j] == '*' || line[j] == '+') && line[j + 1] == ' ')
			{
				m.kind = Marker::Bullet;
				m.length = j + 2;
				if (starts_with(line.substr(m.length), "[ ] ") || starts_with(line.substr(m.length), "[x] ") || starts_with(line.substr(m.length), "[X] "))
				{
					m.kind = Marker::Task;
					m.length += 4;
				}
				return m;
			}
			size_t d = j;
			while (d < line.size() && std::isdigit((unsigned char)line[d]))
				d++;
			if (d > j && d + 1 < line.size() && (line[d] == '.' || line[d] == ')') && line[d + 1] == ' ')
			{
				m.kind = Marker::Numbered;
				m.length = d + 2;
				return m;
			}
			return m;
		}
	}

	// Marks around the selection (or the word at the caret): bold, italic, strikethrough, code. Again on the same text removes the marks.
	void ProseField::md_wrap(const char* left_c, const char* right_c)
	{
		ImGuiProseEditor* ed = _editor;
		const std::string left = left_c, right = right_c;
		ImGuiProsePos a, b;
		if (!ImGuiProse::GetSelection(ed, &a, &b))
		{
			// No selection: the word at the caret, or an empty pair with the caret between the marks
			const ImGuiProsePos c = ImGuiProse::GetCaret(ed);
			const std::string line = line_of(ed, c.Line);
			int s = std::min(c.Column, (int)line.size()), e = s;
			while (s > 0 && is_word_byte((unsigned char)line[s - 1]))
				s--;
			while (e < (int)line.size() && is_word_byte((unsigned char)line[e]))
				e++;
			if (s == e)
			{
				ImGuiProse::Replace(ed, c, c, (left + right).c_str());
				ImGuiProse::SetCaret(ed, ImGuiProsePos(c.Line, c.Column + (int)left.size()), false);
				return;
			}
			a = ImGuiProsePos(c.Line, s);
			b = ImGuiProsePos(c.Line, e);
		}
		// The segments of the selection, one per line: the first from its column, the last up to its column
		std::vector<std::string> segments;
		for (int l = a.Line; l <= b.Line; l++)
		{
			const std::string line = line_of(ed, l);
			const int from = l == a.Line ? std::min(a.Column, (int)line.size()) : 0;
			const int to = l == b.Line ? std::min(b.Column, (int)line.size()) : (int)line.size();
			segments.push_back(line.substr((size_t)from, (size_t)std::max(0, to - from)));
		}
		// Already marked (inside the selection, or just around it): the marks are taken off
		bool all_wrapped = true, any = false;
		std::vector<std::string> core(segments.size()), before(segments.size()), after(segments.size());
		for (size_t i = 0; i < segments.size(); i++)
		{
			split_blanks(segments[i], before[i], core[i], after[i]);
			if (core[i].empty())
				continue;
			any = true;
			if (!wrapped(core[i], left, right))
				all_wrapped = false;
		}
		if (!any)
			return;
		if (a.Line == b.Line && !wrapped(core[0], left, right))
		{
			// The marks may be just outside the selection
			const std::string line = line_of(ed, a.Line);
			const int ls = a.Column - (int)left.size(), re = b.Column + (int)right.size();
			if (ls >= 0 && re <= (int)line.size() && line.compare((size_t)ls, left.size(), left) == 0 && line.compare((size_t)b.Column, right.size(), right) == 0)
			{
				const std::string inner = line.substr((size_t)a.Column, (size_t)(b.Column - a.Column));
				ImGuiProse::Replace(ed, ImGuiProsePos(a.Line, ls), ImGuiProsePos(a.Line, re), inner.c_str());
				ImGuiProse::SetSelection(ed, ImGuiProsePos(a.Line, ls), ImGuiProsePos(a.Line, ls + (b.Column - a.Column)));
				return;
			}
		}
		std::string out;
		for (size_t i = 0; i < segments.size(); i++)
		{
			if (i)
				out += "\n";
			if (core[i].empty())
			{
				out += segments[i];
				continue;
			}
			if (all_wrapped)
				out += before[i] + core[i].substr(left.size(), core[i].size() - left.size() - right.size()) + after[i];
			else if (wrapped(core[i], left, right))
				out += segments[i];
			else
				out += before[i] + left + core[i] + right + after[i];
		}
		// The result stays selected
		std::vector<std::string> lines;
		size_t pos = 0;
		for (;;)
		{
			const size_t nl = out.find('\n', pos);
			lines.push_back(out.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos));
			if (nl == std::string::npos)
				break;
			pos = nl + 1;
		}
		const ImGuiProsePos new_end(a.Line + (int)lines.size() - 1, lines.size() == 1 ? a.Column + (int)lines[0].size() : (int)lines.back().size());
		ImGuiProse::Replace(ed, a, b, out.c_str());
		ImGuiProse::SetSelection(ed, a, new_end);
	}

	// Lines: the selected ones, or the one of the caret (a selection which ends at the start of a line does not take that line)
	static void line_range(ImGuiProseEditor* ed, int* first, int* last)
	{
		ImGuiProsePos a, b;
		if (ImGuiProse::GetSelection(ed, &a, &b))
		{
			*first = a.Line;
			*last = (b.Column == 0 && b.Line > a.Line) ? b.Line - 1 : b.Line;
		}
		else
			*first = *last = ImGuiProse::GetCaret(ed).Line;
	}

	// Heading (level 1 to 6; 0 = normal text), list, task list or quote on each line. The same action again takes the marker off.
	void ProseField::md_lines(int kind, int level)
	{
		ImGuiProseEditor* ed = _editor;
		int first = 0, last = 0;
		line_range(ed, &first, &last);
		std::vector<std::string> lines;
		for (int l = first; l <= last; l++)
			lines.push_back(line_of(ed, l));
		const Marker::Kind want = kind == 1 ? Marker::Heading : kind == 2 ? Marker::Bullet : kind == 3 ? Marker::Numbered : kind == 4 ? Marker::Quote : Marker::Task;
		// Is the marker already everywhere? Then it is taken off.
		bool all = true, any = false;
		for (const std::string& line : lines)
		{
			if (trim_right(line).empty())
				continue;
			any = true;
			const Marker m = marker_of(line);
			const bool same = m.kind == want && (want != Marker::Heading || m.level == level);
			if (!same)
				all = false;
		}
		if (!any)
		{
			// Empty line: the marker alone, the caret after it
			if (kind == 1 && level == 0)
				return;
			const std::string mark = kind == 1 ? std::string((size_t)level, '#') + " " : kind == 2 ? "- " : kind == 3 ? "1. " : kind == 4 ? "> " : "- [ ] ";
			const ImGuiProsePos c(first, 0);
			ImGuiProse::Replace(ed, c, ImGuiProsePos(first, (int)lines[0].size()), (lines[0] + mark).c_str());
			ImGuiProse::SetCaret(ed, ImGuiProsePos(first, (int)(lines[0].size() + mark.size())), false);
			return;
		}
		std::string out;
		int number = 1;
		for (size_t i = 0; i < lines.size(); i++)
		{
			if (i)
				out += "\n";
			const std::string& line = lines[i];
			if (trim_right(line).empty())
			{
				out += line;
				continue;
			}
			const Marker m = marker_of(line);
			// What is left when the marker of the same family is removed (a heading, a list item and a quote are not mixed with each other)
			std::string rest = m.kind != Marker::None ? line.substr(m.length) : line.substr(m.indent.size());
			const std::string indent = m.indent;
			if (all && kind != 1)
			{
				out += indent + rest;
				continue;
			}
			if (all && kind == 1)
			{
				out += rest;
				continue;
			}
			if (kind == 1)
				out += level == 0 ? rest : std::string((size_t)level, '#') + " " + rest;
			else if (kind == 2)
				out += indent + "- " + rest;
			else if (kind == 3)
				out += indent + std::to_string(number++) + ". " + rest;
			else if (kind == 4)
				out += indent + "> " + rest;
			else
				out += indent + "- [ ] " + rest;
		}
		if (kind == 1 && level == 0)
		{
			// Normal text: every heading marker goes
			out.clear();
			for (size_t i = 0; i < lines.size(); i++)
			{
				if (i)
					out += "\n";
				const Marker m = marker_of(lines[i]);
				out += m.kind == Marker::Heading ? lines[i].substr(m.length) : lines[i];
			}
		}
		const ImGuiProsePos a(first, 0), b(last, (int)lines.back().size());
		int out_lines = 1;
		for (char c : out)
			if (c == '\n')
				out_lines++;
		const size_t last_nl = out.rfind('\n');
		const int last_len = (int)(last_nl == std::string::npos ? out.size() : out.size() - last_nl - 1);
		ImGuiProse::Replace(ed, a, b, out.c_str());
		if (first == last)
			ImGuiProse::SetCaret(ed, ImGuiProsePos(first, last_len), false);
		else
			ImGuiProse::SetSelection(ed, ImGuiProsePos(first, 0), ImGuiProsePos(first + out_lines - 1, last_len));
	}

	// A link: the selection becomes the text, the caret goes between the parentheses; an address on the selection becomes the target
	void ProseField::md_link()
	{
		ImGuiProseEditor* ed = _editor;
		ImGuiProsePos a, b;
		std::string text;
		if (ImGuiProse::GetSelection(ed, &a, &b) && a.Line == b.Line)
			text = line_of(ed, a.Line).substr((size_t)a.Column, (size_t)(b.Column - a.Column));
		else
			a = b = ImGuiProse::GetCaret(ed);
		const bool address = starts_with(text, "http://") || starts_with(text, "https://") || starts_with(text, "mailto:") || starts_with(text, "www.");
		if (address)
		{
			// [](address): the caret goes in the brackets for the text
			ImGuiProse::Replace(ed, a, b, ("[](" + text + ")").c_str());
			ImGuiProse::SetCaret(ed, ImGuiProsePos(a.Line, a.Column + 1), false);
		}
		else
		{
			ImGuiProse::Replace(ed, a, b, ("[" + text + "]()").c_str());
			ImGuiProse::SetCaret(ed, ImGuiProsePos(a.Line, a.Column + (int)text.size() + 3), false);
		}
	}

	// A fenced code block around the selected lines (or an empty one)
	void ProseField::md_code_block()
	{
		ImGuiProseEditor* ed = _editor;
		ImGuiProsePos s, e;
		if (!ImGuiProse::GetSelection(ed, &s, &e))
		{
			const ImGuiProsePos c = ImGuiProse::GetCaret(ed);
			const std::string line = line_of(ed, c.Line);
			const std::string text = (line.empty() ? "" : "\n") + std::string("```\n\n```");
			ImGuiProse::Replace(ed, ImGuiProsePos(c.Line, (int)line.size()), ImGuiProsePos(c.Line, (int)line.size()), text.c_str());
			ImGuiProse::SetCaret(ed, ImGuiProsePos(c.Line + (line.empty() ? 1 : 2), 0), false);
			return;
		}
		int first = 0, last = 0;
		line_range(ed, &first, &last);
		std::string body;
		for (int l = first; l <= last; l++)
			body += (l > first ? "\n" : "") + line_of(ed, l);
		ImGuiProse::Replace(ed, ImGuiProsePos(first, 0), ImGuiProsePos(last, (int)line_of(ed, last).size()), ("```\n" + body + "\n```").c_str());
	}

	// A horizontal rule after the line of the caret
	void ProseField::md_rule()
	{
		ImGuiProseEditor* ed = _editor;
		const int line = ImGuiProse::GetCaret(ed).Line;
		const int len = (int)line_of(ed, line).size();
		ImGuiProse::Replace(ed, ImGuiProsePos(line, len), ImGuiProsePos(line, len), "\n\n---\n");
		ImGuiProse::SetCaret(ed, ImGuiProsePos(line + 3, 0), false);
	}

	bool ProseField::format_buttons(std::string& text)
	{
		bool changed = read(text);
		if (!changed && text != _text)
		{
			_text = text;
			ImGuiProse::SetText(_editor, _text.data(), _text.data() + _text.size());
			_read_version = ImGuiProse::GetVersion(_editor);
			_marked_version = -1;
		}
		ImGui::BeginDisabled(view.read_only);
		const float w = ImGui::GetFrameHeight() * 1.1f;
		auto button = [&](const char* label, const char* tip_key, const char* shortcut) -> bool
		{
			const bool clicked = ImGui::Button(label, ImVec2(w, 0.0f));
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			{
				const std::string tip = std::string(TR(tip_key)) + (shortcut && shortcut[0] ? std::string("  (") + shortcut + ")" : std::string());
				ImGui::SetTooltip("%s", tip.c_str());
			}
			return clicked;
		};
		if (button("B", "FMT_BOLD", "")) md_wrap("**", "**");
		ImGui::SameLine();
		if (button("I", "FMT_ITALIC", "")) md_wrap("*", "*");
		ImGui::SameLine();
		if (button("S", "FMT_STRIKE", "")) md_wrap("~~", "~~");
		ImGui::SameLine();
		if (button("`", "FMT_CODE", "")) md_wrap("`", "`");
		ImGui::SameLine();
		if (button("\xE2\x96\xA6", "FMT_TABLE", ""))
			ImGui::OpenPopup("##fmt_table");
		if (ImGui::BeginPopup("##fmt_table"))
		{
			// a grid: the cell under the mouse gives the columns and the rows of the table
			const float side = ImGui::GetFrameHeight() * 0.8f;
			static int shown_columns = 2, shown_rows = 2;
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f, 2.0f));
			for (int r = 1; r <= 6; r++)
				for (int c = 1; c <= 6; c++)
				{
					ImGui::PushID(r * 10 + c);
					ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(c <= shown_columns && r <= shown_rows ? ImGuiCol_ButtonActive : ImGuiCol_FrameBg));
					const bool chosen = ImGui::Button("##cell", ImVec2(side, side));
					ImGui::PopStyleColor();
					if (ImGui::IsItemHovered())
						shown_columns = c, shown_rows = r;
					if (chosen)
					{
						const ImGuiProsePos caret = ImGuiProse::GetCaret(_editor);
						std::string table = caret.Column > 0 ? "\n\n" : "\n";
						// titles, their rule, then the rows asked for
						for (int line = 0; line < r + 2; line++)
						{
							table += "|";
							for (int i = 0; i < c; i++)
								table += line == 0 ? " " + std::string(1, (char)('A' + i)) + " |" : line == 1 ? "---|" : "   |";
							table += "\n";
						}
						table += "\n";		// what follows stays out of the table
						ImGuiProse::Replace(_editor, caret, caret, table.c_str());
						ImGui::CloseCurrentPopup();
					}
					ImGui::PopID();
					if (c < 6)
						ImGui::SameLine();
				}
			ImGui::PopStyleVar();
			ImGui::Text("%d \xC3\x97 %d", shown_columns, shown_rows);
			ImGui::EndPopup();
		}
		ImGui::SameLine();
		ImGui::TextDisabled("|");
		ImGui::SameLine();
		if (ImGui::Button("H\xE2\x96\xBE", ImVec2(w * 1.3f, 0.0f)))
			ImGui::OpenPopup("##fmt_heading");
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("%s", TR("FMT_HEADING"));
		if (ImGui::BeginPopup("##fmt_heading"))
		{
			static const char* const keys[] = { "FMT_H0", "FMT_H1", "FMT_H2", "FMT_H3", "FMT_H4" };
			for (int level = 1; level <= 4; level++)
				if (ImGui::MenuItem(TR(keys[level])))
					md_lines(1, level);
			ImGui::Separator();
			if (ImGui::MenuItem(TR(keys[0])))
				md_lines(1, 0);
			ImGui::EndPopup();
		}
		ImGui::SameLine();
		if (button("\xE2\x80\xA2", "FMT_BULLET", "")) md_lines(2, 0);											// bullet
		ImGui::SameLine();
		if (button("1.", "FMT_NUMBERED", "")) md_lines(3, 0);
		ImGui::SameLine();
		if (button("\xE2\x98\x91", "FMT_TASK", "")) md_lines(5, 0);											// ballot box with check
		ImGui::SameLine();
		if (button(">", "FMT_QUOTE", "")) md_lines(4, 0);
		ImGui::SameLine();
		ImGui::TextDisabled("|");
		ImGui::SameLine();
		if (button("\xE2\x86\x97", "FMT_LINK", "")) md_link();											// north east arrow
		ImGui::SameLine();
		if (button("{ }", "FMT_CODEBLOCK", "")) md_code_block();
		ImGui::SameLine();
		if (button("\xE2\x80\x94", "FMT_RULE", "")) md_rule();													// em dash
		ImGui::EndDisabled();
		return read(text) || changed;
	}


}
