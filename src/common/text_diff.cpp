// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/text_diff.h"
#include <algorithm>
#include <cstdint>

namespace text_diff
{
	using Tokens = std::vector<std::string>;

	static constexpr size_t max_cells = 4000000;		// of the table of a comparison; beyond, everything between the two ends changed

	static Tokens lines_of(const std::string& text)
	{
		Tokens out;
		for (size_t at = 0; at < text.size();)
		{
			const size_t end = text.find('\n', at);
			const size_t next = end == std::string::npos ? text.size() : end + 1;
			out.push_back(text.substr(at, next - at));
			at = next;
		}
		return out;
	}

	// Words, runs of spaces, line breaks and signs. The characters of the scripts written without spaces are words of their own
	static Tokens words_of(const std::string& text)
	{
		enum Class { Word, Space, Alone };
		Tokens out;
		Class last = Alone;
		for (size_t at = 0; at < text.size();)
		{
			const unsigned char c = (unsigned char)text[at];
			const size_t size = std::min<size_t>(c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4, text.size() - at);
			const bool letter = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= 0x80 && c < 0xE3);
			const Class now = letter ? Word : c == ' ' || c == '\t' ? Space : Alone;
			if (now != Alone && now == last)
				out.back().append(text, at, size);
			else
				out.push_back(text.substr(at, size));
			last = now;
			at += size;
		}
		return out;
	}

	struct Run
	{
		bool same;
		size_t a0, a1, b0, b1;							// tokens of each side
	};

	// Longest common subsequence, as runs of equal tokens and of changes
	static std::vector<Run> runs_of(const Tokens& a, const Tokens& b)
	{
		size_t start = 0, ea = a.size(), eb = b.size();
		while (start < ea && start < eb && a[start] == b[start])
			start++;
		while (ea > start && eb > start && a[ea - 1] == b[eb - 1])
			ea--, eb--;
		std::vector<Run> out;
		auto add = [&](bool same, size_t a0, size_t a1, size_t b0, size_t b1) {
			if (a0 == a1 && b0 == b1)
				return;
			if (!out.empty() && out.back().same == same)
				out.back().a1 = a1, out.back().b1 = b1;
			else
				out.push_back({ same, a0, a1, b0, b1 });
		};
		add(true, 0, start, 0, start);
		const size_t n = ea - start, m = eb - start;
		if (n == 0 || m == 0 || (n + 1) * (m + 1) > max_cells)
			add(false, start, ea, start, eb);
		else
		{
			// length of the subsequence from (i, j) to the end
			std::vector<uint32_t> table((n + 1) * (m + 1), 0);
			auto cell = [&](size_t i, size_t j) -> uint32_t& { return table[i * (m + 1) + j]; };
			for (size_t i = n; i-- > 0;)
				for (size_t j = m; j-- > 0;)
					cell(i, j) = a[start + i] == b[start + j] ? cell(i + 1, j + 1) + 1 : std::max(cell(i + 1, j), cell(i, j + 1));
			for (size_t i = 0, j = 0; i < n || j < m;)
			{
				const size_t x = start + i, y = start + j;
				if (i < n && j < m && a[x] == b[y])
					add(true, x, x + 1, y, y + 1), i++, j++;
				else if (j == m || (i < n && cell(i + 1, j) >= cell(i, j + 1)))
					add(false, x, x + 1, y, y), i++;
				else
					add(false, x, x, y, y + 1), j++;
			}
		}
		add(true, ea, a.size(), eb, b.size());
		return out;
	}

	static std::string joined(const Tokens& t, size_t from, size_t to)
	{
		std::string out;
		for (size_t i = from; i < to; i++)
			out += t[i];
		return out;
	}

	static void push(std::vector<Piece>& out, Piece::Kind kind, std::string text)
	{
		if (text.empty())
			return;
		if (!out.empty() && out.back().kind == kind)
			out.back().text += text;
		else
			out.push_back({ kind, std::move(text) });
	}

	// The words of lines replaced by others; the lines as a whole when they have little in common
	static void compare_words(const std::string& before, const std::string& after, std::vector<Piece>& out)
	{
		const Tokens a = words_of(before), b = words_of(after);
		const std::vector<Run> runs = runs_of(a, b);
		size_t kept = 0;
		for (const Run& r : runs)
			if (r.same)
				for (size_t i = r.a0; i < r.a1; i++)
					kept += a[i].find_first_not_of(" \t\n") == std::string::npos ? 0 : a[i].size();
		if (kept * 3 < std::min(before.size(), after.size()))
		{
			push(out, Piece::Removed, before);
			push(out, Piece::Added, after);
			return;
		}
		std::string removed, added;
		auto flush = [&] {
			push(out, Piece::Removed, std::move(removed));
			push(out, Piece::Added, std::move(added));
			removed.clear(), added.clear();
		};
		for (size_t k = 0; k < runs.size(); k++)
		{
			const Run& r = runs[k];
			const std::string text = joined(a, r.a0, r.a1);
			if (!r.same)
				removed += text, added += joined(b, r.b0, r.b1);
			else if (k > 0 && k + 1 < runs.size() && text.find_first_not_of(" \t") == std::string::npos)
				removed += text, added += text;			// a space alone between two changes goes with them
			else
			{
				flush();
				push(out, Piece::Same, text);
			}
		}
		flush();
	}

	std::vector<Piece> compare(const std::string& before, const std::string& after)
	{
		const Tokens a = lines_of(before), b = lines_of(after);
		const std::vector<Run> runs = runs_of(a, b);
		std::vector<Piece> out;
		for (size_t k = 0; k < runs.size(); k++)
		{
			const Run& r = runs[k];
			if (!r.same)
			{
				compare_words(joined(a, r.a0, r.a1), joined(b, r.b0, r.b1), out);
				continue;
			}
			// one line after the change before, one line before the change after
			const size_t head = k > 0 ? 1 : 0, tail = k + 1 < runs.size() ? 1 : 0, count = r.a1 - r.a0;
			if (count <= head + tail + 1)
			{
				push(out, Piece::Same, joined(a, r.a0, r.a1));
				continue;
			}
			push(out, Piece::Same, joined(a, r.a0, r.a0 + head));
			push(out, Piece::Gap, "\n");
			push(out, Piece::Same, joined(a, r.a1 - tail, r.a1));
		}
		return out;
	}
}
