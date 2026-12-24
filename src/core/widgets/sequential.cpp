// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/sequential.h"
#include <algorithm>

namespace core
{
	namespace
	{
		// Flip-flops, by their `op`; the two registers follow
		enum Operation { RS, D, JK, T, Shift, Count };

		struct Sequential : Widget
		{
			struct Memory { unsigned value = 0; bool last_clock = false; };
			int operation = RS;
			bool initial = false;
			Input in[4];
			std::string output, inverse;			// Q and its complement, or the value of a register
			std::vector<std::string> bits;			// of a register, the lowest first

			bool is_register() const { return operation >= Shift; }
			int input_count() const { return operation == RS ? 2 : operation == JK ? 4 : 3; }

			bool continuous() const override { return true; }
			bool latched() const override { return true; }
			std::vector<std::string> inputs() const override { return { in[0].channel, in[1].channel, in[2].channel, in[3].channel }; }
			std::vector<std::string> outputs() const override
			{
				std::vector<std::string> names = bits;
				names.push_back(output);
				names.push_back(inverse);
				return names;
			}

			// Writes Q, or the value of a register and its bits; the complement stays at 0 while not enabled
			void publish(Context& context, unsigned value, bool enabled) const
			{
				if (!output.empty())
					context.write({ output, double(value) });
				context.write({ probe, double(value) });
				for (size_t i = 0; i < bits.size(); i++)
					if (!bits[i].empty())
						context.write({ bits[i], double((value >> i) & 1u) });
				if (!is_register() && !inverse.empty())
					context.write({ inverse, enabled && !value ? 1.0 : 0.0 });
			}

			// The state changes on a rise of the clock; an RS flip-flop has no clock
			void update(Context& context, std::any& state, double) const override
			{
				auto high = [&](int i) { return in[i].read(context) != 0.0; };
				const int clock_input = is_register() ? 1 : operation == RS ? -1 : operation == JK ? 2 : 1;
				const bool clock = clock_input >= 0 && high(clock_input);
				if (!state.has_value())
					state = Memory{ unsigned(!is_register() && initial), clock };
				Memory& m = std::any_cast<Memory&>(state);
				const bool edge = clock && !m.last_clock;
				m.last_clock = clock;
				if (is_register())
				{
					const unsigned mask = (1u << bits.size()) - 1u;
					if (high(2))
						m.value = 0;
					else if (edge && operation == Shift)
						m.value = ((m.value << 1) | unsigned(high(0))) & mask;
					else if (edge && high(0))
						m.value = (m.value + 1u) & mask;
				}
				else
				{
					bool q = m.value != 0;
					if (high(input_count() - 1))
						q = false;					// asynchronous reset, which has priority
					else if (operation == RS)
						q = high(0) || q;
					else if (edge && operation == D)
						q = high(0);
					else if (edge && operation == JK)
						q = (high(0) && !q) || (!high(1) && q);
					else if (edge && high(0))
						q = !q;
					m.value = q;
				}
				publish(context, m.value, true);
			}

			void idle(Context& context, std::any& state) const override
			{
				state.reset();
				publish(context, 0, false);
			}
		};
	}

	std::unique_ptr<Widget> create_sequential(const json::Value& w, const Source&)
	{
		auto block = std::make_unique<Sequential>();
		const std::string kind = w.str("kind");
		block->operation = kind == "shift_register" ? Shift : kind == "binary_counter" ? Count : std::clamp((int)w.num("op"), 0, 3);
		if (block->operation == Count)
			block->in[0].value = 1.0;				// counting unless told otherwise
		const auto& inputs = w.get("inputs").items;
		for (size_t i = 0; i < 4 && i < inputs.size(); i++)
			if (inputs[i].type != json::Value::Null)
				block->in[i] = read_input(inputs[i]);
		block->initial = w.flag("initial_q");
		block->output = w.str("output");
		block->inverse = w.str("output_not");
		if (block->is_register())
		{
			const auto& names = w.get("bit_outputs").items;
			block->bits.resize(std::clamp((int)w.num("bits", names.empty() ? 4.0 : (double)names.size()), 1, 16));
			for (size_t i = 0; i < block->bits.size() && i < names.size(); i++)
				block->bits[i] = names[i].string;
		}
		return block;
	}
}
