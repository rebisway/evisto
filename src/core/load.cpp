// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/load.h"
#include "core/nodes.h"
#include "common/json.h"
#include "model/algorithm_expression.h"
#include <cmath>
#include <numbers>
#include <set>

namespace core
{
	namespace
	{
		// Values of AlgorithmWidget::Kind, as saved
		enum Kind { Start, End_, Assign_, Condition, Loop, LoopEnd, Controller, Function, Call, Return_, Delay_, Wait, For, Repeat, Break, Continue };

		struct Node
		{
			int kind = 0, operation = 0;
			std::string program, name, next, otherwise, variable, left, right, output, left_channel, right_channel, enabled;
		};

		bool supported(int kind)
		{
			return kind == Start || kind == End_ || kind == Assign_ || kind == Condition || kind == Loop || kind == LoopEnd
				|| kind == Delay_ || kind == Wait || kind == Break || kind == Continue;
		}

		Flow jump(const std::string& target)
		{
			return { target.empty() ? Flow::Kind::Fail : Flow::Kind::Jump, target };
		}

		// One node of an algorithm; the nodes are linked by their names, not by their order
		struct NodeStep : Step
		{
			Node node;
			std::shared_ptr<const std::set<std::string>> variables;		// of the program
			std::string loop_exit;										// Break: where its loop leads

			// An operand is "$channel", a variable or an expression
			bool value(Context& context, const std::string& operand, const std::string& channel, double& out) const
			{
				auto channel_number = [&](const std::string& name, double& result) {
					const Value v = context.read(name);
					result = number_of(v);
					return !std::holds_alternative<std::monostate>(v) && std::isfinite(result);
				};
				if (!channel.empty())
					return channel_number(channel, out);
				model::AlgorithmExpression::Variables values;
				for (const std::string& name : *variables)
					if (const Value v = context.read(name); !std::holds_alternative<std::monostate>(v))
						values[name] = number_of(v);
				if (const auto it = values.find(operand); it != values.end())
					return out = it->second, true;
				if (!operand.empty() && operand[0] == '$' && channel_number(operand.substr(1), out))
					return true;
				const model::AlgorithmExpression::Lists lists;
				model::AlgorithmExpression expression(values, lists, channel_number);
				return expression.evaluate(operand, out);
			}

			Flow run(Context& context) const override
			{
				if (!context.holds(node.enabled))
					return { Flow::Kind::Wait, {} };		// an inactive node holds the run
				if (node.kind == End_)
					return { Flow::Kind::Stop, {} };
				if (node.kind == Start || node.kind == LoopEnd || node.kind == Continue)
					return jump(node.next);
				if (node.kind == Break)
					return jump(loop_exit);
				double a = 0.0, b = 0.0;
				if (!value(context, node.left, node.left_channel, a))
					return { Flow::Kind::Fail, {} };
				if (node.kind == Delay_)
					return context.elapsed() < a ? Flow{ Flow::Kind::Wait, {} } : jump(node.next);
				const bool binary = node.kind != Assign_ || node.operation != 0;
				if (binary && !value(context, node.right, node.right_channel, b))
					return { Flow::Kind::Fail, {} };
				if (node.kind == Assign_)
				{
					const double results[] = { a, a + b, a - b, a * b, b == 0 ? NAN : a / b, b == 0 ? NAN : std::fmod(a, b) };
					if (!std::isfinite(results[node.operation]) || node.variable.empty())
						return { Flow::Kind::Fail, {} };
					context.write({ node.variable, results[node.operation] });
					if (!node.output.empty())
						context.write({ node.output, results[node.operation] });
					return jump(node.next);
				}
				const bool comparisons[] = { a == b, a != b, a < b, a <= b, a > b, a >= b };
				if (node.kind == Wait && !comparisons[node.operation])
					return { Flow::Kind::Wait, {} };
				return jump(comparisons[node.operation] ? node.next : node.otherwise);
			}
		};

		Node read_node(const json::Value& w)
		{
			Node n;
			n.kind = (int)w.num("kind");
			n.operation = std::clamp((int)w.num("operation"), 0, 5);
			n.program = w.str("program", "main");
			n.name = w.str("name", "start");
			n.next = w.str("next");
			n.otherwise = w.str("otherwise");
			n.variable = w.str("variable", "x");
			n.left = w.str("left", "0");
			n.right = w.str("right", "1");
			n.output = w.str("output");
			n.left_channel = w.str("left_channel");
			n.right_channel = w.str("right_channel");
			n.enabled = w.str("enabled_if");
			return n;
		}

		// Names after "$" in an operand
		void channels_of(const std::string& operand, std::set<std::string>& names)
		{
			for (size_t at = operand.find('$'); at != std::string::npos; at = operand.find('$', at + 1))
			{
				size_t end = at + 1;
				while (end < operand.size() && (std::isalnum((unsigned char)operand[end]) || operand[end] == '_' || operand[end] == '.'))
					++end;
				names.insert(operand.substr(at + 1, end - at - 1));
			}
		}

