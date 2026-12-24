// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/table.h"

namespace core
{
	namespace
	{
		// Outputs of a row of a logic operation: AND, OR, XOR, NOT, NAND, NOR, XNOR, BUF
		bool logic(int op, bool a, bool b)
		{
			const bool results[] = { a && b, a || b, a != b, !a, !(a && b), !(a || b), a == b, a };
			return results[op >= 0 && op < 8 ? op : 0];
		}

		// Rows of a truth table, as TruthTableWidget::result() computes them; 13: rows of the user
		std::vector<int> table_rows(const json::Value& w, int op, int inputs)
		{
			std::vector<int> rows(size_t(1) << inputs, 0);
			for (int row = 0; row < (int)rows.size(); row++)
			{
				const bool a = (row >> (inputs - 1)) & 1, b = inputs > 1 && ((row >> (inputs - 2)) & 1), c = row & 1;
				const auto& saved = w.get("rows").items;
				switch (op)
				{
				case 8: rows[row] = (a != b) | ((a && b) << 1); break;
				case 9: rows[row] = (a ^ b ^ c) | (((a && b) || (a && c) || (b && c)) << 1); break;
				case 10: rows[row] = c ? b : a; break;
				case 11: rows[row] = a ? (b ? 2 : 1) : 0; break;
				case 12: rows[row] = 1 << (row & 3); break;
				case 13: rows[row] = row < (int)saved.size() ? (int)saved[row].number : 0; break;
				default: rows[row] = logic(op, a, b); break;
				}
			}
			return rows;
		}
	}

	// A logic block is a truth table of one or two inputs
	std::unique_ptr<Widget> create_logic(const json::Value& w, const Source&)
	{
		auto table = std::make_unique<Table>();
		const int op = (int)w.num("op"), count = op == 3 || op == 7 ? 1 : 2;
		for (int i = 0; i < count; i++)
			table->in.push_back(read_input(i < (int)w.get("inputs").items.size() ? w.get("inputs").items[i] : json::Value()));
		table->out = { w.str("output") };
		for (int row = 0; row < (1 << count); row++)
			table->rows.push_back(logic(op, (row >> (count - 1)) & 1, count > 1 && (row & 1)));
		return table;
	}

	std::unique_ptr<Widget> create_table(const json::Value& w, const Source&)
	{
		auto table = std::make_unique<Table>();
		for (const json::Value& input : w.get("inputs").items)
			table->in.push_back(read_input(input));
		for (const json::Value& output : w.get("outputs").items)
			table->out.push_back(output.string);
		if (table->in.empty() || table->in.size() > 6)
			return nullptr;
		table->rows = table_rows(w, (int)w.num("op"), (int)table->in.size());
		return table;
	}

	std::vector<std::string> Table::inputs() const
	{
		std::vector<std::string> names;
		for (const Input& input : in)
			names.push_back(input.channel);
		return names;
	}

	void Table::update(Context& context, std::any&, double) const
	{
		size_t row = 0;
		for (const Input& input : in)
			row = (row << 1) | (input.read(context) != 0.0);
		const int bits = row < rows.size() ? rows[row] : 0;
		for (size_t i = 0; i < out.size(); i++)
			context.write({ out[i], double((bits >> i) & 1) });
	}

	void Table::idle(Context& context, std::any&) const
	{
		for (const std::string& name : out)
			context.write({ name, 0.0 });
	}
}
