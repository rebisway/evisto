// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Threshold with hysteresis: on above its upper bound, off below its lower one

#include "core/widgets/block.h"
#include <algorithm>

namespace core
{
	namespace
	{
		struct Compare : Block
		{
			double threshold = 50.0, hysteresis = 0.0;
			double value(double a, double, double, Memory& m, double) const override
			{
				if (a > threshold + hysteresis * 0.5)
					return 1.0;
				return a < threshold - hysteresis * 0.5 ? 0.0 : m.out;
			}
		};
	}

	std::unique_ptr<Widget> create_compare(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Compare>();
		block->threshold = w.num("threshold", 50.0);
		block->hysteresis = std::max(w.num("hysteresis"), 0.0);
		return connect(std::move(block), w);
	}
}
