// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Signal processing of one input: limits, slopes, averages, extremes, edges and delays

#include "core/widgets/block.h"
#include <algorithm>
#include <cmath>

namespace core
{
	namespace
	{
		constexpr double tolerance = 1e-9;		// of times summed step by step

		struct Saturation : Block
		{
			double min = 0.0, max = 100.0;
			double value(double a, double, double, Memory&, double) const override { return std::clamp(a, min, std::max(min, max)); }
		};

		// 0 while A stays within the width around 0, A brought closer by the width beyond
		struct DeadZone : Block
		{
			double width = 5.0;
			double value(double a, double, double, Memory&, double) const override
			{
				return std::fabs(a) <= width ? 0.0 : a - std::copysign(width, a);
			}
		};

		struct Ramp : Block
		{
			double rate = 10.0;					// units per second
			double value(double a, double, double, Memory& m, double dt) const override
			{
				return m.started ? m.out + std::clamp(a - m.out, -rate * dt, rate * dt) : a;
			}
		};

		struct Derivative : Block
		{
			double value(double a, double, double, Memory& m, double dt) const override
			{
				const double slope = m.started && dt > 0.0 ? (a - m.held) / dt : 0.0;
				m.held = a;
				return slope;
			}
		};

		// Mean of A over the last `period` seconds
		struct Average : Block
		{
			double period = 1.0;
			double value(double a, double, double, Memory& m, double) const override
			{
				m.history.push_back({ m.time, a });
				m.integral += a;
				while (m.history.front().first <= m.time - period + tolerance && m.history.size() > 1)
					m.integral -= m.history.front().second, m.history.pop_front();
				return m.integral / double(m.history.size());
			}
		};

		// Highest (op 0) or lowest (op 1) value of A since the start, or since R
		struct Extremum : Block
		{
			int op = 0;
			double value(double a, double r, double, Memory& m, double) const override
			{
				if (!m.started || r != 0.0)
					return a;
				return op == 1 ? std::min(m.out, a) : std::max(m.out, a);
			}
		};

		// 1 for one step when A rises (op 0), falls (op 1) or does either (op 2)
		struct Edge : Block
		{
			int op = 0;
			double value(double a, double, double, Memory& m, double) const override
			{
				const bool high = a != 0.0, rising = high && !m.last_high, falling = !high && m.last_high;
				return (op != 1 && rising) || (op != 0 && falling) ? 1.0 : 0.0;
			}
		};

		// A once it has stayed the same for `period` seconds
		struct Debounce : Block
		{
			double period = 0.05;
			double value(double a, double, double, Memory& m, double) const override
			{
				if (!m.started || a != m.held)
					m.held = a, m.since = m.time;
				return !m.started || m.time - m.since >= period - tolerance ? a : m.out;
			}
		};

		// A as it was `period` seconds ago; 0 until then
		struct Delay : Block
		{
			double period = 1.0;
			double value(double a, double, double, Memory& m, double) const override
			{
				m.history.push_back({ m.time, a });
				while (!m.history.empty() && m.history.front().first <= m.time - period + tolerance)
					m.held = m.history.front().second, m.history.pop_front();
				return m.held;
			}
		};

		double duration(const json::Value& w, double standard) { return std::clamp(w.num("period", standard), 1e-3, 3600.0); }
	}

	std::unique_ptr<Widget> create_signal(const json::Value& w, const Source&)
	{
		const std::string kind = w.str("kind");
		const int op = (int)w.num("op");
		if (kind == "saturation")
		{
			auto block = std::make_unique<Saturation>();
			block->min = w.num("min", 0.0), block->max = w.num("max", 100.0);
			return connect(std::move(block), w);
		}
		if (kind == "dead_zone")
		{
			auto block = std::make_unique<DeadZone>();
			block->width = std::max(w.num("threshold", 5.0), 0.0);
			return connect(std::move(block), w);
		}
		if (kind == "ramp")
		{
			auto block = std::make_unique<Ramp>();
			block->rate = std::fabs(w.num("gain", 10.0));
			return connect(std::move(block), w);
		}
		if (kind == "average")
		{
			auto block = std::make_unique<Average>();
			block->period = duration(w, 1.0);
			return connect(std::move(block), w);
		}
		if (kind == "extremum")
		{
			auto block = std::make_unique<Extremum>();
			block->op = op;
			return connect(std::move(block), w);
		}
		if (kind == "edge")
		{
			auto block = std::make_unique<Edge>();
			block->op = op;
			return connect(std::move(block), w);
		}
		if (kind == "debounce")
		{
			auto block = std::make_unique<Debounce>();
			block->period = duration(w, 0.05);
			return connect(std::move(block), w);
		}
		if (kind == "delay")
		{
			auto block = std::make_unique<Delay>();
			block->period = duration(w, 1.0);
			return connect(std::move(block), w);
		}
		return connect(std::make_unique<Derivative>(), w);
	}
}
