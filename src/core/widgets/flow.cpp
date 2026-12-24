// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/flow.h"

namespace core
{
	Flow Assign::run(Context& context) const
	{
		Write w = write;
		if (!from.empty())
			w.value = context.read(from);
		context.write(std::move(w));
		return {};
	}

	Flow Jump::run(Context& context) const
	{
		if (!context.holds(condition))
			return {};
		return { call ? Flow::Kind::Call : Flow::Kind::Jump, target };
	}

	Flow WaitEvent::run(Context& context) const
	{
		Value value;
		if (!context.take(channel, value))
			return { Flow::Kind::Wait, {} };
		if (!into.empty())
			context.write({ into, value });
		return {};
	}

	Flow Delay::run(Context& context) const
	{
		return { context.elapsed() < seconds ? Flow::Kind::Wait : Flow::Kind::Next, {} };
	}

	Flow WaitFor::run(Context& context) const
	{
		return { context.holds(condition) ? Flow::Kind::Next : Flow::Kind::Wait, {} };
	}
}
