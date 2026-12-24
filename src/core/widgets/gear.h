// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Gears

#pragma once
#include "core/widgets/source.h"
#include "core/widgets/input.h"

namespace core
{
	// A gear turns at its speed, or follows the one it meshes with through the channel `mesh`. Angles in degrees.
	struct Gear : Widget
	{
		int teeth = 20, driver_teeth = 20;
		double line = 0.0;						// direction from the centre of the driver to this one
		Input speed;							// turns per minute, when not meshed
		std::string mesh, output;
		bool continuous() const override { return true; }
		std::vector<std::string> inputs() const override { return { mesh.empty() ? speed.channel : mesh }; }
		std::vector<std::string> outputs() const override { return { output }; }
		void update(Context& context, std::any& state, double dt) const override;
	};

	std::unique_ptr<Widget> create_gear(const json::Value& widget, const Source& source);
}
