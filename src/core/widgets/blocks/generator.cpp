// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Waves: sine, square, triangle, saw, or a random value kept for each period

#include "core/widgets/block.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace core
{
	namespace
	{
		struct Generator : Block
		{
			int op = 0;
			double period = 4.0, amplitude = 50.0, offset = 50.0;
			double value(double , double, double, Memory& m, double) const override
			{
				const double phase = std::fmod(m.time / period, 1.0);
				double wave = 0.0;
				switch (op)
				{
				case 1: wave = phase < 0.5 ? 1.0 : -1.0; break;
				case 2: wave = phase < 0.5 ? phase * 4.0 - 1.0 : 3.0 - phase * 4.0; break;
				case 3: wave = phase * 2.0 - 1.0; break;
				case 4:
					if (!m.started || std::floor(m.time / period) != m.step)
						m.step = std::floor(m.time / period), m.held = std::uniform_real_distribution<double>(-1.0, 1.0)(m.random);
					wave = m.held;
					break;
				default: wave = std::sin(phase * 2.0 * std::numbers::pi); break;
				}
				return offset + amplitude * wave;
			}
		};
	}

	std::unique_ptr<Widget> create_generator(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Generator>();
		block->op = (int)w.num("op");
		block->period = std::max(w.num("period", 4.0), 1e-3);
		block->amplitude = w.num("amplitude", 50.0);
		block->offset = w.num("offset", 50.0);
		// the input of a generator activates it, unless a condition is given
		const auto& inputs = w.get("inputs").items;
		if (!w.flag("enabled", inputs.empty() || inputs[0].type != json::Value::Number || inputs[0].number != 0.0))
			block->enabled = "off";
		else if (!inputs.empty() && inputs[0].type == json::Value::String)
			block->enabled = inputs[0].string;
		return connect(std::move(block), w);
	}
}
