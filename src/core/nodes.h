// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The continuous nodes: logic and gears

#pragma once
#include "core/sequence.h"

namespace core
{
	// A channel, or a fixed value when none is named
	struct Input
	{
		std::string channel;
		double value = 0.0;
		double read(const Context& context) const { return channel.empty() ? value : number_of(context.read(channel)); }
	};

	// Truth table: the inputs index a row, the first one as the high bit; the bits of the row go to the outputs
	struct Table : Continuous
	{
		std::vector<Input> in;
		std::vector<std::string> out;
		std::vector<int> rows;
		std::vector<std::string> inputs() const override;
		std::vector<std::string> outputs() const override { return out; }
		void compute(Context& context, double& state, double dt) const override;
		void idle(Context& context, double& state) const override;
	};

	// A gear turns at its speed, or follows the one it meshes with through the channel `mesh`. Angles in degrees.
	struct Gear : Continuous
	{
		int teeth = 20, driver_teeth = 20;
		double line = 0.0;						// direction from the centre of the driver to this one
		Input speed;							// turns per minute, when not meshed
		std::string mesh, output;
		std::vector<std::string> inputs() const override { return { mesh.empty() ? speed.channel : mesh }; }
		std::vector<std::string> outputs() const override { return { output }; }
		void compute(Context& context, double& angle, double dt) const override;
	};
}
