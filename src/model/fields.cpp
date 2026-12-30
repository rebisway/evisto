// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/fields.h"
#include <algorithm>
#include <numbers>

namespace model
{
	static std::string trimmed(const std::string& s)
	{
		const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
		return a == std::string::npos ? "" : s.substr(a, b - a + 1);
	}

	// A value as a text shows it: lists are joined by commas, objects stay in JSON
	static std::string shown(const json::Value& v)
	{
		char n[48];
		std::string list;
		switch (v.type)
		{
		case json::Value::String: return v.string;
		case json::Value::Bool: return v.boolean ? "true" : "false";
		case json::Value::Number:
			std::snprintf(n, sizeof(n), "%.12g", v.number);
			return n;
		case json::Value::Array:
			for (const json::Value& i : v.items)
				list += (list.empty() ? "" : ", ") + shown(i);
			return list;
		case json::Value::Object: return json::dump(v, false);
		default: return "";
		}
	}

	// ".2f", ".1%", "d"; false for another format
	static bool formatted(const json::Value& v, const std::string& format, std::string& out)
	{
		int digits = format == "d" ? 0 : -1;
		const char kind = format.empty() ? 0 : format.back();
		if (format.size() == 3 && format[0] == '.' && format[1] >= '0' && format[1] <= '9' && (kind == 'f' || kind == '%'))
			digits = format[1] - '0';
		if (digits < 0)
			return false;
		if (v.type != json::Value::Number)
			return out = shown(v), true;
		char n[400];
		std::snprintf(n, sizeof(n), "%.*f", digits, v.number * (kind == '%' ? 100.0 : 1.0));
		out = n;
		if (kind == '%')
			out += '%';
		return true;
	}

	void Fields::set(const std::string& data, const std::string& shared)
	{
		auto read = [](const std::string& text, std::string& last, json::Value& value) {
			if (text == last)
				return;
			last = text;
			value = json::Value();
			if (!text.empty() && !json::parse(text, value))
				value = json::Value();
		};
		read(data, _data_text, _data);
		read(shared, _shared_text, _shared);
	}

	const json::Value* Fields::constant(const std::string& name)
	{
		static const json::Value zero = json::Value::of(0.0), one = json::Value::of(1.0);
		static const json::Value pi = json::Value::of(std::numbers::pi), tau = json::Value::of(2.0 * std::numbers::pi),
			e = json::Value::of(std::numbers::e), gravity = json::Value::of(9.80665);
		if (name == "pi") return &pi;
		if (name == "tau") return &tau;
		if (name == "e") return &e;
		if (name == "g") return &gravity;
		if (name == "on" || name == "true")
			return &one;
		if (name == "off" || name == "false")
			return &zero;
		return nullptr;
	}

	std::vector<std::string> Fields::names() const
	{
		std::vector<std::string> out = { "on", "off", "true", "false", "pi", "tau", "e", "g" };
		for (const json::Value* v : { &_live, &_shared, &_data, &_defaults })
			for (const auto& m : v->members)
				out.push_back(m.first);
		out.insert(out.end(), _declared.begin(), _declared.end());
		for (const std::set<std::string>& names : _released)
			out.insert(out.end(), names.begin(), names.end());
		std::sort(out.begin(), out.end());
		out.erase(std::unique(out.begin(), out.end()), out.end());
		return out;
	}

	void Fields::write(const json::Value& values, bool saved)
	{
		auto erase = [](json::Value& object, const std::string& name) {
			object.members.erase(std::remove_if(object.members.begin(), object.members.end(),
				[&](const auto& member) { return member.first == name; }), object.members.end());
		};
		json::Value& target = saved ? _data : _shared;
		if (target.type != json::Value::Object)
			target = json::Value::object();
		for (const auto& [name, value] : values.members)
		{
			if (constant(name))
				continue;
			erase(target, name);
			_released[saved].erase(name);
			if (saved)
				_released[0].erase(name);
			if (value.type != json::Value::Null)
				target.set(name, value);
			if (saved)
				erase(_shared, name);
		}
		// The next complete snapshot may differ even if its JSON matches the previous snapshot.
		_data_text.assign(1, '\0');
		_shared_text.assign(1, '\0');
	}

	void Fields::release(const json::Value& values, bool saved)
	{
		json::Value& target = saved ? _data : _shared;
		for (const auto& [name, value] : values.members)
		{
			if (value.type == json::Value::Null || value.type == json::Value::Array || value.type == json::Value::Object || constant(name))
				continue;
			target.members.erase(std::remove_if(target.members.begin(), target.members.end(),
				[&](const auto& member) { return member.first == name; }), target.members.end());
			_released[saved].insert(name);
		}
	}

	void Fields::set_live(const std::string& name, double value)
	{
		if (constant(name))
			return;
		for (auto& m : _live.members)
			if (m.first == name)
			{
				m.second = json::Value::of(value);
				return;
			}
		_live.set(name, json::Value::of(value));
	}

