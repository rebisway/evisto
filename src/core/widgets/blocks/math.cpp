// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Arithmetic of two values: add, subtract, multiply, divide, smallest, largest, absolute value

#include "core/widgets/block.h"
#include <algorithm>
#include <cmath>

namespace core
{
	namespace
	{
		struct Math : Block
		{
			int op = 0;
			double value(double a, double b, double, Memory&, double) const override
			{
				switch (op)
				{
				case 1: return a - b;
				case 2: return a * b;
				case 3: return b != 0.0 ? a / b : 0.0;
				case 4: return std::min(a, b);
				case 5: return std::max(a, b);
				case 6: return std::fabs(a);
				default: return a + b;
				}
			}
		};
	}

	std::unique_ptr<Widget> create_math(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Math>();
		block->op = (int)w.num("op");
		return connect(std::move(block), w);
	}
}
