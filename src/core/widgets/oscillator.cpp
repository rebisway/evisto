// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/oscillator.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace core
{
	namespace
	{
		constexpr double pi = std::numbers::pi;

		struct Swing { double position = 0.0, speed = 0.0; bool running = false; };
	}

	// Both kinds share the three inputs of the block; their meaning depends on the kind
	std::unique_ptr<Widget> create_oscillator(const json::Value& w, const Source&)
	{
		auto widget = std::make_unique<Oscillator>();
		const auto& inputs = w.get("inputs").items;
		Input* targets[] = { &widget->first, &widget->second, &widget->third };
		for (size_t i = 0; i < 3 && i < inputs.size(); i++)
			*targets[i] = read_input(inputs[i]);
		widget->spring = w.str("kind") == "spring";
		widget->amplitude = w.num("amplitude", 50.0);
		widget->output = w.str("output");
		return widget;
	}

	void Oscillator::update(Context& context, std::any& state, double dt) const
	{
		const bool fresh = !state.has_value();
		if (fresh)
			state = Swing{ spring ? amplitude : amplitude * pi / 180.0 };
		Swing& swing = std::any_cast<Swing&>(state);
		const double a = first.read(context), b = second.read(context), c = third.read(context);
		// a rise of the release input puts the pendulum back where it is let go from
		if (!spring)
		{
			if (c != 0.0 && !swing.running && !fresh)
				swing.position = amplitude * pi / 180.0, swing.speed = 0.0;
			swing.running = c != 0.0;
		}
		// small steps for a steady swing
		for (int i = 0; i < 8; i++)
		{
			const double h = dt / 8.0;
			const double force = spring ? (-std::max(a, 0.0) * swing.position - std::max(c, 0.0) * swing.speed) / std::max(b, 0.001)
				: -9.81 / std::max(a, 0.01) * std::sin(swing.position) - std::max(b, 0.0) * swing.speed;
			swing.speed += force * h;
			swing.position += swing.speed * h;
		}
		if (!output.empty())
			context.write({ output, spring ? swing.position : std::remainder(swing.position * 180.0 / pi, 360.0) });
		context.write({ probe, spring ? swing.position : std::remainder(swing.position * 180.0 / pi, 360.0) });
	}

	void Oscillator::idle(Context& context, std::any& state) const
	{
		state.reset();
		if (!output.empty())
			context.write({ output, 0.0 });
		context.write({ probe, 0.0 });
	}
}
