// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A formula of a, b, c, t, dt and out; a text which cannot be read keeps the last value

#include "core/widgets/block.h"
#include "model/formula.h"

namespace core
{
	namespace
	{
		struct Formula : Block
		{
			std::string text = "a * b + c";
			double value(double a, double b, double c, Memory& m, double dt) const override
			{
				double v = 0.0;
				return model::formula::evaluate(text, { { "a", a }, { "b", b }, { "c", c }, { "t", m.time }, { "dt", dt }, { "out", m.out } }, v) ? v : m.out;
			}
		};
	}

	std::unique_ptr<Widget> create_formula(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Formula>();
		if (!w.str("formula").empty())
			block->text = w.str("formula");
		return connect(std::move(block), w);
	}
}
