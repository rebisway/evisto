// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Integrates A between two limits; B brings it back to 0

#include "core/widgets/block.h"
#include <algorithm>

namespace core
{
	namespace
	{
		struct Integrator : Block
		{
			double gain = 1.0, min = 0.0, max = 100.0;
			double value(double a, double b, double, Memory& m, double dt) const override
			{
				return b != 0.0 ? 0.0 : std::clamp(m.out + a * gain * dt, std::min(min, max), std::max(min, max));
			}
		};
	}

	std::unique_ptr<Widget> create_integrator(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Integrator>();
		block->gain = w.num("gain", 1.0);
		block->min = w.num("min", 0.0);
		block->max = w.num("max", 100.0);
		return connect(std::move(block), w);
	}
}
