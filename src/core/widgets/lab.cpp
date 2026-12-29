// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/lab.h"
#include "core/midi_file.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>

namespace core
{
	namespace
	{
		constexpr double pi = 3.14159265358979323846;

		// "key=value" words of the parameters of a block
		std::map<std::string, std::string> read_keys(const std::string& text)
		{
			std::map<std::string, std::string> keys;
			std::istringstream words(text);
			for (std::string word; words >> word;)
			{
				const size_t equals = word.find('=');
				if (equals != std::string::npos)
					keys[word.substr(0, equals)] = word.substr(equals + 1);
			}
			return keys;
		}

		struct Lab : Widget
		{
			std::vector<Input> in;
			std::vector<std::string> out;		// one channel per output
			std::map<std::string, std::string> keys;
			std::string text;

			bool continuous() const override { return true; }
			std::vector<std::string> inputs() const override
			{
				std::vector<std::string> names;
				for (const Input& input : in)
					names.push_back(input.channel);
				return names;
			}
			std::vector<std::string> outputs() const override { return out; }

			double number(const char* key, double fallback) const
			{
				const auto it = keys.find(key);
				return it == keys.end() ? fallback : std::strtod(it->second.c_str(), nullptr);
			}
			std::string word(const char* key, const char* fallback) const
			{
				const auto it = keys.find(key);
				return it == keys.end() ? fallback : it->second;
			}
			bool follows(size_t i) const { return i < in.size() && !in[i].channel.empty(); }
			double read(const Context& context, size_t i) const
			{
				const double v = i < in.size() ? in[i].read(context) : 0.0;
				return std::isfinite(v) ? v : 0.0;
			}
			// The probe shows the first output
			void publish(Context& context, size_t i, const Value& value) const
			{
				if (i < out.size() && !out[i].empty())
					context.write({ out[i], value });
				if (i == 0)
					context.write({ probe, value });
			}
			void idle(Context& context, std::any& state) const override
			{
				state.reset();
				for (size_t i = 0; i < out.size(); i++)
					publish(context, i, 0.0);
			}
			template<class T> static T& memory_of(std::any& state)
			{
				if (!state.has_value())
					state = T();
				return std::any_cast<T&>(state);
			}
		};

		// ---- Electric circuit: modified nodal analysis, backward Euler ----

		struct Element
		{
			char type = 'R';					// R, C, L, V, I, D (diode), S (switch)
			int a = 0, b = 0, source = -1;		// nodes; input giving the value, or the control of a switch
			double value = 0.0, frequency = 0.0;	// frequency: a sine of amplitude `value`
		};

		double quantity(const std::string& word)
		{
			char* end = nullptr;
			double value = std::strtod(word.c_str(), &end);
			switch (end ? *end : 0)
			{
			case 'p': value *= 1e-12; break;
			case 'n': value *= 1e-9; break;
			case 'u': value *= 1e-6; break;
			case 'm': value *= 1e-3; break;
			case 'k': value *= 1e3; break;
			case 'M': value *= 1e6; break;
			}
			return value;
		}

		struct Circuit : Lab
		{
			static constexpr int max_node = 31;
			std::vector<Element> elements;
			int nodes = 0;

			// "R1 1 2 1k; V1 1 0 A; V2 3 0 sin 2 5": name, two nodes, then a value, an input (A, B, C, S) or a sine
			void parse()
			{
				std::string line;
				std::istringstream lines(text);
				while (std::getline(lines, line, ';'))
				{
					std::istringstream words(line);
					std::string name, value;
					Element e;
					if (!(words >> name >> e.a >> e.b) || e.a < 0 || e.b < 0 || e.a > max_node || e.b > max_node)
						continue;
					e.type = (char)std::toupper((unsigned char)name[0]);
					words >> value;
					if (value == "sin")
					{
						std::string amplitude;
						words >> e.frequency >> amplitude;
						e.value = quantity(amplitude);
					}
					else if (value.size() == 1 && value[0] >= 'A' && value[0] <= 'C')
						e.source = value[0] - 'A';
					else if (value == "S")
						e.source = 3;
					else
						e.value = quantity(value);
					nodes = std::max({ nodes, e.a, e.b });
					elements.push_back(e);
				}
			}

			struct Memory
			{
				std::vector<double> x, state;	// solution; capacitor voltage or inductor current of each element
				double time = 0.0;
			};

			static bool solve(std::vector<double>& m, std::vector<double>& rhs, int n)
			{
				for (int col = 0; col < n; col++)
				{
					int best = col;
					for (int row = col + 1; row < n; row++)
						if (std::fabs(m[row * n + col]) > std::fabs(m[best * n + col]))
							best = row;
					if (std::fabs(m[best * n + col]) < 1e-15)
						return false;
					if (best != col)
					{
						for (int k = 0; k < n; k++)
							std::swap(m[col * n + k], m[best * n + k]);
						std::swap(rhs[col], rhs[best]);
					}
					for (int row = col + 1; row < n; row++)
					{
						const double f = m[row * n + col] / m[col * n + col];
						for (int k = col; f != 0.0 && k < n; k++)
							m[row * n + k] -= f * m[col * n + k];
						rhs[row] -= f * rhs[col];
					}
				}
				for (int row = n - 1; row >= 0; row--)
				{
					for (int k = row + 1; k < n; k++)
						rhs[row] -= m[row * n + k] * rhs[k];
					rhs[row] /= m[row * n + row];
				}
				return true;
			}

