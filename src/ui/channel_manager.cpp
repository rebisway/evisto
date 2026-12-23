// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks of calculation: at each frame each block reads its inputs and writes its output channel. The outputs go to the
// fields (texts, instruments, conditions) and, while a script runs, to ui.shared, where the scripts read them. They are
// never saved: a block starts again from its first value when the presentation is opened.

#include "ui/channel_manager.h"
#include "model/presentation.h"
#include "imgui.h"
#include <map>
#include <cstdlib>
#include "script/pyscript.h"
#include "model/formula.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <functional>
#include <set>

namespace ui
{
	namespace
	{
		constexpr double pi = 3.14159265358979;

		class PythonBridge : public engine::ScriptBridge
		{
			bool values(std::string& data, std::string& shared) override { return pyscript::values(data, shared); }
			bool set_values(const std::string& json, bool saved) override { return pyscript::set_values(json, saved); }
			void set_shared(const std::string& json) override { pyscript::set_shared(json); }
			void registered_channels(const void* owner, const std::string& code, std::vector<std::string>& names) override
			{
				const auto& channels = pyscript::registered_channels(owner, code);
				names.insert(names.end(), channels.inputs.begin(), channels.inputs.end());
				names.insert(names.end(), channels.outputs.begin(), channels.outputs.end());
			}
		};
		PythonBridge python_bridge;
	}

	struct ChannelManager::Simulation
	{
		struct BlockState
		{
			double out = 0.0, since = 0.0, integral = 0.0, error = 0.0, step = 0.0, held = 0.0;
			double speed = 0.0;							// pendulum, spring: the derivative of `out`
			int flip_op = -1;
			bool initial_q = false;
			bool last_high = false, started = false, running = false;	// running: a stopwatch started by a press
		};
		std::map<const void*, BlockState> _block_state;
		struct GearState { double angle = 0.0; int frame = -1; };
		std::map<const void*, GearState> _gear_state;
	};

	ChannelManager::ChannelManager() : engine::Channels(python_bridge), _simulation(std::make_unique<Simulation>()) {}
	ChannelManager::~ChannelManager() = default;

	void ChannelManager::reset()
	{
		engine::Channels::reset();
		_simulation->_block_state.clear();
		_simulation->_gear_state.clear();
	}

	void ChannelManager::update_blocks(const model::Presentation& presentation)
	{
		using Kind = model::BlockWidget::Kind;
		const double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);	// a long frame does not make a jump
		const double now = ImGui::GetTime();
		static std::mt19937 random(12345);
		std::set<const void*> seen;

