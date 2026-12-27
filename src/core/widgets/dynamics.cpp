// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks with a dynamic of their own: transfer function and envelope

#include "core/widgets/sequential.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace core
{
	namespace
	{
		std::vector<double> read_numbers(const std::string& text)
		{
			std::vector<double> list;
			for (const char* at = text.c_str(); *at;)
			{
				char* end = nullptr;
				const double value = std::strtod(at, &end);
				if (end == at)
					at++;
				else
					list.push_back(value), at = end;
			}
			return list;
		}

		struct Dynamics : Widget
		{
			Input in;
			std::string output;

			bool continuous() const override { return true; }
			std::vector<std::string> inputs() const override { return { in.channel }; }
			std::vector<std::string> outputs() const override { return { output }; }

			void publish(Context& context, double value) const
			{
				if (!output.empty())
					context.write({ output, value });
				context.write({ probe, value });
			}

			void idle(Context& context, std::any& state) const override
			{
				state.reset();
				publish(context, 0.0);
			}
		};

		// N(s) / D(s), coefficients from the highest power, in controllable canonical form
		struct Transfer : Dynamics
		{
			std::vector<double> a, b;			// D and N divided by the first coefficient of D, both of order + 1

			void update(Context& context, std::any& state, double dt) const override
			{
				const size_t order = a.empty() ? 0 : a.size() - 1;
				if (!state.has_value())
					state = std::vector<double>(order, 0.0);
				std::vector<double>& x = std::any_cast<std::vector<double>&>(state);		// x[0] is the highest derivative
				const double u = in.read(context);
				const int steps = std::max(1, int(std::ceil(dt / 0.001)));
				for (int s = 0; order > 0 && s < steps; s++)
				{
					double top = u;
					for (size_t i = 0; i < order; i++)
						top -= a[i + 1] * x[i];
					// semi-implicit: each integrator takes the new value of the one before
					for (size_t i = 0; i < order; i++)
					{
						const double derivative = i == 0 ? top : x[i - 1];
						x[i] += derivative * dt / steps;
					}
				}
				double y = b.empty() ? 0.0 : b[0] * u;
				for (size_t i = 0; i < order; i++)
					y += (b[i + 1] - a[i + 1] * b[0]) * x[i];
				publish(context, std::isfinite(y) ? y : 0.0);
			}
		};

		// Attack, decay, sustain and release of a gate, from 0 to 1, by straight lines
		struct Envelope : Dynamics
		{
			struct Memory
			{
				double level = 0.0, fall = 0.0;		// fall: speed of the release
				bool gate = false, attacking = false;
			};
			double attack = 0.1, decay = 0.2, sustain = 0.7, release = 0.5;

			void update(Context& context, std::any& state, double dt) const override
			{
				if (!state.has_value())
					state = Memory();
				Memory& m = std::any_cast<Memory&>(state);
				const bool gate = in.read(context) != 0.0;
				if (gate && !m.gate)
					m.attacking = true;
				if (!gate && m.gate)
					m.attacking = false, m.fall = m.level / std::max(release, 1e-6);
				m.gate = gate;
				if (!gate)
					m.level = std::max(0.0, m.level - m.fall * dt);
				else if (m.attacking)
				{
					m.level += dt / std::max(attack, 1e-6);
					if (m.level >= 1.0)
						m.level = 1.0, m.attacking = false;
				}
				else
					m.level = std::max(sustain, m.level - (1.0 - sustain) * dt / std::max(decay, 1e-6));
				publish(context, m.level);
			}
		};
	}

	std::unique_ptr<Widget> create_dynamics(const json::Value& w, const Source&)
	{
		if (w.str("kind") == "envelope")
		{
			auto envelope = std::make_unique<Envelope>();
			const auto& gate = w.get("inputs").items;
			if (!gate.empty())
				envelope->in = read_input(gate[0]);
			envelope->output = w.str("output");
			const std::vector<double> times = read_numbers(w.str("envelope"));
			if (times.size() == 4)
				envelope->attack = times[0], envelope->decay = times[1], envelope->sustain = std::clamp(times[2], 0.0, 1.0), envelope->release = times[3];
			return envelope;
		}
		auto block = std::make_unique<Transfer>();
		const auto& inputs = w.get("inputs").items;
		if (!inputs.empty())
			block->in = read_input(inputs[0]);
		block->output = w.str("output");
		// "numerator / denominator", at most of the fourth order and never more zeros than poles
		const std::string text = w.str("coefficients", "1 / 1 1");
		const size_t slash = text.find('/');
		std::vector<double> num = read_numbers(text.substr(0, slash));
		std::vector<double> den = slash == std::string::npos ? std::vector<double>() : read_numbers(text.substr(slash + 1));
		if (!den.empty() && den[0] != 0.0 && den.size() <= 5 && num.size() <= den.size())
		{
			num.insert(num.begin(), den.size() - num.size(), 0.0);
			const double lead = den[0];
			for (double& value : den)
				value /= lead;
			for (double& value : num)
				value /= lead;
			block->a = den, block->b = num;
		}
		return block;
	}
}
