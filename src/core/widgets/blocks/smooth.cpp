// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// First order filter

#include "core/widgets/block.h"
#include <algorithm>

namespace core
{
	namespace
	{
		struct Smooth : Block
		{
			double period = 4.0;
			double value(double a, double, double, Memory& m, double dt) const override
			{
				return m.started ? m.out + (a - m.out) * std::min(1.0, dt / period) : a;
			}
		};
	}

	std::unique_ptr<Widget> create_smooth(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Smooth>();
		block->period = std::max(w.num("period", 4.0), 1e-3);
		return connect(std::move(block), w);
	}
}
