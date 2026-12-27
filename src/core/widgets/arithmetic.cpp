// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks on unsigned words: adder, comparator, ALU, register, RAM and ROM; encoder, decoder and buses of bits; quartz clock and programmable counter; state machine; daily schedule

#include "core/widgets/sequential.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>

namespace core
{
	namespace
	{
		constexpr size_t memory_size = 256;		// words of a RAM or a ROM; addresses wrap around

		enum Operation { Adder, Comparator, Alu, Register, Ram, Rom, Encoder, Decoder, Merge, Split, Quartz, Counter, Machine, Schedule };

		// One transition of a state machine: "from>to:condition", the condition made of A, B, C (with ! for not) and of a
		// time in seconds spent in the state ("3s"); all of them must hold
		struct Transition
		{
			int from = 0, to = 0;
			int wanted[3] = { -1, -1, -1 };		// -1 = does not matter
			double after = 0.0;
		};

		std::vector<Transition> read_transitions(const std::string& text)
		{
			std::vector<Transition> list;
			size_t start = 0;
			while (start < text.size())
			{
				const size_t end = std::min(text.find(',', start), text.size());
				const std::string item = text.substr(start, end - start);
				start = end + 1;
				Transition t;
				const size_t arrow = item.find('>'), colon = item.find(':');
				if (arrow == std::string::npos || colon == std::string::npos || colon < arrow)
					continue;
				t.from = std::atoi(item.c_str());
				t.to = std::atoi(item.c_str() + arrow + 1);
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
				list.push_back(t);
			}
			return list;
		}

		// "08:00-12:00, 22:30-06:00": minutes of the day, a range may cross midnight
		std::vector<std::pair<int, int>> read_ranges(const std::string& text)
		{
			std::vector<std::pair<int, int>> list;
			size_t start = 0;
			while (start < text.size())
			{
				const size_t end = std::min(text.find(',', start), text.size());
				int h1 = 0, m1 = 0, h2 = 0, m2 = 0;
				if (std::sscanf(text.substr(start, end - start).c_str(), " %d:%d - %d:%d", &h1, &m1, &h2, &m2) == 4)
					list.emplace_back(h1 * 60 + m1, h2 * 60 + m2);
				start = end + 1;
			}
			return list;
		}

		struct Arithmetic : Widget
		{
			struct Memory
			{
				std::vector<uint64_t> words;
				uint64_t value = 0;
				bool last_clock = false;
				double phase = 0.0;				// quartz: fraction of the period elapsed
			};
			Operation operation = Adder;
			int bits = 8;
			double frequency = 1.0, duty = 0.5;	// quartz: Hz, and the part of the period spent high
			bool down = false;					// counter: from the preset to 0 instead of 0 to the preset
			std::vector<uint64_t> data;			// first content of a memory
			std::vector<Transition> transitions;
			std::vector<std::pair<int, int>> ranges;
			std::vector<Input> in;				// at least three
			std::string output, second, third;
			std::vector<std::string> fan;		// one channel per bit, the lowest first

			bool continuous() const override { return true; }
			bool latched() const override { return operation == Machine || operation == Register || operation == Ram || operation == Counter; }
			std::vector<std::string> inputs() const override
			{
				std::vector<std::string> names;
				for (const Input& input : in)
					names.push_back(input.channel);
				return names;
			}
			std::vector<std::string> outputs() const override
			{
				std::vector<std::string> names = fan;
				names.insert(names.end(), { output, second, third });
				return names;
			}

			void write(Context& context, const std::string& channel, uint64_t value) const
			{
				if (!channel.empty())
					context.write({ channel, double(value) });
			}

			// The probe holds all the outputs: see model::BlockWidget::output_value()
			void publish(Context& context, uint64_t value, uint64_t carry) const
			{
				if (operation == Comparator)
				{
					write(context, output, value & 1u);
					write(context, second, (value >> 1) & 1u);
					write(context, third, (value >> 2) & 1u);
					context.write({ probe, double(value) });
					return;
				}
				write(context, output, value);
				write(context, second, carry);
				for (size_t i = 0; i < fan.size(); i++)
					write(context, fan[i], (value >> i) & 1u);
				// the second output of an encoder is above any index
				context.write({ probe, double(value) + double(carry) * std::ldexp(1.0, operation == Encoder ? 8 : bits) });
			}

