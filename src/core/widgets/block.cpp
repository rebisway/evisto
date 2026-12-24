// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/block.h"
#include <cmath>

namespace core
{
	std::unique_ptr<Widget> connect(std::unique_ptr<Block> block, const json::Value& w)
	{
		const auto& inputs = w.get("inputs").items;
		for (size_t i = 0; i < 3 && i < inputs.size(); i++)
			block->in[i] = read_input(inputs[i]);
		block->output = w.str("output");
		return block;
	}

	void Block::update(Context& context, std::any& state, double dt) const
	{
		if (!state.has_value())
			state = Memory();
		Memory& m = std::any_cast<Memory&>(state);
		m.time += dt;
		const double a = in[0].read(context), b = in[1].read(context), c = in[2].read(context);
		double out = value(a, b, c, m, dt);
		if (!std::isfinite(out))
			out = 0.0;
		m.out = out;
		m.last_high = a != 0.0;
		m.started = true;
		if (!output.empty())
			context.write({ output, out });
		context.write({ probe, out });
	}

	void Block::idle(Context& context, std::any& state) const
	{
		state.reset();
		if (!output.empty())
			context.write({ output, 0.0 });
		context.write({ probe, 0.0 });
	}
}