		for (const auto& slide : presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() == model::WidgetType::TruthTable)
				{
					auto& table = static_cast<model::TruthTableWidget&>(*widget);
					int row = 0;
					for (const auto& name : table.inputs)
					{
						double value = 0.0;
						number(name, value);
						row = (row << 1) | (value != 0.0);
					}
					table.active_row = active(table) ? row : -1;
					const int bits = table.active_row >= 0 ? table.result(row) : 0;
					for (int i = 0; i < (int)table.outputs.size(); i++)
						if (!table.outputs[i].empty()) set_live(table.outputs[i], double((bits >> i) & 1));
					continue;
				}
				if (widget->type() != model::WidgetType::Block)
					continue;
				const auto& b = static_cast<const model::BlockWidget&>(*widget);
				if (b.sequential()) continue;
				seen.insert(&b);
				Simulation::BlockState& s = _simulation->_block_state[&b];
				if (s.flip_op >= 0) s = Simulation::BlockState();
				if (!active(b))
				{
					s = Simulation::BlockState();
					if (!b.output.empty()) set_live(b.output, 0.0);
					continue;
				}
				auto in = [&](int i) {
					double v = b.inputs[i].value;
					if (!b.inputs[i].channel.empty())
						number(b.inputs[i].channel, v);
					return v;
				};
				const double a = b.input_count() > 0 ? in(0) : 0.0, c = b.input_count() > 1 ? in(1) : 0.0;
				const bool high = a != 0.0, rising = high && !s.last_high;
				double out = s.out;
				switch (b.kind)
				{
				case Kind::Generator:
				{
					// sine, square, triangle, saw, random (a new value each period)
					const double phase = std::fmod(now / b.period, 1.0);
					double wave = 0.0;
					switch (b.op)
					{
					case 1: wave = phase < 0.5 ? 1.0 : -1.0; break;
					case 2: wave = phase < 0.5 ? phase * 4.0 - 1.0 : 3.0 - phase * 4.0; break;
					case 3: wave = phase * 2.0 - 1.0; break;
					case 4:
						if (!s.started || std::floor(now / b.period) != s.step)
							s.step = std::floor(now / b.period), s.held = std::uniform_real_distribution<double>(-1.0, 1.0)(random);
						wave = s.held;
						break;
					default: wave = std::sin(phase * 2.0 * pi); break;
					}
					out = b.offset + b.amplitude * wave;
					break;
				}
				case Kind::Compare:
					// on above threshold + hysteresis / 2, off below threshold - hysteresis / 2
					if (a > b.threshold + b.hysteresis * 0.5)
						out = 1.0;
					else if (a < b.threshold - b.hysteresis * 0.5)
						out = 0.0;
					break;
				case Kind::Logic:
				{
					const bool x = high, y = c != 0.0;
					out = model::logic_value(b.op, x, y) ? 1.0 : 0.0;
					break;
				}
				case Kind::Relay:
					out = ((c != 0.0) != (b.op == 1)) ? a : 0.0;
					break;
				case Kind::Math:
					switch (b.op)
					{
					case 1: out = a - c; break;
					case 2: out = a * c; break;
					case 3: out = c != 0.0 ? a / c : 0.0; break;
					case 4: out = std::min(a, c); break;
					case 5: out = std::max(a, c); break;
					case 6: out = std::fabs(a); break;
					default: out = a + c; break;
					}
					break;
				case Kind::Timer:
					switch (b.op)
					{
					case 1:												// pulse: 1 for the duration after A rises
						if (rising)
							s.since = now;
						out = s.started && now - s.since < b.period && s.since > 0.0 ? 1.0 : 0.0;
						break;
					case 2:												// blinker while A is on
						out = high && std::fmod(now / b.period, 1.0) < 0.5 ? 1.0 : 0.0;
						break;
					default:											// on delay: 1 once A has been on for the duration
						if (rising || !s.started)
							s.since = now;
						out = high && now - s.since >= b.period ? 1.0 : 0.0;
						break;
					}
					break;
				case Kind::Smooth:
					out = s.started ? s.out + (a - s.out) * std::min(1.0, dt / b.period) : a;
					break;
				case Kind::Integrator:
					out = c != 0.0 ? 0.0 : std::clamp(s.out + a * b.gain * dt, std::min(b.min, b.max), std::max(b.min, b.max));
					break;
				case Kind::Counter:
					out = c != 0.0 ? 0.0 : s.out + (rising && s.started ? 1.0 : 0.0);
					break;
				case Kind::Pid:
				{
					// the integral stops growing while the output is at a limit (anti-windup)
					const double error = a - c;
					const double derivative = s.started && dt > 0.0 ? (error - s.error) / dt : 0.0;
					const double lo = std::min(b.min, b.max), hi = std::max(b.min, b.max);
					const double integral = s.integral + error * dt;
					const double raw = b.kp * error + b.ki * integral + b.kd * derivative;
					out = std::clamp(raw, lo, hi);
					if (raw == out)
						s.integral = integral;
					s.error = error;
					break;
				}
				case Kind::Formula:
				{
					// a text that cannot be read keeps the last value
					const double third = in(2);
					double v = 0.0;
					if (model::formula::evaluate(b.formula, { { "a", a }, { "b", c }, { "c", third }, { "t", now }, { "dt", dt }, { "out", s.out } }, v))
						out = v;
					break;
				}
				case Kind::Pendulum:
				{
					// theta'' = -g/L sin(theta) - D theta', in small steps for a steady swing
					const double length = std::max(a, 0.01), damping = std::max(c, 0.0);
					const bool release = in(2) != 0.0 && !s.running;
					s.running = in(2) != 0.0;
					double theta = s.started && !release ? s.out * pi / 180.0 : b.amplitude * pi / 180.0;
					if (!s.started || release)
						s.speed = 0.0;
					for (int k = 0; k < 8; k++)
					{
						const double h = dt / 8.0;
						s.speed += (-9.81 / length * std::sin(theta) - damping * s.speed) * h;
						theta += s.speed * h;
					}
					out = std::remainder(theta * 180.0 / pi, 360.0);
					break;
				}
				case Kind::Spring:
				{
					// M x'' = -K x - D x', the position from its rest
					const double k = std::max(a, 0.0), mass = std::max(c, 0.001), damping = std::max(in(2), 0.0);
					double x = s.started ? s.out : b.amplitude;
					if (!s.started)
						s.speed = 0.0;
					for (int n = 0; n < 8; n++)
					{
						const double h = dt / 8.0;
						s.speed += (-k * x - damping * s.speed) / mass * h;
						x += s.speed * h;
					}
					out = x;
					break;
				}
				case Kind::FlipFlop:
				case Kind::ShiftRegister:
				case Kind::BinaryCounter: break; // evaluated together below
				case Kind::Stopwatch:
					// counts while A is on, or from a press on A to the next one; R brings it back to 0
					if (b.op == 1 && rising && s.started)
						s.running = !s.running;
					out = c != 0.0 ? 0.0 : s.out + ((b.op == 1 ? s.running : high) ? dt : 0.0);
					break;
				}
				if (!std::isfinite(out))
					out = 0.0;
				s.out = out;
				s.last_high = high;
				s.started = true;
				if (!b.output.empty())
					set_live(b.output, out);
			}
		// Sample every sequential component before publishing any of their outputs. A common clock thus advances
		// a synchronous circuit by exactly one state, regardless of the ordering of its widgets.
		struct ClockOutput { const model::BlockWidget* block; bool enabled; unsigned value; };
		std::vector<ClockOutput> clock_outputs;
		for (const auto& slide : presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() != model::WidgetType::Block) continue;
				const auto& b = static_cast<const model::BlockWidget&>(*widget);
				if (!b.sequential()) continue;
				seen.insert(&b);
				Simulation::BlockState& s = _simulation->_block_state[&b];
				const bool enabled = active(b);
				if (!enabled)
				{
					s = Simulation::BlockState();
					clock_outputs.push_back({ &b, false, 0 });
					continue;
				}
				auto high = [&](int i) {
					double value = b.inputs[i].value;
					if (!b.inputs[i].channel.empty()) number(b.inputs[i].channel, value);
					return value != 0.0;
				};
				const bool clock = b.clock_input() >= 0 && high(b.clock_input());
				const int operation = b.bit_register() ? (b.kind == Kind::ShiftRegister ? 4 : 5) : b.op;
				if (!s.started || s.flip_op != operation || s.initial_q != b.initial_q)
				{
					s = Simulation::BlockState();
					s.out = !b.bit_register() && b.initial_q;
					s.initial_q = b.initial_q;
					s.flip_op = operation;
					s.last_high = clock;
					s.started = true;
				}
				if (b.bit_register())
				{
					const unsigned mask = (1u << b.bit_outputs.size()) - 1u;
					unsigned value = (unsigned)s.out & mask;
					if (high(2)) value = 0;
					else if (clock && !s.last_high)
					{
						if (b.kind == Kind::ShiftRegister) value = ((value << 1) | (high(0) ? 1u : 0u)) & mask;
						else if (high(0)) value = (value + 1u) & mask;
					}
					s.out = value;
					s.last_high = clock;
					clock_outputs.push_back({ &b, true, value });
					continue;
				}
				bool q = s.out != 0.0;
				if (high(b.input_count() - 1)) q = false; // asynchronous, reset has priority
				else if (b.op == 0)
					q = high(0) || q;
				else if (clock && !s.last_high)
				{
					if (b.op == 1) q = high(0);
					else if (b.op == 2) q = (high(0) && !q) || (!high(1) && q);
					else if (high(0)) q = !q;
				}
				s.out = q;
				s.last_high = clock;
				clock_outputs.push_back({ &b, true, q ? 1u : 0u });
			}
		for (const auto& state : clock_outputs)
		{
			const auto& b = *state.block;
			if (!b.output.empty()) set_live(b.output, state.value);
			if (b.bit_register())
			{
				for (int i = 0; i < (int)b.bit_outputs.size(); i++)
					if (!b.bit_outputs[i].empty()) set_live(b.bit_outputs[i], (state.value >> i) & 1u);
			}
			else if (!b.output_not.empty()) set_live(b.output_not, state.enabled && !state.value ? 1.0 : 0.0);
		}
		// the blocks removed leave their state
		for (auto it = _simulation->_block_state.begin(); it != _simulation->_block_state.end();)
			it = seen.count(it->first) ? std::next(it) : _simulation->_block_state.erase(it);
	}

	double ChannelManager::block_output(const model::BlockWidget& b) const
	{
		const auto it = _simulation->_block_state.find(&b);
		return it == _simulation->_block_state.end() ? 0.0 : it->second.out;
	}
}

