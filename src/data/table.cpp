// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "data/table.h"
#include "drawing/drawing.h"
#include "model/formula.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <set>

namespace data
{
	using Rows = std::vector<std::vector<std::string>>;
	static constexpr size_t max_bytes = 100u << 20;
	static constexpr size_t sample = 200;					// rows looked at to detect the structure
	static constexpr double nan = std::numeric_limits<double>::quiet_NaN();

	static std::string trimmed(const std::string& s)
	{
		const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
		return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
	}

	static bool digit(char c) { return c >= '0' && c <= '9'; }

	// ---- Cells ----

	Rows split(const std::string& text, char separator, bool keep_empty)
	{
		Rows rows;
		std::vector<std::string> row;
		std::string cell;
		bool quoted = false, was_quoted = false;
		auto end_cell = [&] {
			row.push_back(was_quoted ? cell : trimmed(cell));
			cell.clear();
			was_quoted = false;
		};
		auto end_row = [&] {
			end_cell();
			if (keep_empty || std::any_of(row.begin(), row.end(), [](const std::string& c) { return !c.empty(); }))
				rows.push_back(std::move(row));
			row.clear();
		};
		for (size_t i = 0; i < text.size(); i++)
		{
			const char c = text[i];
			if (quoted)
			{
				if (c != '"')
					cell += c;
				else if (i + 1 < text.size() && text[i + 1] == '"')
					cell += text[++i];						// a doubled quote is a quote
				else
					quoted = false;
			}
			else if (c == '"' && trimmed(cell).empty())
				quoted = was_quoted = true, cell.clear();
			else if (c == separator)
				end_cell();
			else if (c == '\n' || c == '\r')
			{
				if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
					i++;
				end_row();
			}
			else
				cell += c;
		}
		if (!cell.empty() || !row.empty())
			end_row();
		return rows;
	}

	// The number of columns most rows have, with the share of the rows that have it
	static size_t usual_width(const Rows& rows, double* share = nullptr)
	{
		std::map<size_t, size_t> count;
		const size_t n = std::min(rows.size(), sample);
		for (size_t i = 0; i < n; i++)
			count[rows[i].size()]++;
		size_t width = 0, best = 0;
		for (const auto& [w, c] : count)
			if (c >= best)
				width = w, best = c;
		if (share)
			*share = n ? (double)best / (double)n : 0.0;
		return width;
	}

	// The sign that cuts the rows into the same number of cells. A comma may also be a decimal sign: it is tried last.
	static char find_separator(const std::string& text)
	{
		// the first lines are enough, whole
		size_t end = std::min<size_t>(text.size(), 64u << 10);
		if (end < text.size())
			end = std::max<size_t>(text.rfind('\n', end), 1);
		const std::string head = text.substr(0, end);
		char best = ',';
		double best_score = 0.0;
		for (const char c : { ';', '\t', '|', ',' })
		{
			double share = 0.0;
			const size_t width = usual_width(split(head, c), &share);
			if (width > 1 && share > best_score + 0.05)
				best = c, best_score = share;
		}
		return best;
	}

	// ---- Numbers ----

