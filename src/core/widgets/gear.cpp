// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/gear.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace core
{
	namespace
	{
		constexpr double pi = std::numbers::pi;

		// The gear of the slide which writes the channel `output`
		const json::Value* driver_of(const json::Value& slide, const std::string& output)
		{
			for (const json::Value& w : slide.get("widgets").items)
				if (w.str("type") == "gear" && w.str("output") == output)
					return &w;
			return nullptr;
		}
	}

	std::unique_ptr<Widget> create_gear(const json::Value& w, const Source& source)
	{
		auto gear = std::make_unique<Gear>();
		gear->teeth = std::clamp((int)w.num("teeth", 20), 3, 400);
		gear->speed = { w.str("channel"), w.num("speed", 10.0) };
		gear->output = w.str("output");
		const std::string mesh = w.str("mesh");
		if (const json::Value* driver = mesh.empty() ? nullptr : driver_of(source.slide, mesh); driver && driver != &w)
		{
			const json::Value &from = driver->get("frame"), &to = w.get("frame");
			const double dx = to.num("x") + to.num("w") * 0.5 - from.num("x") - from.num("w") * 0.5;
			const double dy = to.num("y") + to.num("h") * 0.5 - from.num("y") - from.num("h") * 0.5;
			gear->mesh = mesh;
			gear->line = std::atan2(dy, dx) * 180.0 / pi;
			gear->driver_teeth = std::clamp((int)driver->num("teeth", 20), 3, 400);
		}
		return gear;
	}

	void Gear::update(Context& context, std::any& state, double dt) const
	{
		if (!state.has_value())
			state = 0.0;
		double& angle = std::any_cast<double&>(state);
		if (!mesh.empty())
		{
			// a tooth of the driver on the line of the centres faces a gap of this gear
			const double theta = line * pi / 180.0, driver = number_of(context.read(mesh)) * pi / 180.0;
			angle = theta + pi - pi / teeth - (double)driver_teeth / teeth * (driver - theta);
		}
		else
			angle = std::remainder(angle + speed.read(context) / 60.0 * 2.0 * pi * dt, 2.0 * pi * 1000.0);
		if (!output.empty())
			context.write({ output, std::remainder(angle * 180.0 / pi, 360.0) });
		context.write({ probe, std::remainder(angle * 180.0 / pi, 360.0) });
	}
}
