// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/sequence.h"
#include <cstdio>
#include <cstdlib>

namespace core
{
	bool ChannelInfo::fits(const Value& value) const
	{
		if (std::holds_alternative<std::monostate>(value) || type == Type::Any)
			return true;
		if (std::holds_alternative<Level>(value) || std::holds_alternative<std::vector<double>>(value))
			return false;
		if (type == Type::Text)
			return std::holds_alternative<std::string>(value);
		if (std::holds_alternative<std::string>(value))
			return false;
		const double v = number_of(value);
		if (type == Type::Switch)
			return v == 0.0 || v == 1.0;
		return !ranged || (v >= min && v <= max);
	}

	std::vector<Write> reset_writes(const ChannelInfos& channels)
	{
		std::vector<Write> writes;
		for (const auto& [name, info] : channels)
			if (!std::holds_alternative<std::monostate>(info.initial))
				writes.push_back({ name, info.initial, Write::Operation::Set, "application" });
		return writes;
	}

	bool holds(const std::string& condition, const std::function<Value(const std::string&)>& read)
	{
		auto trimmed = [](const std::string& s) {
			const size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
			return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
		};
		const std::string c = trimmed(condition);
		if (c.empty())
			return true;
		const size_t at = c.find_first_of("=<>!", 1);
		if (at == std::string::npos)
		{
			const bool no = c[0] == '!';
			return truth(read(trimmed(c.substr(no ? 1 : 0)))) != no;
		}
		const size_t size = at + 1 < c.size() && c[at + 1] == '=' ? 2 : 1;
		const std::string op = c.substr(at, size);
		std::string right = trimmed(c.substr(at + size));
		const bool quoted = right.size() >= 2 && (right[0] == '"' || right[0] == '\'') && right.back() == right[0];
		if (quoted)
			right = right.substr(1, right.size() - 2);
		const Value v = read(trimmed(c.substr(0, at)));
		if (std::holds_alternative<std::monostate>(v))
			return op == "!=";
		const Value* named = quoted ? nullptr : constant(right);
		const std::string* text = std::get_if<std::string>(&v);
		if (named && std::holds_alternative<bool>(*named) && !text && (op == "=" || op == "==" || op == "!="))
			return (truth(v) == truth(*named)) != (op == "!=");
		char* end = nullptr;
		const double number = named ? number_of(*named) : std::strtod(right.c_str(), &end);
		int order;
		if (std::holds_alternative<double>(v) && (named || (end != right.c_str() && !*end)))
			order = number_of(v) < number ? -1 : number_of(v) > number;
		else
		{
			char shown[32];
			std::snprintf(shown, sizeof(shown), "%.12g", number_of(v));
			order = (text ? *text : std::holds_alternative<bool>(v) ? std::string(truth(v) ? "true" : "false") : std::string(shown)).compare(right);
		}
		if (op == "==" || op == "=") return order == 0;
		if (op == "!=") return order != 0;
		if (op == "<") return order < 0;
		if (op == "<=") return order <= 0;
		if (op == ">") return order > 0;
		return op == ">=" && order >= 0;
	}

	bool Sequence::find(const std::string& id, size_t& position) const
	{
		int found = 0;
		for (size_t i = 0; i < _widgets.size(); i++)
			if (!id.empty() && _widgets[i]->id == id)
				position = i, ++found;
		return found == 1;
	}
}
