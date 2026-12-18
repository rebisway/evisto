// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Minimal JSON: parse, build and write objects, arrays, strings, numbers, booleans, null

#pragma once
#ifndef _JSON_H
#define _JSON_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace json
{
	struct Value
	{
		enum Type { Null, Bool, Number, String, Array, Object };
		Type type = Null;
		bool boolean = false;
		double number = 0.0;
		bool integer = false;											// a number written without a decimal part
		std::string string;
		std::vector<Value> items;										// array
		std::vector<std::pair<std::string, Value>> members;				// object

		const Value& get(const char* key) const
		{
			static const Value none;
			for (const auto& m : members)
				if (m.first == key)
					return m.second;
			return none;
		}
		std::string str(const char* key, const std::string& fallback = "") const { const Value& v = get(key); return v.type == String ? v.string : fallback; }
		bool flag(const char* key, bool fallback = false) const { const Value& v = get(key); return v.type == Bool ? v.boolean : fallback; }
		double num(const char* key, double fallback = 0.0) const { const Value& v = get(key); return v.type == Number ? v.number : fallback; }

		// Builders
		static Value of(bool b) { Value v; v.type = Bool; v.boolean = b; return v; }
		static Value of(double n) { Value v; v.type = Number; v.number = n; return v; }
		static Value of(int n) { Value v = of((double)n); v.integer = true; return v; }
		static Value of(const std::string& s) { Value v; v.type = String; v.string = s; return v; }
		static Value of(const char* s) { return of(std::string(s)); }
		static Value array() { Value v; v.type = Array; return v; }
		static Value object() { Value v; v.type = Object; return v; }
		// Adds a member to an object (keys are not checked for duplicates); returns *this to chain
		Value& set(const std::string& key, Value value) { members.push_back({ key, std::move(value) }); return *this; }
		template <typename T> Value& set(const std::string& key, const T& value) { return set(key, of(value)); }
		Value& add(Value value) { items.push_back(std::move(value)); return *this; }
	};

	namespace detail
	{
		struct Parser
		{
			const std::string& s;
			size_t p = 0;
			int depth = 0;
			static constexpr int max_depth = 200;				// a hostile text must not exhaust the stack
			struct Level
			{
				int& depth;
				explicit Level(int& d) : depth(d) { depth++; }
				~Level() { depth--; }
			};
			explicit Parser(const std::string& text) : s(text) {}

			void skip() { while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) p++; }

			static void put_utf8(std::string& out, unsigned int c)
			{
				if (c < 0x80) out += (char)c;
				else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
				else if (c < 0x10000) { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
				else { out += (char)(0xF0 | (c >> 18)); out += (char)(0x80 | ((c >> 12) & 0x3F)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
			}

			unsigned int hex4()
			{
				unsigned int c = (unsigned int)std::strtoul(s.substr(p, 4).c_str(), nullptr, 16);
				p = std::min(p + 4, s.size());					// a text cut in the middle
				return c;
			}

			bool string(std::string& out)
			{
				if (p >= s.size() || s[p] != '"')
					return false;
				p++;
				out.clear();
				while (p < s.size() && s[p] != '"')
				{
					if (s[p] != '\\')
					{
						out += s[p++];
						continue;
					}
					p++;
					if (p >= s.size())
						return false;
					const char e = s[p++];
					switch (e)
					{
					case 'n': out += '\n'; break;
					case 't': out += '\t'; break;
					case 'r': out += '\r'; break;
					case 'b': out += '\b'; break;
					case 'f': out += '\f'; break;
					case 'u':
					{
						unsigned int c = hex4();
						if (c >= 0xD800 && c < 0xDC00 && s.compare(p, 2, "\\u") == 0)		// surrogate pair
						{
							p += 2;
							const unsigned int d = hex4();
							c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
						}
						put_utf8(out, c);
						break;
					}
					default: out += e;
					}
				}
				p++;
				return true;
			}

			bool value(Value& v)
			{
				const Level level(depth);
				skip();
				if (p >= s.size() || depth > max_depth)
					return false;
				const char c = s[p];
				if (c == '"')
				{
					v.type = Value::String;
					return string(v.string);
				}
				if (c == '{')
				{
					v.type = Value::Object;
					p++;
					for (;;)
					{
						skip();
						if (p < s.size() && s[p] == '}') { p++; return true; }
						if (p < s.size() && s[p] == ',') { p++; skip(); }
						std::string key;
						if (!string(key))
							return false;
						skip();
						if (p >= s.size() || s[p] != ':')
							return false;
						p++;
						Value member;
						if (!value(member))
							return false;
						v.members.push_back({ key, member });
					}
				}
				if (c == '[')
				{
					v.type = Value::Array;
					p++;
					for (;;)
					{
						skip();
						if (p < s.size() && s[p] == ']') { p++; return true; }
						if (p < s.size() && s[p] == ',') p++;
						Value item;
						if (!value(item))
							return false;
						v.items.push_back(item);
					}
				}
				if (s.compare(p, 4, "true") == 0) { v.type = Value::Bool; v.boolean = true; p += 4; return true; }
				if (s.compare(p, 5, "false") == 0) { v.type = Value::Bool; v.boolean = false; p += 5; return true; }
				if (s.compare(p, 4, "null") == 0) { v.type = Value::Null; p += 4; return true; }
				char* end = nullptr;
				v.number = std::strtod(s.c_str() + p, &end);
				if (end == s.c_str() + p || !std::isfinite(v.number))
					return false;
				v.type = Value::Number;
				v.integer = std::none_of(s.c_str() + p, (const char*)end, [](char d) { return d == '.' || d == 'e' || d == 'E'; });
				p = (size_t)(end - s.c_str());
				return true;
			}
		};
	}

	inline bool parse(const std::string& text, Value& out)
	{
		detail::Parser parser(text);
		return parser.value(out);
	}

	// Same, when nothing may follow the value
	inline bool parse_all(const std::string& text, Value& out)
	{
		detail::Parser parser(text);
		if (!parser.value(out))
			return false;
		parser.skip();
		return parser.p >= text.size();
	}

	// Text of a JSON string (with the quotes) for a UTF-8 text
	inline std::string quote(const std::string& text)
	{
		std::string o = "\"";
		for (unsigned char c : text)
		{
			switch (c)
			{
			case '"': o += "\\\""; break;
			case '\\': o += "\\\\"; break;
			case '\n': o += "\\n"; break;
			case '\r': o += "\\r"; break;
			case '\t': o += "\\t"; break;
			default:
				if (c < 0x20)
				{
					char b[8];
					snprintf(b, sizeof(b), "\\u%04x", c);
					o += b;
				}
				else
					o += (char)c;
			}
		}
		return o + "\"";
	}

	// JSON text of a value: indent >= 0 = indented by tabs, -1 = compact, -2 = one line with spaces
	inline void write(const Value& v, std::string& out, int indent = 0)
	{
		// a small array or object of scalars ({"x": 0, "y": 0}) stays on one line
		auto scalar = [](const Value& c) { return c.type != Value::Array && c.type != Value::Object; };
		if (indent >= 0 && v.items.size() + v.members.size() <= 4
			&& std::all_of(v.items.begin(), v.items.end(), scalar)
			&& std::all_of(v.members.begin(), v.members.end(), [&](const auto& m) { return scalar(m.second); }))
			indent = -2;
		const char* comma = indent == -2 ? ", " : ",";
		auto line = [&](int level) { if (indent >= 0) { out += '\n'; out.append((size_t)level, '\t'); } };
		switch (v.type)
		{
		case Value::Null: out += "null"; break;
		case Value::Bool: out += v.boolean ? "true" : "false"; break;
		case Value::Number:
		{
			char b[32];
			if (v.integer || (std::floor(v.number) == v.number && std::fabs(v.number) < 1e15))
				snprintf(b, sizeof(b), "%.0f", v.number);
			else
				snprintf(b, sizeof(b), "%.9g", v.number);
			out += b;
			break;
		}
		case Value::String: out += quote(v.string); break;
		case Value::Array:
			if (v.items.empty()) { out += "[]"; break; }
			out += '[';
			for (size_t i = 0; i < v.items.size(); i++)
			{
				if (i) out += comma;
				line(indent + 1);
				write(v.items[i], out, indent < 0 ? indent : indent + 1);
			}
			line(indent);
			out += ']';
			break;
		case Value::Object:
			if (v.members.empty()) { out += "{}"; break; }
			out += '{';
			for (size_t i = 0; i < v.members.size(); i++)
			{
				if (i) out += comma;
				line(indent + 1);
				out += quote(v.members[i].first);
				out += indent == -1 ? ":" : ": ";
				write(v.members[i].second, out, indent < 0 ? indent : indent + 1);
			}
			line(indent);
			out += '}';
			break;
		}
	}

	inline std::string dump(const Value& v, bool pretty = true)
	{
		std::string out;
		write(v, out, pretty ? 0 : -1);
		return out;
	}
}

#endif
