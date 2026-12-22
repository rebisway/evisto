// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cmath>
#include <cstdlib>
#include <cctype>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <utility>

namespace model
{
	// Numeric expressions are evaluated directly, without running a scripting interpreter.
	class AlgorithmExpression
	{
	public:
		using Variables = std::map<std::string, double>;
		using Lists = std::map<std::string, std::vector<double>>;
		using Channel = std::function<bool(const std::string&, double&)>;
		AlgorithmExpression(const Variables& variables, const Lists& lists, Channel channel)
			: _variables(variables), _lists(lists), _channel(std::move(channel)) {}
		bool evaluate(const std::string& text, double& value)
		{
			if (text.empty() || text.size() > 512) return false;
			_valid = true; _at = text.c_str();
			value = sum(); skip();
			return _valid && *_at == 0 && std::isfinite(value);
		}
	private:
		const Variables& _variables;
		const Lists& _lists;
		Channel _channel;
		const char* _at = nullptr;
		bool _valid = true;
		void skip() { while (std::isspace((unsigned char)*_at)) ++_at; }
		bool take(char ch) { skip(); if (*_at != ch) return false; ++_at; return true; }
		double error() { _valid = false; return 0.0; }
		std::string name(bool channel = false)
		{
			skip(); const char* first = _at;
			while (std::isalnum((unsigned char)*_at) || *_at == '_' || (channel && *_at == '.')) ++_at;
			return std::string(first, _at);
		}
		double sum()
		{
			double a = product();
			while (_valid) { if (take('+')) a += product(); else if (take('-')) a -= product(); else break; }
			return a;
		}
		double product()
		{
			double a = unary();
			while (_valid)
			{
				if (take('*')) a *= unary();
				else if (take('/')) { const double b = unary(); if (b == 0) return error(); a /= b; }
				else if (take('%')) { const double b = unary(); if (b == 0) return error(); a = std::fmod(a,b); }
				else break;
			}
			return a;
		}
		double unary()
		{
			if (take('+')) return unary();
			if (take('-')) return -unary();
			double a = primary();
			if (take('^')) a = std::pow(a,unary());
			return a;
		}
		double primary()
		{
			if (take('(')) { const double a = sum(); return take(')') ? a : error(); }
			if (take('$')) { const std::string channel = name(true); double v = 0; return !channel.empty() && _channel(channel,v) ? v : error(); }
			skip();
			if (std::isdigit((unsigned char)*_at) || *_at == '.')
			{
				char* end = nullptr; const double a = std::strtod(_at,&end);
				if (end == _at) return error(); _at = end; return a;
			}
			const std::string key = name();
			if (key.empty()) return error();
			if (take('['))
			{
				const double i = sum(); const auto list = _lists.find(key);
				if (!take(']') || list == _lists.end() || !std::isfinite(i) || i < 0 || i != std::floor(i) || i >= list->second.size()) return error();
				return list->second[(size_t)i];
			}
			if (take('('))
			{
				if (key == "len") { const auto list = _lists.find(name()); return take(')') && list != _lists.end() ? (double)list->second.size() : error(); }
				const double a = sum();
				if (take(','))
				{
					const double b = sum(); if (!take(')')) return error();
					if (key == "min") return std::fmin(a,b);
					if (key == "max") return std::fmax(a,b);
					if (key == "pow") return std::pow(a,b);
					return error();
				}
				if (!take(')')) return error();
				if (key == "sin") return std::sin(a);
				if (key == "cos") return std::cos(a);
				if (key == "tan") return std::tan(a);
				if (key == "sqrt") return std::sqrt(a);
				if (key == "abs") return std::fabs(a);
				if (key == "exp") return std::exp(a);
				if (key == "log") return std::log(a);
				if (key == "floor") return std::floor(a);
				if (key == "ceil") return std::ceil(a);
				if (key == "round") return std::round(a);
				return error();
			}
			if (auto it = _variables.find(key); it != _variables.end()) return it->second;
			if (key == "pi") return 3.14159265358979323846;
			if (key == "tau") return 6.28318530717958647692;
			if (key == "e") return 2.71828182845904523536;
			return error();
		}
	};
}
