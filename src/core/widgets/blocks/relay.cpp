// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Lets A through while the command is on (or off, for a normally closed relay)

#include "core/widgets/block.h"

namespace core
{
	namespace
	{
		struct Relay : Block
		{
			bool closed = false;
			double value(double a, double b, double, Memory&, double) const override
			{
				return (b != 0.0) != closed ? a : 0.0;
			}
		};
	}

	std::unique_ptr<Widget> create_relay(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Relay>();
		block->closed = w.num("op") == 1;
		return connect(std::move(block), w);
	}
}
