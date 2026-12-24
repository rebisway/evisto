// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/nodes.h"
#include <cmath>
#include <numbers>

namespace core
{
	std::vector<std::string> Table::inputs() const
	{
		std::vector<std::string> names;
		for (const Input& input : in)
			names.push_back(input.channel);
		return names;
	}

	void Table::compute(Context& context, double&, double) const
	{
		size_t row = 0;
		for (const Input& input : in)
			row = (row << 1) | (input.read(context) != 0.0);
		const int bits = row < rows.size() ? rows[row] : 0;
		for (size_t i = 0; i < out.size(); i++)
			context.write({ out[i], double((bits >> i) & 1) });
	}

	void Table::idle(Context& context, double&) const
	{
		for (const std::string& name : out)
			context.write({ name, 0.0 });
	}

	void Gear::compute(Context& context, double& angle, double dt) const
	{
		constexpr double pi = std::numbers::pi;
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
	}
}