		Program build(const std::vector<Node>& nodes, const Node& start, const std::string& name)
		{
			auto variables = std::make_shared<std::set<std::string>>();
			std::set<std::string> outer;		// channels of the presentation that the program reads or writes
			for (const Node& n : nodes)
			{
				if (n.kind == Assign_)
					variables->insert(n.variable);
				for (const std::string* operand : { &n.left, &n.right })
					channels_of(*operand, outer);
				outer.insert({ n.output, n.left_channel, n.right_channel, n.enabled.substr(n.enabled.starts_with('!') ? 1 : 0) });
			}
			Group group;
			for (const std::string& channel : outer)
				if (!channel.empty())
					group.ports[channel] = channel;
			// the start node first, since a thread begins with the first step
			auto add = [&](const Node& n) {
				NodeStep step;
				step.node = n;
				step.variables = variables;
				if (n.kind == Break)
					for (const Node& loop : nodes)
						if (loop.name == n.next && loop.kind == Loop)
							step.loop_exit = loop.otherwise;
				group.content.add(std::move(step), n.name);
			};
			add(start);
			for (const Node& n : nodes)
				if (&n != &start)
					add(n);
			Program program{ name, std::make_unique<Sequence>() };
			program.sequence->add(std::move(group), name);
			return program;
		}

		Input read_input(const json::Value& v)
		{
			return { v.type == json::Value::String ? v.string : std::string(), v.type == json::Value::Number ? v.number : 0.0 };
		}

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

		// The gear of the slide which writes the channel `output`
		const json::Value* driver_of(const json::Value& slide, const std::string& output)
		{
			for (const json::Value& w : slide.get("widgets").items)
				if (w.str("type") == "gear" && w.str("output") == output)
					return &w;
			return nullptr;
		}

		// Adds the continuous node of a widget to the content of its slide; false when it has none
		bool add_continuous(const json::Value& slide, const json::Value& w, Sequence& content)
		{
			const std::string type = w.str("type");
			if (type == "block" && w.str("kind") == "logic")
			{
				Table table;
				table.enabled = w.str("enabled_if");
				const int op = (int)w.num("op"), count = op == 3 || op == 7 ? 1 : 2;
				for (int i = 0; i < count; i++)
					table.in.push_back(read_input(i < (int)w.get("inputs").items.size() ? w.get("inputs").items[i] : json::Value()));
				table.out = { w.str("output") };
				for (int row = 0; row < (1 << count); row++)
					table.rows.push_back(logic(op, (row >> (count - 1)) & 1, count > 1 && (row & 1)));
				content.add_node(std::move(table));
				return true;
			}
			if (type == "truth_table")
			{
				Table table;
				table.enabled = w.str("enabled_if");
				for (const json::Value& input : w.get("inputs").items)
					table.in.push_back(read_input(input));
				for (const json::Value& output : w.get("outputs").items)
					table.out.push_back(output.string);
				if (table.in.empty() || table.in.size() > 6)
					return false;
				table.rows = table_rows(w, (int)w.num("op"), (int)table.in.size());
				content.add_node(std::move(table));
				return true;
			}
			if (type == "gear")
			{
				Gear gear;
				gear.enabled = w.str("enabled_if");
				gear.teeth = std::clamp((int)w.num("teeth", 20), 3, 400);
				gear.speed = { w.str("channel"), w.num("speed", 10.0) };
				gear.output = w.str("output");
				const std::string mesh = w.str("mesh");
				if (const json::Value* driver = mesh.empty() ? nullptr : driver_of(slide, mesh); driver && driver != &w)
				{
					const json::Value &from = driver->get("frame"), &to = w.get("frame");
					const double dx = to.num("x") + to.num("w") * 0.5 - from.num("x") - from.num("w") * 0.5;
					const double dy = to.num("y") + to.num("h") * 0.5 - from.num("y") - from.num("h") * 0.5;
					gear.mesh = mesh;
					gear.line = std::atan2(dy, dx) * 180.0 / std::numbers::pi;
					gear.driver_teeth = std::clamp((int)driver->num("teeth", 20), 3, 400);
				}
				content.add_node(std::move(gear));
				return true;
			}
			return false;
		}
	}

	bool load(const std::string& text, Loaded& out)
	{
		json::Value root;
		if (!json::parse(text, root))
			return false;
		std::set<std::string> names;
		int number = 0;
		for (const json::Value& slide : root.get("slides").items)
		{
			++number;
			std::map<std::string, std::vector<Node>> programs;
			Group continuous;					// without identifier: the channels are those of the presentation
			for (const json::Value& w : slide.get("widgets").items)
			{
				if (w.str("type") != "algorithm")
				{
					if (!add_continuous(slide, w, continuous.content))
						++out.ignored[w.str("type") == "block" ? "block/" + w.str("kind") : w.str("type")];
					continue;
				}
				Node node = read_node(w);
				if (node.kind == Controller)
					continue;
				if (supported(node.kind))
					programs[node.program].push_back(std::move(node));
				else
					++out.ignored["algorithm/" + std::to_string(node.kind)];
			}
			if (!continuous.content.nodes().empty())
			{
				Program group{ "slide " + std::to_string(number), std::make_unique<Sequence>() };
				group.sequence->add(std::move(continuous));
				out.groups.push_back(std::move(group));
			}
			for (const auto& [program, nodes] : programs)
				for (const Node& start : nodes)
					if (start.kind == Start)
					{
						// two programs of the same name keep their variables apart
						std::string name = program;
						for (int i = 2; !names.insert(name).second; i++)
							name = program + "#" + std::to_string(number) + "." + std::to_string(i);
						out.programs.push_back(build(nodes, start, name));
					}
		}
		return true;
	}
}
