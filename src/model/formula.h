// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A formula of a block, read anew at each evaluation: numbers, the names given by the caller (a, b, c, t...), + - * / %
// ^, comparisons and && || ! (1 for true, 0 for false), cond ? x : y, and the functions sin cos tan asin acos atan atan2
// sqrt abs exp log log10 floor ceil round min max pow clamp sign. Nothing else can be reached from it: no file, no call
// outside this list, a depth bounded against a hostile text.

#pragma once
#ifndef _FORMULA_H
#define _FORMULA_H

#include <string>
#include <utility>
#include <vector>

namespace model::formula
{
	using Names = std::vector<std::pair<std::string, double>>;

	// The value of the text; false, with the place of the fault in `error`, when it cannot be read
	bool evaluate(const std::string& text, const Names& names, double& out, std::string* error = nullptr);
}

#endif
