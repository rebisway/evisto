// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks on unsigned words of 1 to 32 bits: adder, comparator, ALU, register, RAM and ROM

#include "core/widgets/sequential.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace core
{
	namespace
	{
		constexpr size_t memory_size = 256;		// words of a RAM or a ROM; addresses wrap around

		enum Operation { Adder, Comparator, Alu, Register, Ram, Rom };

		struct Arithmetic : Widget
		{
			struct Memory
			{
				std::vector<uint64_t> words;
				uint64_t value = 0;
				bool last_clock = false;
			};
			Operation operation = Adder;
			int bits = 8;
			std::vector<uint64_t> data;			// first content of a memory
			Input in[3];
			std::string output, second, third;

			bool continuous() const override { return true; }
			bool latched() const override { return operation == Register || operation == Ram; }
			std::vector<std::string> inputs() const override { return { in[0].channel, in[1].channel, in[2].channel }; }
			std::vector<std::string> outputs() const override { return { output, second, third }; }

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
				context.write({ probe, double(value) + double(carry) * std::ldexp(1.0, bits) });
			}

			void update(Context& context, std::any& state, double) const override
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
				const uint64_t a = word(0), b = word(1), c = word(2);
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
		block->operation = kind == "comparator" ? Comparator : kind == "alu" ? Alu : kind == "register" ? Register : kind == "ram" ? Ram : kind == "rom" ? Rom : Adder;
		block->bits = std::clamp((int)w.num("bits", 8), 1, 32);
		const auto& inputs = w.get("inputs").items;
		for (size_t i = 0; i < 3 && i < inputs.size(); i++)
			block->in[i] = read_input(inputs[i]);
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