namespace ui
{
	// The gears: one that turns by itself moves by its speed; one that meshes takes the angle of the other one, the other
	// way and at the ratio of their teeth, so that its teeth fall between those of the other one
	void ChannelManager::update_gears(const model::Presentation& presentation)
	{
		const double dt = std::clamp((double)ImGui::GetIO().DeltaTime, 0.0, 0.1);
		std::set<const void*> seen;
		for (const auto& slide : presentation.slides)
		{
			const auto& widgets = slide.widgets;
			// the angle of a gear, after the one it meshes with (depth: a loop of gears stops)
			std::function<double(const model::GearWidget&, int)> angle = [&](const model::GearWidget& g, int depth) -> double {
				Simulation::GearState& s = _simulation->_gear_state[&g];
				if (s.frame == ImGui::GetFrameCount())
					return s.angle;
				s.frame = ImGui::GetFrameCount();
				if (!active(g))
					return s.angle;
				const model::GearWidget* driver = nullptr;
				for (const auto& w : widgets)
					if (!g.mesh.empty() && w.get() != &g && w->type() == model::WidgetType::Gear && static_cast<const model::GearWidget&>(*w).output == g.mesh)
						driver = static_cast<const model::GearWidget*>(w.get());
				if (driver && depth < 32)
				{
					const double pi = 3.14159265358979;
					const double a1 = angle(*driver, depth + 1);
					const double dx = (g.frame.x + g.frame.w * 0.5) - (driver->frame.x + driver->frame.w * 0.5);
					const double dy = (g.frame.y + g.frame.h * 0.5) - (driver->frame.y + driver->frame.h * 0.5);
					const double theta = std::atan2(dy, dx);
					const double z1 = driver->teeth, z2 = g.teeth;
					// a tooth of the driver on the line of the centres faces a gap of this gear
					s.angle = theta + pi - pi / z2 - z1 / z2 * (a1 - theta);
				}
				else
				{
					double rpm = g.speed;
					if (!g.channel.empty())
						number(g.channel, rpm);
					s.angle = std::remainder(s.angle + rpm / 60.0 * 2.0 * 3.14159265358979 * dt, 2.0 * 3.14159265358979 * 1000.0);
				}
				return s.angle;
			};
			for (const auto& w : widgets)
				if (w->type() == model::WidgetType::Gear)
				{
					const auto& g = static_cast<const model::GearWidget&>(*w);
					seen.insert(&g);
					const double a = angle(g, 0);
					if (!g.output.empty())
						set_live(g.output, std::remainder(a * 180.0 / 3.14159265358979, 360.0));
				}
		}
		for (auto it = _simulation->_gear_state.begin(); it != _simulation->_gear_state.end();)
			it = seen.count(it->first) ? std::next(it) : _simulation->_gear_state.erase(it);
	}

	double ChannelManager::gear_angle(const model::GearWidget& g) const
	{
		const auto it = _simulation->_gear_state.find(&g);
		return it == _simulation->_gear_state.end() ? 0.0 : it->second.angle;
	}
}
