// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/formula.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <numbers>

namespace model::formula
{
	namespace
	{
		constexpr int max_depth = 64;
		constexpr size_t max_length = 2000;

		// Recursive descent, from the loosest operator to the tightest:
		// ternary > || > && > comparison > + - > * / % > unary > ^ > primary
		struct Parser
		{
			const std::string& s;
			const Names& names;
			size_t i = 0;
			int depth = 0;
			std::string fault;

			void blank() { while (i < s.size() && std::isspace((unsigned char)s[i])) i++; }
			bool eat(const char* op)
			{
				blank();
				const size_t n = std::strlen(op);
				if (s.compare(i, n, op) != 0)
					return false;
				// '<' is not the start of '<=', '!' not of '!=', '=' alone is not an operator
				if (n == 1 && i + 1 < s.size() && s[i + 1] == '=' && std::strchr("<>!", op[0]))
					return false;
				i += n;
				return true;
			}
			bool fail(const char* what)
			{
				if (fault.empty())
					fault = std::string(what) + " (" + std::to_string(i + 1) + ")";
				return false;
			}

			bool ternary(double& v)
			{
				if (++depth > max_depth)
					return fail("too deep");
				bool ok = disjunction(v);
				if (ok && eat("?"))
				{
					double x = 0.0, y = 0.0;
					ok = ternary(x) && (eat(":") || fail("':' expected")) && ternary(y);
					v = v != 0.0 ? x : y;
				}
				depth--;
				return ok;
			}
			bool disjunction(double& v)
			{
				if (!conjunction(v))
					return false;
				while (eat("||"))
				{
					double r = 0.0;
					if (!conjunction(r))
						return false;
					v = (v != 0.0 || r != 0.0) ? 1.0 : 0.0;
				}
				return true;
			}
			bool conjunction(double& v)
			{
				if (!comparison(v))
					return false;
				while (eat("&&"))
				{
					double r = 0.0;
					if (!comparison(r))
						return false;
					v = (v != 0.0 && r != 0.0) ? 1.0 : 0.0;
				}
				return true;
			}
			bool comparison(double& v)
			{
				if (!sum(v))
					return false;
				for (;;)
				{
					int op = -1;
					if (eat("<=")) op = 0; else if (eat(">=")) op = 1; else if (eat("==")) op = 2; else if (eat("!=")) op = 3;
					else if (eat("<")) op = 4; else if (eat(">")) op = 5;
					if (op < 0)
						return true;
					double r = 0.0;
					if (!sum(r))
						return false;
					const bool t = op == 0 ? v <= r : op == 1 ? v >= r : op == 2 ? v == r : op == 3 ? v != r : op == 4 ? v < r : v > r;
					v = t ? 1.0 : 0.0;
				}
			}
			bool sum(double& v)
			{
				if (!product(v))
					return false;
				for (;;)
				{
					const bool plus = eat("+");
					if (!plus && !eat("-"))
						return true;
					double r = 0.0;
					if (!product(r))
						return false;
					v = plus ? v + r : v - r;
				}
			}
			bool product(double& v)
			{
				if (!unary(v))
					return false;
				for (;;)
				{
					int op = eat("*") ? 0 : eat("/") ? 1 : eat("%") ? 2 : -1;
					if (op < 0)
						return true;
					double r = 0.0;
					if (!unary(r))
						return false;
					v = op == 0 ? v * r : op == 1 ? (r != 0.0 ? v / r : 0.0) : (r != 0.0 ? std::fmod(v, r) : 0.0);
				}
			}
			bool unary(double& v)
			{
				if (++depth > max_depth)
					return fail("too deep");
				bool ok;
				if (eat("-"))
					ok = unary(v), v = -v;
				else if (eat("+"))
					ok = unary(v);
				else if (eat("!"))
					ok = unary(v), v = v == 0.0 ? 1.0 : 0.0;
				else
					ok = power(v);
				depth--;
				return ok;
			}
			bool power(double& v)
			{
				if (!primary(v))
					return false;
				if (eat("^"))
				{
					double r = 0.0;
					if (!unary(r))							// right to left: 2^3^2 is 2^9
						return false;
					v = std::pow(v, r);
				}
				return true;
			}
			bool primary(double& v)
			{
				blank();
				if (i >= s.size())
					return fail("value expected");
				if (eat("("))
					return ternary(v) && (eat(")") || fail("')' expected"));
				const char ch = s[i];
				if (std::isdigit((unsigned char)ch) || ch == '.')
				{
					char* end = nullptr;
					v = std::strtod(s.c_str() + i, &end);
					if (end == s.c_str() + i)
						return fail("number expected");
					i = end - s.c_str();
					return true;
				}
				if (!std::isalpha((unsigned char)ch) && ch != '_')
					return fail("unexpected sign");
				const size_t start = i;
				while (i < s.size() && (std::isalnum((unsigned char)s[i]) || s[i] == '_'))
					i++;
				const std::string name = s.substr(start, i - start);
				if (eat("("))
				{
					std::vector<double> args;
					if (!eat(")"))
					{
						do
						{
							double x = 0.0;
							if (!ternary(x))
								return false;
							args.push_back(x);
						} while (eat(","));
						if (!eat(")"))
							return fail("')' expected");
					}
					return call(name, args, v);
				}
				for (const auto& [n, value] : names)
					if (n == name)
						return v = value, true;
				if (name == "pi") return v = std::numbers::pi, true;
				if (name == "tau") return v = 2.0 * std::numbers::pi, true;
				if (name == "e") return v = std::numbers::e, true;
				if (name == "g") return v = 9.80665, true;
				if (name == "on" || name == "true") return v = 1.0, true;
				if (name == "off" || name == "false") return v = 0.0, true;
				i = start;
				return fail(("unknown name " + name).c_str());
			}
			bool call(const std::string& f, const std::vector<double>& x, double& v)
			{
				const size_t n = x.size();
				auto one = [&](double (*fn)(double)) { return n == 1 ? (v = fn(x[0]), true) : fail("one value expected"); };
				if (f == "sin") return one(std::sin);
				if (f == "cos") return one(std::cos);
				if (f == "tan") return one(std::tan);
				if (f == "asin") return one(std::asin);
				if (f == "acos") return one(std::acos);
				if (f == "atan") return one(std::atan);
				if (f == "sqrt") return one(std::sqrt);
				if (f == "abs") return one(std::fabs);
				if (f == "exp") return one(std::exp);
				if (f == "log") return one(std::log);
				if (f == "log10") return one(std::log10);
				if (f == "floor") return one(std::floor);
				if (f == "ceil") return one(std::ceil);
				if (f == "round") return one(std::round);
				if (f == "sign") return n == 1 ? (v = (x[0] > 0.0) - (x[0] < 0.0), true) : fail("one value expected");
				if (f == "atan2") return n == 2 ? (v = std::atan2(x[0], x[1]), true) : fail("two values expected");
				if (f == "pow") return n == 2 ? (v = std::pow(x[0], x[1]), true) : fail("two values expected");
				if (f == "min" && n >= 1) return v = *std::min_element(x.begin(), x.end()), true;
				if (f == "max" && n >= 1) return v = *std::max_element(x.begin(), x.end()), true;
				if (f == "clamp") return n == 3 ? (v = std::clamp(x[0], std::min(x[1], x[2]), std::max(x[1], x[2])), true) : fail("three values expected");
				return fail(("unknown function " + f).c_str());
			}
		};
	}

	bool evaluate(const std::string& text, const Names& names, double& out, std::string* error)
	{
		if (text.size() > max_length)
		{
			if (error)
				*error = "too long";
			return false;
		}
		Parser p{ text, names };
		double v = 0.0;
		bool ok = p.ternary(v);
		p.blank();
		if (ok && p.i < text.size())
			ok = p.fail("unexpected sign");
		if (!ok)
		{
			if (error)
				*error = p.fault;
			return false;
		}
		out = std::isfinite(v) ? v : 0.0;
		return true;
	}
}
