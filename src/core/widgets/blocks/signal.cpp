// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Signal processing of one input: limits, slopes, averages, extremes, edges, delays, sampling,
// selection and tables

#include "core/widgets/block.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <random>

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

		// Highest (op 0), lowest (op 1) value of A over the last `period` seconds, or the gap between them (op 2)
		struct Window : Block
		{
			int op = 0;
			double period = 1.0;
			double value(double a, double, double, Memory& m, double) const override
			{
				m.history.push_back({ m.time, a });
				while (m.history.front().first <= m.time - period + tolerance && m.history.size() > 1)
					m.history.pop_front();
				double low = a, high = a;
				for (const auto& [time, sample] : m.history)
					low = std::min(low, sample), high = std::max(high, sample);
				return op == 1 ? low : op == 2 ? high - low : high;
			}
		};

		// A with a random noise added, drawn at each step: uniform within the amplitude (op 0), or gaussian
		// with the amplitude as standard deviation (op 1)
		struct Noise : Block
		{
			int op = 0;
			double amplitude = 5.0;
			double value(double a, double, double, Memory& m, double) const override
			{
				if (amplitude <= 0.0)
					return a;
				if (op == 1)
					return a + std::normal_distribution<double>(0.0, amplitude)(m.random);
				return a + std::uniform_real_distribution<double>(-amplitude, amplitude)(m.random);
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

		// Root mean square of A over the last `period` seconds
		struct Rms : Block
		{
			double period = 1.0;
			double value(double a, double, double, Memory& m, double) const override
			{
				m.history.push_back({ m.time, a * a });
				m.integral += a * a;
				while (m.history.front().first <= m.time - period + tolerance && m.history.size() > 1)
					m.integral -= m.history.front().second, m.history.pop_front();
				return std::sqrt(std::max(m.integral, 0.0) / double(m.history.size()));
			}
		};

		// A as it was when T last rose; 0 until then
		struct SampleHold : Block
		{
			double value(double a, double t, double, Memory& m, double) const override
			{
				if (t != 0.0 && m.error == 0.0)
					m.held = a;
				m.error = t != 0.0;
				return m.held;
			}
		};

		// A while S is 0, B otherwise
		struct Multiplexer : Block
		{
			double value(double a, double b, double s, Memory&, double) const override { return s != 0.0 ? b : a; }
		};

		// Straight lines between points (x, y); the first and last y beyond them
		struct Interpolation : Block
		{
			std::vector<std::pair<double, double>> points;	// by x
			double value(double a, double, double, Memory&, double) const override
			{
				if (points.empty())
					return a;
				const auto next = std::lower_bound(points.begin(), points.end(), a, [](const auto& p, double x) { return p.first < x; });
				if (next == points.begin())
					return points.front().second;
				if (next == points.end())
					return points.back().second;
				const auto last = next - 1;
				return last->second + (next->second - last->second) * (a - last->first) / (next->first - last->first);
			}
		};

		// An array of numbers: the last samples of A, one every `period` seconds, or A, B and C side by side
		struct Collect : Block
		{
			bool pack = false;
			double period = 0.1;
			size_t length = 100;
			struct Kept
			{
				std::vector<double> items;
				double wait = 0.0;
			};
			double value(double, double, double, Memory&, double) const override { return 0.0; }	// update is its own
			void update(Context& context, std::any& state, double dt) const override
			{
				if (!state.has_value())
					state = Kept{ {}, period };
				Kept& kept = std::any_cast<Kept&>(state);
				if (pack)
					kept.items = { in[0].read(context), in[1].read(context), in[2].read(context) };
				else if ((kept.wait += dt) >= period - tolerance)
				{
					kept.wait = 0.0;
					kept.items.push_back(in[0].read(context));
					if (kept.items.size() > length)
						kept.items.erase(kept.items.begin());
				}
				if (!output.empty())
					context.write({ output, kept.items });
				context.write({ probe, (double)kept.items.size() });
			}
			void idle(Context& context, std::any& state) const override
			{
				state.reset();
				if (!output.empty())
					context.write({ output, std::vector<double>() });
				context.write({ probe, 0.0 });
			}
		};

		// One number out of the array A: the item B (from 0), its size, sum, mean, minimum or maximum
		// A in another unit, or rounded to a multiple of `step`
		struct Convert : Block
		{
			int op = 0;
			double step = 1.0;
			double value(double a, double, double, Memory&, double) const override
			{
				constexpr double pi = 3.14159265358979323846, psi = 14.503773773;
				switch (op)
				{
				case 0: return a * 9.0 / 5.0 + 32.0;			// C to F
				case 1: return (a - 32.0) * 5.0 / 9.0;			// F to C
				case 2: return a + 273.15;						// C to K
				case 3: return a - 273.15;						// K to C
				case 4: return a * pi / 180.0;					// degrees to radians
				case 5: return a * 180.0 / pi;
				case 6: return a * 3.6;							// m/s to km/h
				case 7: return a / 3.6;
				case 8: return a * psi;							// bar to psi
				case 9: return a / psi;
				case 10: return a > 0.0 ? 20.0 * std::log10(a) : -120.0;	// ratio to dB
				case 11: return std::pow(10.0, a / 20.0);
				default: return step > 0.0 ? std::round(a / step) * step : a;
				}
			}
		};

		// What is known of the channel A: its quality (op 0: 0 valid, 1 old, its last write is older than `period`
		// seconds, 2 absent, 3 simulated, its value is forced), the age of its last write (op 1) or its time (op 2)
		struct Quality : Block
		{
			int op = 0;
			double period = 5.0;
			double value(double, double, double, Memory&, double) const override { return 0.0; }	// update is its own
			void update(Context& context, std::any&, double) const override
			{
				double time = 0.0;
				bool held = false;
				const double age = context.age(in[0].channel, time, held);
				const bool absent = std::holds_alternative<std::monostate>(context.read(in[0].channel));
				const double out = op == 1 ? std::max(age, 0.0) : op == 2 ? time : held ? 3.0 : absent ? 2.0 : age > period ? 1.0 : 0.0;
				if (!output.empty())
					context.write({ output, out });
				context.write({ probe, out });
			}
		};

		struct Reduce : Block
		{
			int op = 0;
			double value(double, double, double, Memory&, double) const override { return 0.0; }	// update is its own
			void update(Context& context, std::any&, double) const override
			{
				std::vector<double> numbers;
				const std::vector<double>* items = numbers_of(context.read(in[0].channel), numbers) ? &numbers : nullptr;
				double out = 0.0;
				if (items && !items->empty())
				{
					const double index = std::floor(in[1].read(context));
					if (op == 0)
						out = index >= 0.0 && index < (double)items->size() ? (*items)[(size_t)index] : 0.0;
					else if (op == 1)
						out = (double)items->size();
					else if (op == 4)
						out = *std::min_element(items->begin(), items->end());
					else if (op == 5)
						out = *std::max_element(items->begin(), items->end());
					else
					{
						for (const double item : *items)
							out += item;
						if (op == 3)
							out /= (double)items->size();
					}
				}
				if (!std::isfinite(out))
					out = 0.0;
				if (!output.empty())
					context.write({ output, out });
				context.write({ probe, out });
			}
		};

		// The numbers of a text such as "0:0, 50:80, 100:100", two by two
		std::vector<std::pair<double, double>> table(const std::string& text)
		{
			std::vector<double> numbers;
			for (const char* at = text.c_str(); *at;)
			{
				char* end = nullptr;
				const double number = std::strtod(at, &end);
				if (end == at)
					++at;
				else
					numbers.push_back(number), at = end;
			}
			std::vector<std::pair<double, double>> points;
			for (size_t i = 0; i + 1 < numbers.size(); i += 2)
				points.emplace_back(numbers[i], numbers[i + 1]);
			std::stable_sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
			return points;
		}

		double duration(const json::Value& w, double standard) { return std::clamp(w.num("period", standard), 1e-3, 3600.0); }
	}

	std::unique_ptr<Widget> create_signal(const json::Value& w, const Source&)
	{
		const std::string kind = w.str("kind");
		const int op = (int)w.num("op");
		if (kind == "collect")
		{
			auto block = std::make_unique<Collect>();
			block->pack = op == 1;
			block->period = duration(w, 0.1);
			block->length = (size_t)std::clamp(w.num("max", 100.0), 1.0, 1024.0);
			return connect(std::move(block), w);
		}
		if (kind == "convert")
		{
			auto block = std::make_unique<Convert>();
			block->op = std::clamp(op, 0, 12);
			block->step = w.num("gain", 1.0);
			return connect(std::move(block), w);
		}
		if (kind == "quality")
		{
			auto block = std::make_unique<Quality>();
			block->op = std::clamp(op, 0, 2);
			block->period = duration(w, 5.0);
			return connect(std::move(block), w);
		}
		if (kind == "array")
		{
			auto block = std::make_unique<Reduce>();
			block->op = std::clamp(op, 0, 5);
			return connect(std::move(block), w);
		}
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
		if (kind == "rms")
		{
			auto block = std::make_unique<Rms>();
			block->period = duration(w, 1.0);
			return connect(std::move(block), w);
		}
		if (kind == "window")
		{
			auto block = std::make_unique<Window>();
			block->op = op;
			block->period = duration(w, 1.0);
			return connect(std::move(block), w);
		}
		if (kind == "noise")
		{
			auto block = std::make_unique<Noise>();
			block->op = op;
			block->amplitude = std::fabs(w.num("amplitude", 5.0));
			return connect(std::move(block), w);
		}
		if (kind == "sample_hold")
			return connect(std::make_unique<SampleHold>(), w);
		if (kind == "multiplexer")
			return connect(std::make_unique<Multiplexer>(), w);
		if (kind == "interpolation")
		{
			auto block = std::make_unique<Interpolation>();
			block->points = table(w.str("points"));
			return connect(std::move(block), w);
		}
		return connect(std::make_unique<Derivative>(), w);
	}
}
