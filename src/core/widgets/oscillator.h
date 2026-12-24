// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pendulums and springs

#pragma once
#include "core/widgets/source.h"
#include "core/widgets/input.h"

namespace core
{
	// A mass which swings: a pendulum (angle in degrees) or a spring (distance from its rest)
	struct Oscillator : Widget
	{
		bool spring = false;
		Input first, second, third;				// pendulum: length, damping, release; spring: stiffness, mass, damping
		double amplitude = 50.0;				// where it is let go from
		std::string output;
		bool continuous() const override { return true; }
		std::vector<std::string> inputs() const override { return { first.channel, second.channel, third.channel }; }
		std::vector<std::string> outputs() const override { return { output }; }
		void update(Context& context, std::any& state, double dt) const override;
		void idle(Context& context, std::any& state) const override;
	};

	std::unique_ptr<Widget> create_oscillator(const json::Value& widget, const Source& source);
}
