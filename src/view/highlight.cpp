// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/highlight.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <unordered_set>

namespace view
{
	namespace highlight
	{
		struct Language
		{
			const char* line_comment = nullptr;		// "//", "#", "--"
			bool block_comment = false;				// /* ... */
			bool preprocessor = false;				// # at the start of a line
			bool triple_quotes = false;				// Python """ and '''
			bool backticks = false;					// JavaScript template strings
			bool case_insensitive = false;			// SQL
			std::unordered_set<std::string> keywords, types;
		};

		static std::unordered_set<std::string> words(const char* list)
		{
			std::unordered_set<std::string> out;
			const char* s = list;
			while (*s)
			{
				while (*s == ' ')
					s++;
				const char* e = s;
				while (*e && *e != ' ')
					e++;
				if (e > s)
					out.emplace(s, e);
				s = e;
			}
			return out;
		}

		static const Language* language_of(const std::string& name)
		{
			static const char* c_keywords = "auto break case const continue default do else enum extern for goto if inline register restrict return "
				"sizeof static struct switch typedef union volatile while NULL true false";
			static const char* c_types = "void char short int long float double signed unsigned bool size_t int8_t int16_t int32_t int64_t "
				"uint8_t uint16_t uint32_t uint64_t FILE";
			static const Language c = [&] {
				Language l; l.line_comment = "//"; l.block_comment = true; l.preprocessor = true;
				l.keywords = words(c_keywords); l.types = words(c_types); return l; }();
			static const Language cpp = [&] {
				Language l = c;
				for (const std::string& k : words("alignas alignof and catch class co_await co_return co_yield concept consteval constexpr constinit "
					"const_cast decltype delete dynamic_cast explicit export final friend mutable namespace new noexcept not nullptr operator or "
					"override private protected public reinterpret_cast requires static_assert static_cast template this throw try typeid "
					"typename using virtual"))
					l.keywords.insert(k);
				for (const std::string& t : words("std string vector map set unique_ptr shared_ptr optional wchar_t char8_t char16_t char32_t"))
					l.types.insert(t);
				return l; }();
			static const Language csharp = [] {
				Language l; l.line_comment = "//"; l.block_comment = true; l.preprocessor = true;
				l.keywords = words("abstract as async await base break case catch checked class const continue default delegate do else enum "
					"event explicit extern false finally fixed for foreach get goto if implicit in interface internal is lock namespace new null "
					"operator out override params private protected public readonly record ref return sealed set sizeof stackalloc static struct "
					"switch this throw true try typeof unchecked unsafe using var virtual void volatile when where while yield");
				l.types = words("bool byte char decimal double float int long object sbyte short string uint ulong ushort dynamic");
				return l; }();
			static const Language java = [] {
				Language l; l.line_comment = "//"; l.block_comment = true;
				l.keywords = words("abstract assert break case catch class const continue default do else enum extends final finally for goto "
					"if implements import instanceof interface native new null package private protected public record return static strictfp "
					"super switch synchronized this throw throws transient true false try var void volatile while yield");
				l.types = words("boolean byte char double float int long short String Object Integer List Map");
				return l; }();
			static const Language javascript = [] {
				Language l; l.line_comment = "//"; l.block_comment = true; l.backticks = true;
				l.keywords = words("async await break case catch class const continue debugger default delete do else export extends false "
					"finally for from function if import in instanceof let new null of return static super switch this throw true try typeof "
					"undefined var void while with yield");
				l.types = words("Array Boolean Date Error JSON Map Math Number Object Promise RegExp Set String Symbol console");
				return l; }();
			static const Language json = [] {
				Language l; l.keywords = words("true false null"); return l; }();
			static const Language python = [] {
				Language l; l.line_comment = "#"; l.triple_quotes = true;
				l.keywords = words("and as assert async await break class continue def del elif else except False finally for from global if "
					"import in is lambda None nonlocal not or pass raise return True try while with yield self");
				l.types = words("bool bytes dict float int list object set str tuple type range len print");
				return l; }();
			static const Language rust = [] {
				Language l; l.line_comment = "//"; l.block_comment = true;
				l.keywords = words("as async await break const continue crate dyn else enum extern false fn for if impl in let loop match mod "
					"move mut pub ref return self Self static struct super trait true type unsafe use where while");
				l.types = words("bool char f32 f64 i8 i16 i32 i64 i128 isize str u8 u16 u32 u64 u128 usize String Vec Option Result Box");
				return l; }();
			static const Language shell = [] {
				Language l; l.line_comment = "#";
				l.keywords = words("if then else elif fi for while until do done case esac in function return exit export local readonly echo "
					"cd source set unset");
				return l; }();
			static const Language sql = [] {
				Language l; l.line_comment = "--"; l.block_comment = true; l.case_insensitive = true;
				l.keywords = words("select from where and or not insert into values update set delete create table drop alter add index view "
					"join inner left right outer full on as group by order having limit offset union all distinct case when then else end "
					"null is in like between exists primary key foreign references default unique begin commit rollback");
				l.types = words("int integer bigint smallint real float double decimal numeric char varchar text date time timestamp boolean blob");
				return l; }();

			if (name == "c") return &c;
			if (name == "cpp" || name == "c++" || name == "h" || name == "hpp") return &cpp;
			if (name == "csharp" || name == "cs") return &csharp;
			if (name == "java") return &java;
			if (name == "javascript" || name == "js" || name == "typescript" || name == "ts") return &javascript;
			if (name == "json") return &json;
			if (name == "python" || name == "py") return &python;
			if (name == "rust" || name == "rs") return &rust;
			if (name == "shell" || name == "bash" || name == "sh") return &shell;
			if (name == "sql") return &sql;
			return nullptr;
		}

