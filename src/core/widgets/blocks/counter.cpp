// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Counts the rises of A; B brings it back to 0

#include "core/widgets/block.h"

namespace core
{
	namespace
	{
		struct Counter : Block
		{
			double value(double a, double b, double, Memory& m, double) const override
			{
				return b != 0.0 ? 0.0 : m.out + (a != 0.0 && !m.last_high && m.started ? 1.0 : 0.0);
			}
		};
	}

	std::unique_ptr<Widget> create_counter(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Counter>();
		return connect(std::move(block), w);
	}
}