			void update(Context& context, std::any& state, double dt) const override
			{
				const uint64_t mask = (uint64_t(1) << bits) - 1u;
				// a negative number gives its two's complement
				auto word = [&](int i) {
					const double v = in[i].read(context);
					return std::isfinite(v) ? uint64_t(std::llround(std::clamp(v, -1e15, 1e15))) : 0;
				};
				if (operation == Comparator)
				{
					// compared as numbers, sign and fraction included
					const double x = in[0].read(context), y = in[1].read(context);
					return publish(context, x > y ? 1u : x == y ? 2u : 4u, 0);
				}
				if (operation == Quartz)
				{
					if (in[0].read(context) == 0.0)
						return idle(context, state);
					if (!state.has_value())
						state = Memory();
					else
						std::any_cast<Memory&>(state).phase = std::fmod(std::any_cast<Memory&>(state).phase + dt * frequency, 1.0);
					return publish(context, std::any_cast<Memory&>(state).phase < duty, 0);
				}
				if (operation == Schedule)
				{
					const std::time_t now = std::time(nullptr);
					const std::tm* local = std::localtime(&now);
					const int minute = local ? local->tm_hour * 60 + local->tm_min : 0;
					bool on = false;
					for (const auto& [from, to] : ranges)
						on |= from <= to ? minute >= from && minute < to : minute >= from || minute < to;
					return publish(context, on && in[0].read(context) != 0.0, 0);
				}
				if (operation == Machine)
				{
					if (!state.has_value())
						state = Memory();
					Memory& m = std::any_cast<Memory&>(state);
					m.phase += dt;				// time spent in the state
					const bool holds[3] = { in[0].read(context) != 0.0, in[1].read(context) != 0.0, in[2].read(context) != 0.0 };
					if (in[3].read(context) != 0.0)
						m.value = 0, m.phase = 0.0;
					else
						for (const Transition& t : transitions)		// the first that holds, one a step
						{
							bool fires = t.from == int(m.value) && m.phase >= t.after;
							for (int i = 0; fires && i < 3; i++)
								fires = t.wanted[i] < 0 || holds[i] == (t.wanted[i] == 1);
							if (fires)
							{
								m.value = uint64_t(std::max(t.to, 0)), m.phase = 0.0;
								break;
							}
						}
					return publish(context, m.value, 0);
				}
				if (operation == Counter)
				{
					const bool clock = in[0].read(context) != 0.0;
					const double wanted = in[2].read(context);
					const uint64_t preset = std::isfinite(wanted) ? uint64_t(std::llround(std::clamp(wanted, 0.0, 1e15))) & mask : 0;
					if (!state.has_value())
					{
						Memory first;
						first.last_clock = clock;
						first.value = down ? preset : 0;
						state = std::move(first);
					}
					Memory& m = std::any_cast<Memory&>(state);
					if (in[1].read(context) != 0.0)
						m.value = down ? preset : 0;
					else if (clock && !m.last_clock)
						m.value = down ? (m.value == 0 ? preset : m.value - 1) : (m.value >= preset ? 0 : m.value + 1);
					m.last_clock = clock;
					return publish(context, m.value, m.value == (down ? 0 : preset));
				}
				if (operation == Encoder || operation == Merge)
				{
					uint64_t value = 0, index = 0, valid = 0;
					for (size_t i = 0; i < in.size(); i++)
						if (in[i].read(context) != 0.0)
							value |= uint64_t(1) << i, index = i, valid = 1;		// the highest input wins
					return operation == Merge ? publish(context, value, 0) : publish(context, index, valid);
				}
				const uint64_t a = word(0), b = word(1), c = word(2);
				if (operation == Split)
					return publish(context, a & ((uint64_t(1) << fan.size()) - 1u), 0);
				if (operation == Decoder)
					return publish(context, b != 0 && a < fan.size() ? uint64_t(1) << a : 0, 0);
				if (operation == Adder)
				{
					const uint64_t sum = (a & mask) + (b & mask) + (c != 0);
					return publish(context, sum & mask, sum >> bits);
				}
				if (operation == Alu)
				{
					const uint64_t x = a & mask, y = b & mask;
					uint64_t r = 0, carry = 0;
					switch (c & 7u)
					{
					case 0: r = x + y; carry = r >> bits; break;
					case 1: r = x - y; carry = x < y; break;			// borrow
					case 2: r = x & y; break;
					case 3: r = x | y; break;
					case 4: r = x ^ y; break;
					case 5: r = ~x; break;
					case 6: r = x << 1; carry = (x >> (bits - 1)) & 1u; break;
					case 7: r = x >> 1; carry = x & 1u; break;
					}
					return publish(context, r & mask, carry);
				}
				const bool clock = operation == Register ? b != 0 : c != 0;
				if (!state.has_value())
				{
					Memory first;
					first.last_clock = clock;
					if (operation != Register)
						first.words = data, first.words.resize(memory_size);
					state = std::move(first);
				}
				Memory& m = std::any_cast<Memory&>(state);
				const bool edge = clock && !m.last_clock;
				m.last_clock = clock;
				if (operation == Register)
				{
					if (c != 0)
						m.value = 0;
					else if (edge)
						m.value = a & mask;
					return publish(context, m.value, 0);
				}
				uint64_t& cell = m.words[a % memory_size];
				if (operation == Ram && edge)
					cell = b;
				publish(context, cell & mask, 0);
			}

