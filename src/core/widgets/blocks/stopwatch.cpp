// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Counts seconds while A is on, or from a press on A to the next one; B brings it back to 0

#include "core/widgets/block.h"

namespace core
{
	namespace
	{
		struct Stopwatch : Block
		{
			bool pressed = false;
			double value(double a, double b, double, Memory& m, double dt) const override
			{
				const bool high = a != 0.0;
				if (pressed && high && !m.last_high && m.started)
					m.running = !m.running;
				return b != 0.0 ? 0.0 : m.out + ((pressed ? m.running : high) ? dt : 0.0);
			}
		};
	}

	std::unique_ptr<Widget> create_stopwatch(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Stopwatch>();
		block->pressed = w.num("op") == 1;
		return connect(std::move(block), w);
	}
}