	bool parse_number(const std::string& cell, char decimal, double& value, std::string* unit)
	{
		std::string s = cell;
		// the spaces of the thousands: plain, no-break (C2 A0), thin (E2 80 89) and narrow no-break (E2 80 AF)
		for (const char* space : { "\xC2\xA0", "\xE2\x80\x89", "\xE2\x80\xAF" })
			for (size_t p; (p = s.find(space)) != std::string::npos;)
				s.replace(p, std::strlen(space), " ");
		s = trimmed(s);
		std::string found;
		for (const char* sign : { "%", "\xE2\x82\xAC", "$", "\xC2\xA3" })
		{
			const size_t n = std::strlen(sign);
			if (s.size() > n && s.compare(s.size() - n, n, sign) == 0)
				s = trimmed(s.substr(0, s.size() - n)), found = sign;
			else if (s.size() > n && s.compare(0, n, sign) == 0)
				s = trimmed(s.substr(n)), found = sign;
			else
				continue;
			break;
		}
		if (s.rfind("\xE2\x88\x92", 0) == 0)				// minus sign
			s = "-" + s.substr(3);
		std::string out;
		size_t i = 0;
		if (i < s.size() && (s[i] == '-' || s[i] == '+'))
			out += s[i++];
		// whole part: digits alone, or in groups of three after a separator
		const size_t start = i;
		int group = 0, groups = 0, digits = 0;
		for (; i < s.size(); i++)
		{
			if (digit(s[i]))
				out += s[i], group++, digits++;
			else if (s[i] != decimal && (s[i] == ' ' || s[i] == '\'' || s[i] == ',' || s[i] == '.'))
			{
				if (groups ? group != 3 : group < 1 || group > 3)
					return false;
				groups++, group = 0;
			}
			else
				break;
		}
		if (groups && group != 3)
			return false;
		if (digits > 1 && s[start] == '0')
			return false;									// a code (post, telephone), not a quantity
		if (i < s.size() && s[i] == decimal)
		{
			out += '.';
			for (i++; i < s.size() && digit(s[i]); i++)
				out += s[i], digits++;
		}
		if (digits == 0)
			return false;
		if (i < s.size() && (s[i] == 'e' || s[i] == 'E'))
		{
			out += s[i++];
			if (i < s.size() && (s[i] == '-' || s[i] == '+'))
				out += s[i++];
			if (i >= s.size() || !digit(s[i]))
				return false;
			for (; i < s.size() && digit(s[i]); i++)
				out += s[i];
		}
		if (i != s.size())
			return false;
		value = std::strtod(out.c_str(), nullptr);
		if (unit && !found.empty())
			*unit = found;
		return std::isfinite(value);
	}

	std::string number_text(double value, int decimals, char decimal)
	{
		char n[64];
		const double size = std::fabs(value);
		if (size >= 1e15 || (size > 0.0 && size < 1e-6))
			std::snprintf(n, sizeof(n), "%.3g", value);
		else
			std::snprintf(n, sizeof(n), "%.*f", decimals, value);
		std::string s = n;
		if (s.find_first_not_of("-0.") == std::string::npos && s[0] == '-')
			s.erase(0, 1);									// no "-0"
		if (s.find('e') == std::string::npos)
		{
			// the thousands from five digits: 2026 stays a year
			const size_t dot = std::min(s.find('.'), s.size()), first = s[0] == '-';
			if (dot - first > 4)
				for (size_t p = dot; p > first + 3;)
					p -= 3, s.insert(p, "\xC2\xA0");
		}
		std::replace(s.begin(), s.end(), '.', decimal);
		return s;
	}

	// ',' or '.': each cell that can only be read one way votes
	static char find_decimal(const Rows& rows, char separator)
	{
		int comma = 0, dot = 0;
		for (size_t r = 0; r < std::min(rows.size(), sample); r++)
			for (const std::string& c : rows[r])
			{
				if (c.find_first_of("0123456789") == std::string::npos)
					continue;
				double v;
				const bool as_comma = c.find(',') != std::string::npos && parse_number(c, ',', v), as_dot = c.find('.') != std::string::npos && parse_number(c, '.', v);
				double w;
				const bool grouped_comma = c.find(',') != std::string::npos && parse_number(c, '.', w), grouped_dot = c.find('.') != std::string::npos && parse_number(c, ',', w);
				if (as_comma && !grouped_comma)
					comma++;
				if (as_dot && !grouped_dot)
					dot++;
			}
		return comma != dot ? (comma > dot ? ',' : '.') : separator == ';' ? ',' : '.';
	}

	// ---- Dates ----