			void step(Memory& mem, const double* sources, double h) const
			{
				int branches = 0;
				for (const Element& e : elements)
					branches += e.type == 'V' || e.type == 'L';
				const int n = nodes + branches;
				std::vector<double> x = mem.x;
				x.resize(n, 0.0);
				bool diodes = false;
				for (const Element& e : elements)
					diodes |= e.type == 'D';
				mem.time += h;
				for (int iteration = 0; iteration < (diodes ? 60 : 1); iteration++)
				{
					std::vector<double> m((size_t)n * n, 0.0), rhs(n, 0.0);
					auto at = [&](int row, int col, double v) { if (row >= 0 && col >= 0) m[(size_t)row * n + col] += v; };
					auto into = [&](int row, double v) { if (row >= 0) rhs[row] += v; };
					auto conductance = [&](int a, int b, double g) { at(a, a, g); at(b, b, g); at(a, b, -g); at(b, a, -g); };
					for (int i = 0; i < nodes; i++)
						at(i, i, 1e-9);			// a floating node keeps a defined voltage
					int branch = nodes;
					for (size_t i = 0; i < elements.size(); i++)
					{
						const Element& e = elements[i];
						const int a = e.a - 1, b = e.b - 1;
						double value = e.source >= 0 ? sources[e.source] : e.value;
						if (e.frequency > 0.0)
							value = e.value * std::sin(2.0 * pi * e.frequency * mem.time);
						if (e.type == 'R')
							conductance(a, b, 1.0 / std::max(std::fabs(value), 1e-6));
						else if (e.type == 'S')
							conductance(a, b, sources[e.source >= 0 ? e.source : 3] != 0.0 ? 1e3 : 1e-9);
						else if (e.type == 'C')
						{
							const double g = value / h;
							conductance(a, b, g);
							into(a, g * mem.state[i]), into(b, -g * mem.state[i]);
						}
						else if (e.type == 'I')
							into(a, -value), into(b, value);		// from a to b through the source
						else if (e.type == 'D')
						{
							const double va = a >= 0 ? x[a] : 0.0, vb = b >= 0 ? x[b] : 0.0;
							const double v = std::min(va - vb, 0.8), is = 1e-12, vt = 0.02585;
							const double current = is * (std::exp(v / vt) - 1.0), g = is / vt * std::exp(v / vt) + 1e-9;
							conductance(a, b, g);
							into(a, -(current - g * v)), into(b, current - g * v);
						}
						else if (e.type == 'V' || e.type == 'L')
						{
							at(a, branch, 1.0), at(b, branch, -1.0), at(branch, a, 1.0), at(branch, b, -1.0);
							if (e.type == 'V')
								into(branch, value);
							else
								at(branch, branch, -value / h), into(branch, -value / h * mem.state[i]);
							branch++;
						}
					}
					if (!solve(m, rhs, n))
						return;
					double change = 0.0;
					for (int i = 0; i < nodes; i++)
					{
						// a diode is approached by small moves, or its exponential overflows
						const double move = diodes ? std::clamp(rhs[i] - x[i], -0.3, 0.3) : rhs[i] - x[i];
						x[i] += move, change = std::max(change, std::fabs(move));
					}
					for (int i = nodes; i < n; i++)
						x[i] = rhs[i];
					if (change < 1e-6)
						break;
				}
				mem.x = x;
				int branch = nodes;
				for (size_t i = 0; i < elements.size(); i++)
				{
					const Element& e = elements[i];
					if (e.type == 'C')
						mem.state[i] = (e.a ? x[e.a - 1] : 0.0) - (e.b ? x[e.b - 1] : 0.0);
					if (e.type == 'L')
						mem.state[i] = x[branch];
					branch += e.type == 'V' || e.type == 'L';
				}
			}

			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& mem = memory_of<Memory>(state);
				mem.state.resize(elements.size(), 0.0);
				const double sources[4] = { read(context, 0), read(context, 1), read(context, 2), read(context, 3) };
				const int steps = std::clamp(int(std::ceil(dt / 0.001)), 1, 100);
				for (int i = 0; i < steps; i++)
					step(mem, sources, std::max(dt / steps, 1e-6));
				for (size_t i = 0; i < out.size(); i++)
					publish(context, i, (int)i < nodes && i < mem.x.size() ? mem.x[i] : 0.0);
			}
		};

		// ---- Direct current motor ----

