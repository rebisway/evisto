// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// PID controller of the measure B towards the setpoint A

#include "core/widgets/block.h"
#include <algorithm>

namespace core
{
	namespace
	{
		struct Pid : Block
		{
			double kp = 1.0, ki = 0.2, kd = 0.0, min = 0.0, max = 100.0;
			double value(double a, double b, double, Memory& m, double dt) const override
			{
				const double error = a - b;
				const double derivative = m.started && dt > 0.0 ? (error - m.error) / dt : 0.0;
				const double integral = m.integral + error * dt;
				const double raw = kp * error + ki * integral + kd * derivative;
				const double out = std::clamp(raw, std::min(min, max), std::max(min, max));
				// the integral stops growing while the output is at a limit (anti-windup)
				if (raw == out)
					m.integral = integral;
				m.error = error;
				return out;
			}
		};
	}

	std::unique_ptr<Widget> create_pid(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Pid>();
		block->kp = w.num("kp", 1.0);
		block->ki = w.num("ki", 0.2);
		block->kd = w.num("kd", 0.0);
		block->min = w.num("min", 0.0);
		block->max = w.num("max", 100.0);
		return connect(std::move(block), w);
	}
}