		static bool word_char(unsigned char c)
		{
			return std::isalnum(c) || c == '_' || c >= 0x80;
		}

		std::vector<Span> spans(const std::string& code, const std::string& language)
		{
			std::vector<Span> out;
			const Language* lang = language_of(language);
			if (!lang)
				return out;
			const char* s = code.data();
			const int n = (int)code.size();
			auto add = [&](int a, int b, Kind k) { if (b > a) out.push_back({ a, b, k }); };
			auto starts = [&](int i, const char* t) { return std::strncmp(s + i, t, std::strlen(t)) == 0; };
			bool line_start = true;					// only spaces since the start of the line
			int i = 0;
			while (i < n)
			{
				const unsigned char c = (unsigned char)s[i];
				if (c == '\n')
				{
					line_start = true;
					i++;
					continue;
				}
				if (c == ' ' || c == '\t')
				{
					i++;
					continue;
				}
				const bool at_line_start = line_start;
				line_start = false;
				// comments
				if (lang->line_comment && starts(i, lang->line_comment) && !(lang->preprocessor && at_line_start && c == '#'))
				{
					int e = i;
					while (e < n && s[e] != '\n')
						e++;
					add(i, e, Kind::Comment);
					i = e;
					continue;
				}
				if (lang->block_comment && starts(i, "/*"))
				{
					const size_t e = code.find("*/", i + 2);
					const int end = e == std::string::npos ? n : (int)e + 2;
					add(i, end, Kind::Comment);
					i = end;
					continue;
				}
				// preprocessor: the whole line, with its continuations
				if (lang->preprocessor && at_line_start && c == '#')
				{
					int e = i;
					while (e < n && !(s[e] == '\n' && s[e - 1] != '\\'))
						e++;
					add(i, e, Kind::Preprocessor);
					i = e;
					continue;
				}
				// strings
				if (lang->triple_quotes && (starts(i, "\"\"\"") || starts(i, "'''")))
				{
					const size_t e = code.find(code.substr(i, 3), i + 3);
					const int end = e == std::string::npos ? n : (int)e + 3;
					add(i, end, Kind::String);
					i = end;
					continue;
				}
				if (c == '"' || c == '\'' || (c == '`' && lang->backticks))
				{
					// a quote in a Rust or C++ word (lifetime 'a, digit separator 1'000) is no string in practice: closed on its line anyway
					int e = i + 1;
					while (e < n && s[e] != (char)c && (s[e] != '\n' || c == '`'))
						e += (s[e] == '\\' && e + 1 < n) ? 2 : 1;
					e = std::min(e + 1, n);
					add(i, e, Kind::String);
					i = e;
					continue;
				}
				// numbers
				if (std::isdigit(c) || (c == '.' && i + 1 < n && std::isdigit((unsigned char)s[i + 1])))
				{
					int e = i + 1;
					while (e < n && (std::isalnum((unsigned char)s[e]) || s[e] == '.' || s[e] == '\'' || s[e] == '_'))
						e++;
					add(i, e, Kind::Number);
					i = e;
					continue;
				}
				// words: keywords, types, calls
				if (word_char(c))
				{
					int e = i + 1;
					while (e < n && word_char((unsigned char)s[e]))
						e++;
					std::string w = code.substr(i, e - i);
					if (lang->case_insensitive)
						std::transform(w.begin(), w.end(), w.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
					int next = e;
					while (next < n && s[next] == ' ')
						next++;
					if (lang->keywords.count(w))
						add(i, e, Kind::Keyword);
					else if (lang->types.count(w))
						add(i, e, Kind::Type);
					else if (next < n && s[next] == '(')
						add(i, e, Kind::Function);
					i = e;
					continue;
				}
				i++;
			}
			return out;
		}

		ImU32 color(Kind kind, bool light)
		{
			if (light)
				switch (kind)
				{
				case Kind::Keyword: return IM_COL32(166, 38, 164, 255);
				case Kind::Type: return IM_COL32(1, 132, 188, 255);
				case Kind::String: return IM_COL32(80, 150, 60, 255);
				case Kind::Number: return IM_COL32(152, 104, 1, 255);
				case Kind::Comment: return IM_COL32(150, 152, 160, 255);
				case Kind::Preprocessor: return IM_COL32(210, 70, 60, 255);
				case Kind::Function: return IM_COL32(64, 120, 242, 255);
				default: return IM_COL32(50, 53, 62, 255);
				}
			switch (kind)
			{
			case Kind::Keyword: return IM_COL32(198, 120, 221, 255);
			case Kind::Type: return IM_COL32(86, 182, 194, 255);
			case Kind::String: return IM_COL32(152, 195, 121, 255);
			case Kind::Number: return IM_COL32(209, 154, 102, 255);
			case Kind::Comment: return IM_COL32(110, 118, 135, 255);
			case Kind::Preprocessor: return IM_COL32(224, 108, 117, 255);
			case Kind::Function: return IM_COL32(97, 175, 239, 255);
			default: return IM_COL32(210, 215, 225, 255);
			}
		}

		std::string expand_tabs(const std::string& code, int width)
		{
			if (code.find('\t') == std::string::npos)
				return code;
			std::string out;
			int column = 0;
			for (const char ch : code)
			{
				if (ch == '\t')
				{
					const int spaces = width - column % width;
					out.append(spaces, ' ');
					column += spaces;
					continue;
				}
				out += ch;
				column = ch == '\n' ? 0 : ((unsigned char)ch & 0xC0) == 0x80 ? column : column + 1;
			}
			return out;
		}
	}
}