		struct Motor : Lab
		{
			struct Memory { double current = 0.0, speed = 0.0, angle = 0.0; };
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& m = memory_of<Memory>(state);
				const double r = number("R", 1.0), l = std::max(number("L", 0.01), 1e-6), k = number("k", 0.05), j = std::max(number("J", 0.001), 1e-9), f = number("f", 0.0001);
				const double voltage = read(context, 0), load = read(context, 1);
				const int steps = std::clamp(int(std::ceil(dt / 0.0002)), 1, 1000);
				const double h = dt / steps;
				for (int i = 0; i < steps; i++)
				{
					m.current = (m.current + h / l * (voltage - k * m.speed)) / (1.0 + h * r / l);
					// the load opposes the motion, and alone cannot turn a motor at rest
					double torque = k * m.current - f * m.speed;
					torque -= m.speed > 1e-6 ? load : m.speed < -1e-6 ? -load : std::clamp(torque, -load, load);
					m.speed += h * torque / j;
					m.angle += h * m.speed * 180.0 / pi;
				}
				publish(context, 0, m.speed);
				publish(context, 1, m.current);
				publish(context, 2, std::fmod(m.angle, 360.0));
			}
		};

		// ---- Sensor: delay, range, noise and quantization ----

		struct Sensor : Lab
		{
			struct Memory
			{
				std::vector<std::pair<double, double>> past;
				double time = 0.0;
				unsigned seed = 12345;
			};
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& m = memory_of<Memory>(state);
				m.time += dt;
				const double delay = std::clamp(number("delay", 0.0), 0.0, 60.0);
				m.past.emplace_back(m.time, read(context, 0));
				while (m.past.size() > 1 && m.past[1].first <= m.time - delay)
					m.past.erase(m.past.begin());
				double value = m.past.front().second;
				m.seed = m.seed * 1103515245u + 12345u;
				value += number("noise", 0.0) * (((m.seed >> 16) & 0x7fff) / 16383.5 - 1.0);
				const double step = number("step", 0.0);
				if (step > 0.0)
					value = std::round(value / step) * step;
				publish(context, 0, std::clamp(value, number("min", -1e12), std::max(number("min", -1e12), number("max", 1e12))));
			}
		};

		// ---- Grafcet: several steps active at once ----

		struct Grafcet : Lab
		{
			struct Transition
			{
				uint32_t from = 0, to = 0;
				int wanted[3] = { -1, -1, -1 };
				double after = 0.0;
			};
			std::vector<Transition> transitions;

			// "0>1:A, 1>2+3:B, 2+3>0:C 2s": steps before and after, then the receptivity
			void parse()
			{
				std::istringstream items(text);
				for (std::string item; std::getline(items, item, ',');)
				{
					Transition t;
					const size_t arrow = item.find('>'), colon = item.find(':');
					if (arrow == std::string::npos || colon == std::string::npos || colon < arrow)
						continue;
					auto steps = [](const std::string& list) {
						uint32_t mask = 0;
						std::istringstream parts(list);
						for (std::string part; std::getline(parts, part, '+');)
							mask |= 1u << std::clamp(std::atoi(part.c_str()), 0, 31);
						return mask;
					};
					t.from = steps(item.substr(0, arrow));
					t.to = steps(item.substr(arrow + 1, colon - arrow - 1));
					bool negated = false;
					for (size_t i = colon + 1; i < item.size(); i++)
					{
						const char c = item[i];
						if (c == '!')
							negated = true;
						else if (c >= 'A' && c <= 'C')
							t.wanted[c - 'A'] = negated ? 0 : 1, negated = false;
						else if (c >= '0' && c <= '9')
						{
							char* after = nullptr;
							t.after = std::strtod(item.c_str() + i, &after);
							i = size_t(after - item.c_str()) - 1;
						}
					}
					transitions.push_back(t);
				}
			}

			struct Memory
			{
				uint32_t active = 1;			// step 0 is the initial step
				double since[32] = {};
			};
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& m = memory_of<Memory>(state);
				for (double& t : m.since)
					t += dt;
				const bool holds[3] = { read(context, 0) != 0.0, read(context, 1) != 0.0, read(context, 2) != 0.0 };
				uint32_t next = m.active, started = 0;
				if (read(context, 3) != 0.0)
					next = 1;
				else
					for (const Transition& t : transitions)		// all judged on the same situation
					{
						bool fires = (m.active & t.from) == t.from;
						for (int i = 0; fires && i < 32; i++)
							fires = !(t.from >> i & 1u) || m.since[i] >= t.after;
						for (int i = 0; fires && i < 3; i++)
							fires = t.wanted[i] < 0 || holds[i] == (t.wanted[i] == 1);
						if (fires)
							next = (next & ~t.from), started |= t.to;
					}
				next |= started;
				for (int i = 0; i < 32; i++)
					if ((next >> i & 1u) && !(m.active >> i & 1u))
						m.since[i] = 0.0;
				m.active = next;
				publish(context, 0, double(next));
				for (size_t i = 1; i < out.size(); i++)
					publish(context, i, double(next >> (i - 1) & 1u));
			}
		};

		// ---- Mechanisms driven by an angle in degrees ----

		struct Cam : Lab
		{
			// rise, dwell at the top, fall, then rest at the bottom, with a cosine law
			void update(Context& context, std::any&, double) const override
			{
				const double lift = number("lift", 20.0), rise = std::max(number("rise", 120.0), 1.0), dwell = number("dwell", 60.0), fall = std::max(number("fall", 120.0), 1.0);
				double a = std::fmod(read(context, 0), 360.0);
				if (a < 0.0)
					a += 360.0;
				double h = 0.0;
				if (a < rise)
					h = lift * (1.0 - std::cos(pi * a / rise)) * 0.5;
				else if (a < rise + dwell)
					h = lift;
				else if (a < rise + dwell + fall)
					h = lift * (1.0 + std::cos(pi * (a - rise - dwell) / fall)) * 0.5;
				publish(context, 0, h);
			}
		};

		// Slider-crank: the slider goes from 0 (crank at 180 degrees) to twice the radius (crank at 0)
		struct Crank : Lab
		{
			void update(Context& context, std::any&, double) const override
			{
				const double radius = std::max(number("radius", 20.0), 1e-6), length = std::max(number("length", 60.0), radius);
				const double angle = read(context, 0) * pi / 180.0, side = radius * std::sin(angle);
				const double reach = std::sqrt(length * length - side * side);
				publish(context, 0, radius * std::cos(angle) + reach - (length - radius));
				publish(context, 1, -std::asin(side / length) * 180.0 / pi);
			}
		};

		// The turns are counted from the moves of the angle, which may come back to 0 after 360
		struct Turning : Lab
		{
			bool belt = false, screw = false;		// screw: the nut moves by `pitch` at each turn
			struct Memory { double last = 0.0, total = 0.0; bool started = false; };
			void update(Context& context, std::any& state, double) const override
			{
				Memory& m = memory_of<Memory>(state);
				const double angle = read(context, 0);
				double move = m.started ? angle - m.last : angle;
				if (m.started && std::fabs(move) > 180.0)
					move -= 360.0 * std::round(move / 360.0);
				m.last = angle, m.started = true, m.total += move;
				if (belt)
				{
					const double ratio = number("d1", 40.0) / std::max(number("d2", 80.0), 1e-6);
					publish(context, 0, std::fmod(m.total * ratio, 360.0));
					publish(context, 1, ratio);
				}
				else
					publish(context, 0, std::clamp(m.total * (screw ? number("pitch", 5.0) / 360.0 : pi / 180.0 * number("radius", 10.0)), number("min", -1e12), std::max(number("min", -1e12), number("max", 1e12))));
			}
		};

		// The rod goes out while the command is on and back in otherwise; S0 and S1 are its end switches
		struct Cylinder : Lab
		{
			void update(Context& context, std::any& state, double dt) const override
			{
				double& position = memory_of<double>(state);
				const double stroke = std::max(number("stroke", 100.0), 0.0), move = number("speed", 50.0) * dt;
				position = std::clamp(position + (read(context, 0) != 0.0 ? move : -move), 0.0, stroke);
				publish(context, 0, position);
				publish(context, 1, position <= 0.0 ? 1.0 : 0.0);
				publish(context, 2, position >= stroke ? 1.0 : 0.0);
			}
		};

		// ---- Three-state logic ----

		struct TriState : Lab
		{
			bool bus = false;
			// The probe tells the view high impedance (-1) and conflict (-2) from the levels
			void show(Context& context, const Value& value) const
			{
				if (!out.empty() && !out[0].empty())
					context.write({ out[0], value });
				const Level* level = std::get_if<Level>(&value);
				context.write({ probe, level ? (*level == Level::HighZ ? -1.0 : -2.0) : number_of(value) });
			}
			void update(Context& context, std::any&, double) const override
			{
				if (!bus)
				{
					if (read(context, 1) != 0.0)
						show(context, double(read(context, 0) != 0.0));
					else
						show(context, Level::HighZ);
					return;
				}
				// the drivers of a bus: the unconnected and the high impedance ones leave it
				int driven = -1;
				bool conflict = false;
				for (const Input& input : in)
				{
					if (input.channel.empty())
						continue;
					const Value value = context.read(input.channel);
					if (const Level* level = std::get_if<Level>(&value))
					{
						conflict |= *level == Level::Unknown;
						continue;
					}
					if (std::holds_alternative<std::monostate>(value))
						continue;
					const int bit = truth(value);
					conflict |= driven >= 0 && driven != bit;
					driven = bit;
				}
				if (conflict)
					show(context, Level::Unknown);
				else if (driven < 0)
					show(context, Level::HighZ);
				else
					show(context, double(driven));
			}
		};

		// ---- Totalizer: integral, running hours and starts ----

		struct Totalizer : Lab
		{
			struct Memory { double total = 0.0, running = 0.0, starts = 0.0; bool on = false; };
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& m = memory_of<Memory>(state);
				const double x = read(context, 0);
				if (read(context, 1) != 0.0)
					m = Memory();
				m.total += x * dt / std::max(number("per", 3600.0), 1e-9);
				m.running += x != 0.0 ? dt : 0.0;
				m.starts += x != 0.0 && !m.on;
				m.on = x != 0.0;
				publish(context, 0, m.total);
				publish(context, 1, m.running / 3600.0);
				publish(context, 2, m.starts);
			}
		};
	}

	namespace
	{
		// ---- MIDI: the messages of a bus "midi:NAME", three bytes each. A bus is read by one block: chain them ----

		struct Midi : Lab
		{
			std::string awaited() const override
			{
				const std::string bus = word("in", "");
				return bus.empty() ? std::string() : std::string(midi_prefix) + bus;
			}
			static void send(Context& context, const std::string& bus, int status, int note, int velocity)
			{
				if (!bus.empty())
					context.write({ std::string(midi_prefix) + bus, std::vector<double>{ double(status), double(note), double(velocity) }, Write::Operation::Emit });
			}
			// The next message received: status, data 1, data 2
			bool take(Context& context, int (&m)[3]) const
			{
				const std::string bus = awaited();
				for (Value value; !bus.empty() && context.take(bus, value);)
					if (const auto* bytes = std::get_if<std::vector<double>>(&value); bytes && bytes->size() >= 3)
					{
						for (int i = 0; i < 3; i++)
							m[i] = std::clamp(int((*bytes)[i]), 0, 255);
						return true;
					}
				return false;
			}
			static bool note_on(const int (&m)[3]) { return (m[0] & 0xF0) == 0x90 && m[2] > 0; }
			static bool note_off(const int (&m)[3]) { return (m[0] & 0xF0) == 0x80 || ((m[0] & 0xF0) == 0x90 && m[2] == 0); }
		};

		// A note channel, such as the one of a piano, sent as messages: 0 is silence
		struct MidiNote : Midi
		{
			void update(Context& context, std::any& state, double) const override
			{
				int& playing = memory_of<int>(state);
				const int note = std::clamp((int)read(context, 0), 0, 127);
				const int velocity = in.size() > 1 && !in[1].channel.empty() ? std::clamp((int)read(context, 1), 1, 127) : 100;
				if (note != playing)
				{
					if (playing)
						send(context, word("out", "keys"), 0x80, playing, 0);
					if (note)
						send(context, word("out", "keys"), 0x90, note, velocity);
					playing = note;
				}
				publish(context, 0, double(playing));
			}
		};

		// Monitor, transpose, filter and scale: every message goes through one rule
		struct MidiRule : Midi
		{
			enum Rule { Monitor, Transpose, Filter, Scale } rule = Monitor;
			struct Memory
			{
				double note = 0.0, velocity = 0.0;
				int held = 0;
				int sent[128] = {};		// note sent for each note received, so that its end follows it
			};

			int scaled(int note) const
			{
				const std::string scale = word("scale", "major");
				const unsigned mask = scale == "minor" ? 0x5AD : scale == "penta" ? 0x295 : 0xAB5;	// bit 0: the root
				const int root = (int)number("root", 0.0);
				for (int down = 0; down < 12; down++)
					if (mask >> (((note - down - root) % 12 + 12) % 12) & 1u)
						return std::max(note - down, 0);
				return note;
			}

			void update(Context& context, std::any& state, double) const override
			{
				Memory& mem = memory_of<Memory>(state);
				const std::string bus = word("out", "");
				for (int m[3]; take(context, m);)
				{
					const bool on = note_on(m), off = note_off(m);
					if (!on && !off)
					{
						if (rule != Monitor)
							send(context, bus, m[0], m[1], m[2]);
						continue;
					}
					int note = m[1] & 127;
					if (rule == Filter)
					{
						const int channel = (int)number("channel", 0.0);		// 0: any
						if (note < number("low", 0.0) || note > number("high", 127.0) || (channel && (m[0] & 0x0F) != channel - 1))
							continue;
					}
					if (on)
					{
						if (rule == Transpose)
							note = std::clamp(note + (int)number("semitones", 12.0) + (int)read(context, 0), 0, 127);
						if (rule == Scale)
							note = scaled(note);
						mem.sent[m[1] & 127] = note + 1;
						mem.note = note, mem.velocity = m[2], mem.held++;
					}
					else
					{
						if (mem.sent[m[1] & 127])
							note = mem.sent[m[1] & 127] - 1;
						mem.sent[m[1] & 127] = 0;
						mem.held = std::max(mem.held - 1, 0);
					}
					if (rule != Monitor)
						send(context, bus, m[0], note, m[2]);
				}
				publish(context, 0, mem.note);
				publish(context, 1, mem.velocity);
				publish(context, 2, mem.held > 0 ? 1.0 : 0.0);
			}
		};

		// The notes played wait for the next step of the beat, `division` steps per beat; each one keeps its length
		struct Quantize : Midi
		{
			struct Message { double due; int m[3]; };
			struct Memory
			{
				double beat = 0.0, note = 0.0, velocity = 0.0;
				double delay[128] = {};			// how long the start of each note was held back, in beats
				std::vector<Message> waiting;
				int held = 0;
			};
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& mem = memory_of<Memory>(state);
				// with BEAT wired, the grid is that of the shared clock
				mem.beat = follows(0) ? read(context, 0) : mem.beat + dt * std::clamp(number("tempo", 120.0), 20.0, 400.0) / 60.0;
				const bool running = mem.beat >= 0.0;
				const double division = std::clamp(number("division", 4.0), 1.0, 24.0);
				for (int m[3]; take(context, m);)
				{
					double due = mem.beat;
					if (note_on(m))
					{
						if (running)
							due = std::ceil(mem.beat * division - 1e-6) / division;
						mem.delay[m[1] & 127] = due - mem.beat;
					}
					else if (note_off(m))
						due += mem.delay[m[1] & 127];
					mem.waiting.push_back({ due, { m[0], m[1], m[2] } });
				}
				std::erase_if(mem.waiting, [&](const Message& w) {
					// a stopped clock holds nothing back
					if (running && w.due > mem.beat + 1e-6)
						return false;
					send(context, word("out", ""), w.m[0], w.m[1], w.m[2]);
					if (note_on(w.m))
						mem.note = w.m[1], mem.velocity = w.m[2], mem.held++;
					else if (note_off(w.m))
						mem.held = std::max(mem.held - 1, 0);
					return true;
				});
				publish(context, 0, mem.note);
				publish(context, 1, mem.velocity);
				publish(context, 2, mem.held > 0 ? 1.0 : 0.0);
			}
		};

		// A controller of the keyboard drives a channel: the one named by `cc`, else the first one moved. R learns anew
		struct Learn : Midi
		{
			struct Memory { int cc = 0; double value = 0.0; };
			void update(Context& context, std::any& state, double) const override
			{
				Memory& mem = memory_of<Memory>(state);
				const int fixed = std::clamp((int)number("cc", 0.0), 0, 127);
				if (in.empty() ? false : in[0].read(context) != 0.0)
					mem = Memory();
				const double low = number("min", 0.0), high = number("max", 100.0);
				for (int m[3]; take(context, m);)
				{
					send(context, word("out", ""), m[0], m[1], m[2]);
					if ((m[0] & 0xF0) != 0xB0 || (fixed && m[1] != fixed))
						continue;
					if (!mem.cc)
						mem.cc = m[1];
					if (m[1] == mem.cc)
						mem.value = low + (high - low) * m[2] / 127.0;
				}
				publish(context, 0, mem.value);
				publish(context, 1, double(fixed ? fixed : mem.cc));
			}
		};

		// The held notes played one after the other
		struct Arpeggiator : Midi
		{
			struct Memory
			{
				std::vector<int> held;
				double phase = 1.0;
				long long tick = -1;			// last subdivision of the beat played
				int position = 0, playing = -1;
			};
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& mem = memory_of<Memory>(state);
				const std::string bus = word("out", "");
				for (int m[3]; take(context, m);)
				{
					const int note = m[1] & 127;
					if (note_on(m) || note_off(m))
						mem.held.erase(std::remove(mem.held.begin(), mem.held.end(), note), mem.held.end());
					if (note_on(m))
						mem.held.insert(std::upper_bound(mem.held.begin(), mem.held.end(), note), note);
				}
				// with BEAT wired, `division` notes per beat; else `rate` notes per second
				const bool synced = follows(1);
				const double beat = synced ? read(context, 1) : 0.0;
				const bool run = (in.empty() || in[0].read(context) != 0.0) && beat >= 0.0;
				mem.phase += dt * std::clamp(number("rate", 8.0), 0.1, 50.0);
				const long long tick = (long long)std::floor(beat * std::clamp(number("division", 4.0), 1.0, 24.0) + 1e-6);
				const bool due = synced ? tick != mem.tick : mem.phase >= 1.0;
				mem.tick = tick;
				if (due || !run || mem.held.empty())
				{
					if (mem.playing >= 0)
						send(context, bus, 0x80, mem.playing, 0), mem.playing = -1;
					if (run && !mem.held.empty())
					{
						std::vector<int> notes;
						for (int octave = 0; octave < std::clamp((int)number("octaves", 1.0), 1, 4); octave++)
							for (int note : mem.held)
								notes.push_back(std::min(note + 12 * octave, 127));
						const std::string pattern = word("pattern", "up");
						const int n = (int)notes.size(), cycle = pattern == "updown" && n > 1 ? 2 * n - 2 : n;
						int i = mem.position++ % cycle;
						if (i >= n)
							i = cycle - i;
						mem.playing = notes[pattern == "down" ? n - 1 - i : i];
						send(context, bus, 0x90, mem.playing, 100);
						mem.phase = std::fmod(mem.phase, 1.0);
					}
					else
						mem.phase = 1.0, mem.position = 0;
				}
				publish(context, 0, mem.playing < 0 ? 0.0 : double(mem.playing));
				publish(context, 1, mem.playing < 0 ? 0.0 : 1.0);
			}
		};

		// A step sequencer of drums on MIDI channel 10, sixteenths at `tempo`
		struct Drums : Midi
		{
			struct Memory { double phase = 1.0; long long step = -1; };
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& mem = memory_of<Memory>(state);
				const bool synced = follows(2);
				const double beat = synced ? read(context, 2) : 0.0;
				const bool run = (in.empty() || in[0].read(context) != 0.0) && beat >= 0.0;
				const double tempo = follows(1) ? read(context, 1) : number("tempo", 120.0);
				if (!run)
					mem = Memory();
				else
				{
					// four steps per beat: those of the shared clock, or counted from the tempo
					bool due;
					if (synced)
					{
						const long long step = (long long)std::floor(beat * 4.0 + 1e-6);
						due = step != mem.step;
						mem.step = step;
					}
					else
					{
						mem.phase += dt * std::clamp(tempo, 20.0, 400.0) / 15.0;
						due = mem.phase >= 1.0;
						if (due)
							mem.phase = mem.step < 0 ? 0.0 : std::fmod(mem.phase, 1.0), mem.step++;
					}
					if (due)
					{
						static const std::pair<const char*, int> drums[] = { { "kick", 36 }, { "snare", 38 }, { "hat", 42 } };
						for (const auto& [name, note] : drums)
						{
							const std::string pattern = word(name, "");
							if (!pattern.empty() && pattern[mem.step % pattern.size()] == 'x')
							{
								send(context, word("out", "drums"), 0x99, note, 110);
								send(context, word("out", "drums"), 0x89, note, 0);
							}
						}
					}
				}
				publish(context, 0, mem.step < 0 ? 0.0 : double(mem.step % 16 + 1));
			}
		};

		// The tempo shared by the blocks which read its BEAT output: beats since RUN rose, -1 while stopped. It sends MIDI
		// start, clock (24 per beat) and stop on `out`
		struct MidiClock : Midi
		{
			struct Memory { double beat = 0.0; long long pulse = -1; bool running = false; };
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& mem = memory_of<Memory>(state);
				const bool run = in.empty() || in[0].read(context) != 0.0;
				const double tempo = std::clamp(follows(1) ? read(context, 1) : number("tempo", 120.0), 20.0, 400.0);
				const std::string bus = word("out", "");
				if (run)
				{
					if (mem.running)
						mem.beat += dt * tempo / 60.0;		// summed: a new tempo does not move the beat
					else
						mem = { 0.0, -1, true }, send(context, bus, 0xFA, 0, 0);
					for (const long long last = (long long)std::floor(mem.beat * 24.0 + 1e-6); mem.pulse < last; mem.pulse++)
						send(context, bus, 0xF8, 0, 0);
				}
				else if (mem.running)
					mem.running = false, send(context, bus, 0xFC, 0, 0);
				publish(context, 0, run ? mem.beat : -1.0);
				publish(context, 1, tempo);
			}
		};

		// ---- MIDI files, in the folder of the presentation ----

		// The path of a .mid file of that folder; empty for any other: the name comes from the presentation
		std::filesystem::path midi_path(const std::string& folder, const std::string& name)
		{
			auto wide = [](const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); };
			const std::filesystem::path relative = wide(name);
			std::string extension = relative.extension().string();
			for (char& c : extension)
				c = (char)std::tolower((unsigned char)c);
			if (folder.empty() || name.empty() || relative.has_root_path() || (extension != ".mid" && extension != ".midi"))
				return {};
			for (const auto& part : relative)
				if (part == "..")
					return {};
			return wide(folder) / relative;
		}

		// Plays a file on a bus while RUN is set, from the start at each rise of RUN
		struct MidiPlayer : Midi
		{
			std::vector<midi::Message> song;
			struct Memory
			{
				double time = 0.0, start = -1.0;		// start: beat where the song began
				size_t next = 0;
				int held[16][128] = {};
			};
			void silence(Context& context, Memory& mem) const
			{
				for (int channel = 0; channel < 16; channel++)
					for (int note = 0; note < 128; note++)
						if (mem.held[channel][note])
							send(context, word("out", "synth"), 0x80 | channel, note, 0), mem.held[channel][note] = 0;
			}
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& mem = memory_of<Memory>(state);
				// with BEAT wired the song follows the clock: `bpm` is the tempo it was written at
				const bool synced = follows(1);
				const double beat = synced ? read(context, 1) : 0.0;
				const bool run = (in.empty() || in[0].read(context) != 0.0) && beat >= 0.0;
				if (run)
				{
					if (synced)
					{
						if (mem.start >= 0.0 && beat < mem.start - 1.0)		// the clock started again
							silence(context, mem), mem.start = -1.0, mem.next = 0;
						if (mem.start < 0.0)
							mem.start = std::ceil(beat - 1e-3);
						mem.time = (beat - mem.start) * 60.0 / std::clamp(number("bpm", 120.0), 20.0, 400.0);
					}
					for (; mem.next < song.size() && song[mem.next].time <= mem.time; mem.next++)
					{
						const midi::Message& m = song[mem.next];
						const int m3[3] = { m.status, m.first, m.second };
						if (note_on(m3) || note_off(m3))
							mem.held[m.status & 15][m.first & 127] = note_on(m3);
						send(context, word("out", "synth"), m.status, m.first, m.second);
					}
					if (!synced)
						mem.time += dt;
					if (mem.next >= song.size() && !song.empty() && number("loop", 0.0) != 0.0)
						silence(context, mem), mem.time = 0.0, mem.start = -1.0, mem.next = 0;
				}
				else
					silence(context, mem), mem.time = 0.0, mem.start = -1.0, mem.next = 0;
				publish(context, 0, run ? std::max(mem.time, 0.0) : 0.0);
				publish(context, 1, run && mem.next < song.size() ? 1.0 : 0.0);
			}
		};

		// Keeps the messages of a bus while REC is set, and writes them when it falls; they go on to `out`
		struct MidiRecorder : Midi
		{
			std::filesystem::path path;
			struct Memory
			{
				std::vector<midi::Message> take;
				double time = 0.0;
				bool recording = false;
				int count = 0;
			};
			void update(Context& context, std::any& state, double dt) const override
			{
				Memory& mem = memory_of<Memory>(state);
				const bool rec = !in.empty() && in[0].read(context) != 0.0;
				if (rec && !mem.recording)
					mem.take.clear(), mem.time = 0.0, mem.count = 0;
				for (int m[3]; this->take(context, m);)
				{
					send(context, word("out", ""), m[0], m[1], m[2]);
					if (rec && mem.take.size() < 200000)
					{
						mem.take.push_back({ mem.time, (uint8_t)m[0], (uint8_t)m[1], (uint8_t)m[2] });
						mem.count += note_on(m);
					}
				}
				if (!rec && mem.recording && !path.empty())
				{
					const std::string bytes = midi::write(mem.take);
					std::ofstream(path, std::ios::binary).write(bytes.data(), (std::streamsize)bytes.size());
				}
				mem.recording = rec;
				mem.time += dt;
				publish(context, 0, double(mem.count));
			}
		};
	}

	std::unique_ptr<Widget> create_lab(const json::Value& w, const Source& source)
	{
		const std::string kind = w.str("kind");
		std::unique_ptr<Lab> block;
		if (kind == "circuit") block = std::make_unique<Circuit>();
		else if (kind == "motor") block = std::make_unique<Motor>();
		else if (kind == "sensor") block = std::make_unique<Sensor>();
		else if (kind == "grafcet") block = std::make_unique<Grafcet>();
		else if (kind == "crank") block = std::make_unique<Crank>();
		else if (kind == "screw") { auto t = std::make_unique<Turning>(); t->screw = true; block = std::move(t); }
		else if (kind == "cylinder") block = std::make_unique<Cylinder>();
		else if (kind == "cam") block = std::make_unique<Cam>();
		else if (kind == "rack" || kind == "belt") { auto t = std::make_unique<Turning>(); t->belt = kind == "belt"; block = std::move(t); }
		else if (kind == "tristate" || kind == "bus_resolve") { auto t = std::make_unique<TriState>(); t->bus = kind == "bus_resolve"; block = std::move(t); }
		else if (kind == "midi_note") block = std::make_unique<MidiNote>();
		else if (kind == "arpeggiator") block = std::make_unique<Arpeggiator>();
		else if (kind == "drum_machine") block = std::make_unique<Drums>();
		else if (kind == "midi_player") block = std::make_unique<MidiPlayer>();
		else if (kind == "midi_recorder") block = std::make_unique<MidiRecorder>();
		else if (kind == "midi_clock") block = std::make_unique<MidiClock>();
		else if (kind == "midi_quantize") block = std::make_unique<Quantize>();
		else if (kind == "midi_learn") block = std::make_unique<Learn>();
		else if (kind.rfind("midi_", 0) == 0)
		{
			auto rule = std::make_unique<MidiRule>();
			rule->rule = kind == "midi_transpose" ? MidiRule::Transpose : kind == "midi_filter" ? MidiRule::Filter : kind == "midi_scale" ? MidiRule::Scale : MidiRule::Monitor;
			block = std::move(rule);
		}
		else block = std::make_unique<Totalizer>();
		for (const auto& input : w.get("inputs").items)
			block->in.push_back(read_input(input));
		block->out.push_back(w.str("output"));
		for (const auto& name : w.get("bit_outputs").items)
			block->out.push_back(name.string);
		block->text = w.str("params");
		block->keys = read_keys(block->text);
		// the files are named in the parameters, so read once these are
		if (auto* player = dynamic_cast<MidiPlayer*>(block.get()))
			if (std::ifstream file(midi_path(source.folder, player->word("file", "")), std::ios::binary); file)
				midi::read(std::string(std::istreambuf_iterator<char>(file), {}), player->song);
		if (auto* recorder = dynamic_cast<MidiRecorder*>(block.get()))
			recorder->path = midi_path(source.folder, recorder->word("file", ""));
		if (auto* circuit = dynamic_cast<Circuit*>(block.get()))
			circuit->parse();
		if (auto* grafcet = dynamic_cast<Grafcet*>(block.get()))
			grafcet->parse();
		return block;
	}
}