	long long days_from(int y, int m, int d)
	{
		y -= m <= 2;
		const long long era = (y >= 0 ? y : y - 399) / 400;
		const int yoe = (int)(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
		return era * 146097 + doe - 719468;
	}

	void civil(long long days, int& y, int& m, int& d)
	{
		days += 719468;
		const long long era = (days >= 0 ? days : days - 146096) / 146097;
		const int doe = (int)(days - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
		const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
		d = doy - (153 * mp + 2) / 5 + 1;
		m = mp < 10 ? mp + 3 : mp - 9;
		y = (int)(yoe + era * 400) + (m <= 2);
	}

	// Reads "12/31/26", "2026-12-31" or "2026-12" into three numbers as written; false for anything else
	static bool date_parts(const char*& s, int n[3], int widths[3], int& count)
	{
		char sign = 0;
		for (count = 0; count < 3;)
		{
			if (!digit(*s))
				return false;
			n[count] = widths[count] = 0;
			for (; digit(*s); s++)
				if (n[count] = n[count] * 10 + (*s - '0'), ++widths[count] > 4)
					return false;
			count++;
			if (*s != '-' && *s != '/' && *s != '.')
				break;
			if (count == 3 || (sign && *s != sign))
				return false;
			sign = *s++;
		}
		// two parts: year and month, written with a dash only (3.14 and 1/2 are not dates)
		return count == 3 || (count == 2 && sign == '-' && widths[0] == 4);
	}

	bool parse_date(const std::string& cell, bool day_first, double& value)
	{
		const char* s = cell.c_str();
		double total = 0.0;
		const char* colon = std::strchr(s, ':');
		const bool time_only = colon && colon - s <= 2;
		if (!time_only)
		{
			int n[3] = {}, widths[3] = {}, count = 0;
			if (!date_parts(s, n, widths, count))
				return false;
			int y, m, d = 1;
			if (widths[0] == 4)
				y = n[0], m = n[1], d = count == 3 ? n[2] : 1;
			else if (count == 3 && (widths[2] == 4 || widths[2] == 2))
			{
				y = widths[2] == 4 ? n[2] : n[2] + (n[2] < 70 ? 2000 : 1900);
				m = day_first ? n[1] : n[0], d = day_first ? n[0] : n[1];
			}
			else
				return false;
			static const int month[] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
			if (m < 1 || m > 12 || d < 1 || d > month[m - 1])
				return false;
			total = (double)days_from(y, m, d) * 86400.0;
			if (*s == 'T' || *s == ' ')
				s++;
			else if (*s)
				return false;
			if (!*s)
				return value = total, true;
		}
		int h = 0, min = 0, used = 0;
		double sec = 0.0;
		if (std::sscanf(s, "%2d:%2d%n", &h, &min, &used) != 2 || h < 0 || h > 24 || min < 0 || min > 59)
			return false;
		s += used;
		if (*s == ':')
		{
			char* end = nullptr;
			sec = std::strtod(++s, &end);
			if (end == s || sec < 0.0 || sec >= 61.0)
				return false;
			s = end;
		}
		if (*s == 'Z')
			s++;
		if (*s)
			return false;
		value = total + h * 3600.0 + min * 60.0 + sec;
		return true;
	}

	std::string date_text(double seconds, double step, bool day_first)
	{
		const long long total = (long long)std::floor(seconds + 0.5), days = (long long)std::floor((double)total / 86400.0);
		const int rest = (int)(total - days * 86400);
		int y, m, d;
		civil(days, y, m, d);
		char s[48];
		if (step < 60.0)
			std::snprintf(s, sizeof(s), "%02d:%02d:%02d", rest / 3600, rest / 60 % 60, rest % 60);
		else if (step < 86400.0)
			std::snprintf(s, sizeof(s), rest == 0 && days != 0 ? (day_first ? "%02d/%02d" : "%02d/%02d") : "%02d:%02d",
				rest == 0 && days != 0 ? (day_first ? d : m) : rest / 3600, rest == 0 && days != 0 ? (day_first ? m : d) : rest / 60 % 60);
		else if (step < 27.0 * 86400.0)
			std::snprintf(s, sizeof(s), "%02d/%02d", day_first ? d : m, day_first ? m : d);
		else if (step < 360.0 * 86400.0)
			std::snprintf(s, sizeof(s), "%02d/%d", m, y);
		else
			std::snprintf(s, sizeof(s), "%d", y);
		return s;
	}

	// 1 when a day beyond 12 comes first, 0 when it comes second; day first when nothing tells
	static int find_day_first(const Rows& rows)
	{
		for (const auto& row : rows)
			for (const std::string& c : row)
			{
				const char* s = c.c_str();
				int n[3], widths[3], count;
				if (!digit(*s) || !date_parts(s, n, widths, count) || count != 3 || widths[0] == 4)
					continue;
				if (n[0] > 12 && n[1] <= 12)
					return 1;
				if (n[1] > 12 && n[0] <= 12)
					return 0;
			}
		return 1;
	}

	// ---- Structure ----

	// What most of the cells of a column are, from a row on
	static Column::Kind kind_of(const Rows& rows, size_t from, size_t column, char decimal, bool day_first)
	{
		size_t filled = 0, numbers = 0, dates = 0;
		for (size_t r = from; r < rows.size(); r++)
		{
			if (column >= rows[r].size() || rows[r][column].empty())
				continue;
			const std::string& c = rows[r][column];
			double v;
			filled++;
			if (parse_number(c, decimal, v))
				numbers++;
			else if (parse_date(c, day_first, v))
				dates++;
		}
		// a few cells may say "n/a"
		if (filled && numbers * 10 >= filled * 9)
			return Column::Kind::Number;
		return filled && dates * 10 >= filled * 9 ? Column::Kind::Date : Column::Kind::Text;
	}

	// Does this row name the columns? Its cells are words where the ones below are numbers or dates
	static bool is_header(const Rows& rows, size_t row, char decimal, bool day_first)
	{
		if (row + 1 >= rows.size())
			return false;
		const std::vector<std::string>& cells = rows[row];
		std::set<std::string> seen;
		bool typed = false, years = true, distinct = true;
		size_t words = 0;
		for (size_t c = 0; c < cells.size(); c++)
		{
			double v;
			const bool number = parse_number(cells[c], decimal, v), date = !number && parse_date(cells[c], day_first, v);
			const Column::Kind below = kind_of(rows, row + 1, c, decimal, day_first);
			if (number || date)
			{
				// "Country; 2024; 2025": years may name columns, over values which are not years
				double first = 0.0;
				const bool year_below = row + 1 < rows.size() && c < rows[row + 1].size() && parse_number(rows[row + 1][c], decimal, first) && first >= 1900.0 && first <= 2100.0;
				years = years && number && v >= 1900.0 && v <= 2100.0 && v == std::floor(v) && below == Column::Kind::Number && !year_below;
				continue;
			}
			words += !cells[c].empty();
			typed = typed || (below != Column::Kind::Text && !cells[c].empty());
			distinct = distinct && !cells[c].empty() && seen.insert(cells[c]).second;
			for (size_t r = row + 1; r < std::min(rows.size(), sample) && distinct; r++)
				distinct = c >= rows[r].size() || rows[r][c] != cells[c];
		}
		const size_t others = cells.size() - words;
		if (others > 0 && !years)
			// the cell of the corner may be empty
			return typed && others == 1 && cells[0].empty();
		return words > 0 && (typed || others > 0 || distinct);
	}

	// Is this row, under the titles, a row of units ("s", "m/s")?
	static bool is_units(const Rows& rows, size_t row, char decimal, bool day_first)
	{
		if (row + 1 >= rows.size())
			return false;
		bool typed = false;
		for (size_t c = 0; c < rows[row].size(); c++)
		{
			const std::string& cell = rows[row][c];
			double v;
			if (parse_number(cell, decimal, v) || parse_date(cell, day_first, v) || cell.size() > 16)
				return false;
			typed = typed || (!cell.empty() && kind_of(rows, row + 1, c, decimal, day_first) == Column::Kind::Number);
		}
		return typed;
	}

	// "Speed (m/s)" and "Speed [m/s]" give a name and a unit
	static void split_unit(std::string& name, std::string& unit)
	{
		const char last = name.empty() ? 0 : name.back();
		const size_t open = last == ')' ? name.rfind('(') : last == ']' ? name.rfind('[') : std::string::npos;
		if (open == std::string::npos || open == 0 || name.size() - open > 18)
			return;
		unit = trimmed(name.substr(open + 1, name.size() - open - 2));
		name = trimmed(name.substr(0, open));
	}

	void measure(Table& t)
	{
		if (!t.format.decimal)
			t.format.decimal = find_decimal(t.rows, t.format.separator);
		if (t.format.day_first < 0)
			t.format.day_first = find_day_first(t.rows);
		const char decimal = t.format.decimal;
		const bool day_first = t.format.day_first == 1;
		for (size_t c = 0; c < t.columns.size(); c++)
		{
			Column& column = t.columns[c];
			const char forced = c < t.format.types.size() ? t.format.types[c] : '.';
			column.kind = forced == 'n' ? Column::Kind::Number : forced == 'd' ? Column::Kind::Date : forced == 't' ? Column::Kind::Text
				: kind_of(t.rows, 0, c, decimal, day_first);
			column.values.clear();
			if (column.kind == Column::Kind::Text)
				continue;
			column.values.assign(t.rows.size(), nan);
			std::string sign;
			for (size_t r = 0; r < t.rows.size(); r++)
			{
				double v;
				if (column.kind == Column::Kind::Number ? parse_number(t.rows[r][c], decimal, v, &sign) : parse_date(t.rows[r][c], day_first, v))
					column.values[r] = v;
			}
			if (column.unit.empty())
				column.unit = sign;
		}
	}

	std::string join(const Rows& rows)
	{
		std::string out;
		for (const auto& row : rows)
		{
			for (size_t c = 0; c < row.size(); c++)
			{
				const std::string& cell = row[c];
				if (c > 0)
					out += ';';
				if (cell.find_first_of(";\"\r\n") == std::string::npos && cell == trimmed(cell))
				{
					out += cell;
					continue;
				}
				out += '"';
				for (const char k : cell)
					out += k == '"' ? std::string("\"\"") : std::string(1, k);
				out += '"';
			}
			out += '\n';
		}
		return out;
	}

	// UTF-16 with its byte order mark, as the spreadsheets save it, to UTF-8
	static std::string from_utf16(const std::string& bytes)
	{
		const bool big = bytes[0] == '\xFE';
		auto unit = [&](size_t i) { return (unsigned)(unsigned char)bytes[i + (big ? 0 : 1)] << 8 | (unsigned char)bytes[i + (big ? 1 : 0)]; };
		std::string out;
		for (size_t i = 2; i + 1 < bytes.size(); i += 2)
		{
			unsigned code = unit(i);
			if (code >= 0xD800 && code < 0xDC00 && i + 3 < bytes.size())
				code = 0x10000 + ((code - 0xD800) << 10) + (unit(i + 2) - 0xDC00), i += 2;
			if (code < 0x80)
				out += (char)code;
			else if (code < 0x800)
				out += (char)(0xC0 | code >> 6), out += (char)(0x80 | (code & 0x3F));
			else if (code < 0x10000)
				out += (char)(0xE0 | code >> 12), out += (char)(0x80 | (code >> 6 & 0x3F)), out += (char)(0x80 | (code & 0x3F));
			else
				out += (char)(0xF0 | code >> 18), out += (char)(0x80 | (code >> 12 & 0x3F)), out += (char)(0x80 | (code >> 6 & 0x3F)), out += (char)(0x80 | (code & 0x3F));
		}
		return out;
	}

	bool read(const std::string& bytes, const Format& wanted, Table& table, std::string& error)
	{
		if (bytes.size() > max_bytes)
			return error = "the file is larger than 100 MB", false;
		std::string text;
		if (bytes.size() > 1 && ((bytes[0] == '\xFF' && bytes[1] == '\xFE') || (bytes[0] == '\xFE' && bytes[1] == '\xFF')))
			text = from_utf16(bytes);
		else if (bytes.find('\0') != std::string::npos)
			return error = "this is not a text file", false;
		else
			text = drawing::to_utf8(bytes);
		if (text.rfind("\xEF\xBB\xBF", 0) == 0)
			text.erase(0, 3);
		Format f = wanted;
		// "sep=;" on the first line, a habit of Excel
		if (text.rfind("sep=", 0) == 0 && text.size() > 5)
		{
			if (!f.separator)
				f.separator = text[4];
			text.erase(0, std::min(text.find('\n'), text.size() - 1) + 1);
		}
		if (!f.separator)
			f.separator = find_separator(text);
		Rows rows = split(text, f.separator);
		if (rows.empty())
			return error = "the file is empty", false;
		if (!f.decimal)
			f.decimal = find_decimal(rows, f.separator);
		if (f.day_first < 0)
			f.day_first = find_day_first(rows);
		const bool day_first = f.day_first == 1;

		// a title or comments may come before the table, in rows of another width
		const size_t width = usual_width(rows);
		size_t first = 0;
		while (first < rows.size() && rows[first].size() != width)
			first++;
		if (f.header < 0)
			f.header = is_header(rows, first, f.decimal, day_first) ? (int)first + 1 : 0;
		f.header = std::min(f.header, (int)rows.size());
		size_t start = f.header > 0 ? (size_t)f.header : first;
		if (f.units < 0)
			f.units = f.header > 0 && is_units(rows, start, f.decimal, day_first);
		f.units = f.units && f.header > 0 && start < rows.size();
		const size_t units = start;
		start += (size_t)f.units;

		Table t;
		size_t columns = f.header > 0 ? rows[f.header - 1].size() : width;
		for (size_t r = start; r < rows.size(); r++)
			columns = std::max(columns, rows[r].size());
		columns = std::min<size_t>(columns, 500);
		t.columns.resize(columns);
		for (size_t c = 0; c < columns; c++)
		{
			Column& column = t.columns[c];
			if (f.header > 0 && c < rows[f.header - 1].size())
				column.name = rows[f.header - 1][c];
			std::replace(column.name.begin(), column.name.end(), '\n', ' ');
			split_unit(column.name, column.unit);
			if (f.units && c < rows[units].size() && !rows[units][c].empty())
			{
				column.unit = rows[units][c];
				const char a = column.unit.front(), b = column.unit.back();
				if (column.unit.size() > 2 && ((a == '(' && b == ')') || (a == '[' && b == ']')))
					column.unit = column.unit.substr(1, column.unit.size() - 2);
			}
		}
		t.rows.assign(std::make_move_iterator(rows.begin() + (std::ptrdiff_t)start), std::make_move_iterator(rows.end()));
		for (auto& row : t.rows)
			row.resize(columns);
		t.format = f;
		measure(t);
		table = std::move(t);
		return true;
	}

	static std::string identifier(std::string name)
	{
		for (char& c : name)
			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
				c = '_';
		return name;
	}

	// The value of a formula for a row; false when a column it names has no number there. `error`: it cannot be read.
	static bool evaluate_row(const Table& t, size_t row, const std::string& formula, double& out, std::string& error)
	{
		model::formula::Names names{ { "row", (double)row + 1.0 } };
		for (size_t c = 0; c < t.columns.size(); c++)
		{
			const Column& column = t.columns[c];
			const double v = row < column.values.size() ? column.values[row] : std::nan("");
			names.emplace_back("c" + std::to_string(c + 1), v);
			if (!column.name.empty())
				names.emplace_back(identifier(column.name), v);
		}
		for (size_t i = 0; i < formula.size();)
		{
			const size_t start = i;
			while (i < formula.size() && (std::isalnum((unsigned char)formula[i]) || formula[i] == '_'))
				i++;
			if (i == start)
			{
				i++;
				continue;
			}
			const std::string word = formula.substr(start, i - start);
			const auto found = std::find_if(names.begin(), names.end(), [&](const auto& n) { return n.first == word; });
			if (found != names.end() && std::isnan(found->second))
				return false;
		}
		return model::formula::evaluate(formula, names, out, &error);
	}

	void derive(Table& t, const std::string& computed, const std::string& filter)
	{
		for (size_t p = 0; p < computed.size() && t.columns.size() < 500;)
		{
			const size_t end = std::min(computed.find('\n', p), computed.size());
			const std::string line = computed.substr(p, end - p);
			p = end + 1;
			const size_t equals = line.find('=');
			if (equals == std::string::npos || trimmed(line.substr(0, equals)).empty())
				continue;
			const std::string formula = line.substr(equals + 1);
			Column column;
			column.name = trimmed(line.substr(0, equals));
			split_unit(column.name, column.unit);
			column.kind = Column::Kind::Number;
			column.values.assign(t.rows.size(), std::nan(""));
			std::vector<std::string> cells(t.rows.size());
			for (size_t r = 0; r < t.rows.size(); r++)
			{
				std::string error;
				double v = 0.0;
				if (evaluate_row(t, r, formula, v, error))
				{
					char text[32];
					std::snprintf(text, sizeof text, "%.10g", v);
					cells[r] = text;
					if (t.format.decimal == ',')
						std::replace(cells[r].begin(), cells[r].end(), '.', ',');
					column.values[r] = v;
				}
				else if (!error.empty())
				{
					t.warning = column.name + ": " + error;
					break;
				}
			}
			t.columns.push_back(std::move(column));
			for (size_t r = 0; r < t.rows.size(); r++)
				t.rows[r].push_back(std::move(cells[r]));
		}

		if (trimmed(filter).empty())
			return;
		// "column ~ text" looks at the cells as written
		const size_t tilde = filter.find('~');
		size_t searched = t.columns.size();
		std::string sought;
		bool excluded = false;
		if (tilde != std::string::npos)
		{
			excluded = tilde > 0 && filter[tilde - 1] == '!';
			const std::string name = trimmed(filter.substr(0, tilde - (excluded ? 1 : 0)));
			sought = trimmed(filter.substr(tilde + 1));
			for (size_t c = t.columns.size(); c-- > 0;)
				if (name == t.columns[c].name || name == identifier(t.columns[c].name) || name == "c" + std::to_string(c + 1))
					searched = c;
			if (searched == t.columns.size())
			{
				t.warning = "unknown column " + name;
				return;
			}
		}
		std::vector<size_t> kept;
		for (size_t r = 0; r < t.rows.size(); r++)
		{
			if (tilde != std::string::npos)
			{
				if ((t.rows[r][searched].find(sought) != std::string::npos) != excluded)
					kept.push_back(r);
				continue;
			}
			std::string error;
			double v = 0.0;
			if (evaluate_row(t, r, filter, v, error) && v != 0.0)
				kept.push_back(r);
			else if (!error.empty())
			{
				t.warning = error;			// a filter which cannot be read hides nothing
				return;
			}
		}
		// the kept rows move up, in their order
		for (size_t i = 0; i < kept.size(); i++)
		{
			if (kept[i] != i)
				t.rows[i] = std::move(t.rows[kept[i]]);
			for (Column& column : t.columns)
				if (!column.values.empty())
					column.values[i] = column.values[kept[i]];
		}
		t.rows.resize(kept.size());
		for (Column& column : t.columns)
			if (!column.values.empty())
				column.values.resize(kept.size());
	}

	bool load(const std::string& path, const Format& format, Table& table, std::string& error)
	{
		std::string text;
		if (!load_text(path, text))
			return error = "cannot read the file", false;
		return read(text, format, table, error);
	}

	bool load_text(const std::string& path, std::string& text)
	{
		// the bytes as they are: dropping the CR first would shift the units of UTF-16
		std::ifstream in(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
		if (!in)
			return false;
		text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
		if (text.size() > 1 && ((text[0] == '\xFF' && text[1] == '\xFE') || (text[0] == '\xFE' && text[1] == '\xFF')))
			text = from_utf16(text);
		return true;
	}
}
