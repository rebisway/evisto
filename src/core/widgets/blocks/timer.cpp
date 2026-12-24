// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Timer: on delay, pulse when A rises, or blinker while A is on

#include "core/widgets/block.h"
#include <algorithm>
#include <cmath>

namespace core
{
	namespace
	{
		struct Timer : Block
		{
			int op = 0;
			double period = 4.0;
			double value(double a, double, double, Memory& m, double) const override
			{
				const bool high = a != 0.0, rising = high && !m.last_high;
				switch (op)
				{
				case 1:
					if (rising)
						m.since = m.time, m.running = true;
					return m.running && m.time - m.since < period ? 1.0 : 0.0;
				case 2:
					return high && std::fmod(m.time / period, 1.0) < 0.5 ? 1.0 : 0.0;
				default:
					if (rising || !m.started)
						m.since = m.time;
					return high && m.time - m.since >= period ? 1.0 : 0.0;
				}
			}
		};
	}

	std::unique_ptr<Widget> create_timer(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Timer>();
		block->op = (int)w.num("op");
		block->period = std::max(w.num("period", 4.0), 1e-3);
		return connect(std::move(block), w);
	}
}