	const json::Value* Fields::find(const std::string& path) const
	{
		if (const json::Value* v = constant(path))
			return v;
		// a simple value of the dictionaries is in its channel only
		json::Value held;
		if ((_released[0].count(path) || _released[1].count(path)) && _channels && _channels(path, held))
			return &(_read[path] = std::move(held));
		const json::Value* stored = kept(path);
		// a list or an object keeps its shape: its channel only holds it as a text
		if (stored && (stored->type == json::Value::Array || stored->type == json::Value::Object))
			return stored;
		json::Value current;
		if (_channels && _channels(path, current))
			return &(_read[path] = std::move(current));
		return stored;
	}

	// Value at a path such as "quote.lines.0", in the values of the blocks first, then in ui.shared, ui.data and the
	// defaults; null when there is none
	const json::Value* Fields::kept(const std::string& path) const
	{
		for (const json::Value* v : { &_live, &_shared, &_data, &_defaults })
		{
			size_t p = 0;
			while (v && p <= path.size())
			{
				const size_t dot = std::min(path.find('.', p), path.size());
				const std::string name = path.substr(p, dot - p);
				p = dot + 1;
				const json::Value* next = nullptr;
				if (v->type == json::Value::Object)
				{
					for (const auto& m : v->members)
						if (m.first == name)
							next = &m.second;
				}
				else if (v->type == json::Value::Array && !name.empty() && name.size() < 8 && name.find_first_not_of("0123456789") == std::string::npos)
				{
					const size_t i = std::stoul(name);
					next = i < v->items.size() ? &v->items[i] : nullptr;
				}
				v = next;
			}
			if (v)
				return v;
		}
		return nullptr;
	}

	bool Fields::fill(const std::string& text, std::string& out) const
	{
		size_t open = text.find("{{");
		if (open == std::string::npos)
			return false;
		out.clear();
		size_t done = 0;
		bool replaced = false;
		for (; open != std::string::npos; open = text.find("{{", open))
		{
			const size_t close = text.find("}}", open + 2);
			if (close == std::string::npos)
				break;
			std::string name = text.substr(open + 2, close - open - 2), fallback, format, value;
			const size_t bar = name.find('|');
			if (bar != std::string::npos)
				fallback = name.substr(bar + 1), name.resize(bar);
			const size_t colon = name.find(':');
			if (colon != std::string::npos)
				format = trimmed(name.substr(colon + 1)), name.resize(colon);
			const json::Value* v = find(trimmed(name));
			const bool known = v && (format.empty() ? (value = shown(*v), true) : formatted(*v, format, value));
			if (!known && bar == std::string::npos)
			{
				open += 2;
				continue;
			}
			out.append(text, done, open - done);
			out += known && !(value.empty() && bar != std::string::npos) ? value : fallback;
			done = open = close + 2;
			replaced = true;
		}
		out.append(text, done, std::string::npos);
		return replaced;
	}

	// Whether a value counts as true in a condition, with the rules of Python
	static bool truth(const json::Value& v)
	{
		switch (v.type)
		{
		case json::Value::Bool: return v.boolean;
		case json::Value::Number: return v.number != 0.0;
		case json::Value::String: return !v.string.empty();
		case json::Value::Array: return !v.items.empty();
		case json::Value::Object: return !v.members.empty();
		default: return false;
		}
	}

	bool Fields::holds(const std::string& condition) const
	{
		const std::string c = trimmed(condition);
		if (c.empty())
			return true;
		if (c.rfind("lang:", 0) == 0)
			return ("," + c.substr(5) + ",").find("," + language + ",") != std::string::npos;
		const size_t at = c.find_first_of("=<>!", 1);
		if (at == std::string::npos)
		{
			const bool no = c[0] == '!';
			const json::Value* v = find(trimmed(c.substr(no)));
			return (v && truth(*v)) != no;
		}
		const size_t size = at + 1 < c.size() && c[at + 1] == '=' ? 2 : 1;
		const std::string op = c.substr(at, size);
		std::string right = trimmed(c.substr(at + size));
		const bool quoted = right.size() >= 2 && (right[0] == '"' || right[0] == '\'') && right.back() == right[0];
		if (quoted)
			right = right.substr(1, right.size() - 2);
		const json::Value* v = find(trimmed(c.substr(0, at)));
		if (!v)
			return op == "!=";
		const json::Value* named = quoted ? nullptr : constant(right);
		if (named && (right == "on" || right == "off" || right == "true" || right == "false")
			&& (v->type == json::Value::Number || v->type == json::Value::Bool) && (op == "=" || op == "==" || op == "!="))
			return (truth(*v) == truth(*named)) != (op == "!=");
		char* end = nullptr;
		const double number = named ? named->number : std::strtod(right.c_str(), &end);
		int order;
		if (v->type == json::Value::Number && (named || (end != right.c_str() && !*end)))
			order = v->number < number ? -1 : v->number > number;
		else
			order = shown(*v).compare(right);
		if (op == "==" || op == "=") return order == 0;
		if (op == "!=") return order != 0;
		if (op == "<") return order < 0;
		if (op == "<=") return order <= 0;
		if (op == ">") return order > 0;
		return op == ">=" && order >= 0;
	}
}