			void idle(Context& context, std::any& state) const override
			{
				state.reset();
				publish(context, 0, 0);
			}
		};
	}

	std::unique_ptr<Widget> create_arithmetic(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Arithmetic>();
		const std::string kind = w.str("kind");
		block->operation = kind == "comparator" ? Comparator : kind == "alu" ? Alu : kind == "register" ? Register : kind == "ram" ? Ram : kind == "rom" ? Rom
			: kind == "encoder" ? Encoder : kind == "decoder" ? Decoder : kind == "bus_merge" ? Merge : kind == "bus_split" ? Split
			: kind == "quartz" ? Quartz : kind == "preset_counter" ? Counter
			: kind == "state_machine" ? Machine : kind == "schedule" ? Schedule : Adder;
		block->bits = std::clamp((int)w.num("bits", 8), 1, 32);
		const auto& inputs = w.get("inputs").items;
		const size_t lines = (size_t)std::clamp((int)w.num("bits", 4), 1, 16);
		const bool gathers = block->operation == Encoder || block->operation == Merge;
		block->in.resize(gathers ? lines : block->operation == Machine ? 4 : 3);
		block->transitions = read_transitions(w.str("transitions"));
		if (block->operation == Decoder)
			block->in[1].value = 1.0;			// enabled unless told otherwise
		if (block->operation == Quartz)
			block->in[0].value = 1.0;
		if (block->operation == Schedule)
			block->in[0].value = 1.0;
		block->ranges = read_ranges(w.str("ranges"));
		if (block->operation == Counter)
			block->in[2].value = 10.0;
		block->frequency = std::clamp(w.num("frequency", 1.0), 0.0, 1000.0);
		block->duty = std::clamp(w.num("duty", 50.0), 0.0, 100.0) / 100.0;
		block->down = (int)w.num("op", 0) == 1;
		for (size_t i = 0; i < block->in.size() && i < inputs.size(); i++)
			block->in[i] = read_input(inputs[i]);
		if (block->operation == Decoder || block->operation == Split)
		{
			const auto& names = w.get("bit_outputs").items;
			block->fan.resize(lines);
			for (size_t i = 0; i < lines && i < names.size(); i++)
				block->fan[i] = names[i].string;
		}
		block->output = w.str("output");
		block->second = w.str("output_not");
		block->third = w.str("output_third");
		const std::string text = w.str("data");
		for (const char* at = text.c_str(); *at && block->data.size() < memory_size;)
		{
			char* end = nullptr;
			const long long value = std::strtoll(at, &end, 0);		// 12, 0x0C or -1
			if (end == at)
				at++;
			else
				block->data.push_back(uint64_t(value)), at = end;
		}
		return block;
	}
}
