// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/algorithm.h"
#include "core/widgets/flow.h"
#include "common/json.h"
#include "model/algorithm_expression.h"
#include <algorithm>
#include <cmath>

namespace core
{
	namespace
	{
		// Values of AlgorithmWidget::Kind, as saved
		enum Kind { Start, End_, Assign_, Condition, Loop, LoopEnd, Controller, Function, Call, Return_, Delay_, Wait, For, Repeat, Break, Continue, List, Append, ListSet, Input, Output };

		struct Node
		{
			int kind = 0, operation = 0;
			std::string program, name, next, otherwise, variable, left, right, output, left_channel, right_channel, enabled;
			std::string parameter, argument, result, returned, increment;
			bool breakpoint = false;
			int speed = 2;
			Place place;
		};

		// What the nodes of one program share
		struct Shared
		{
			std::set<std::string> variables, functions;
		};

		// What a program keeps while it runs, besides its variables which are channels
		struct Memory
		{
			std::map<std::string, double> counters;				// of the For loops running
			model::AlgorithmExpression::Lists lists;
			std::vector<std::pair<std::string, std::string>> returns;	// node to go back to, variable of the result
		};

		// An empty target is an error: an algorithm has no implicit next node
		Flow jump(const std::string& target)
		{
			return target.empty() ? Flow{ Flow::Kind::Fail, "ALGO_BAD_LINK" } : Flow{ Flow::Kind::Jump, target };
		}

		// What the view shows of a list: its size, then its first items
		void show(Context& context, const std::string& name, const std::vector<double>& items)
		{
			std::string text = std::to_string(items.size()) + ":";
			for (size_t i = 0; i < items.size() && i < 32; i++)
			{
				char item[32];
				std::snprintf(item, sizeof(item), "%.8g,", items[i]);
				text += item;
			}
			context.write({ name + "[]", text });
		}

		// One node of an algorithm; the nodes are linked by their names, not by their order
		struct NodeStep : Widget
		{
			Node node;
			std::shared_ptr<const Shared> shared;						// of the program
			std::string loop_exit;										// Break: where its loop leads

			// The same for all the nodes of the program
			Memory& memory(Context& context) const
			{
				std::any& kept = context.memory(shared.get());
				if (!kept.has_value())
					kept = Memory();
				return std::any_cast<Memory&>(kept);
			}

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
				for (const std::string& name : shared->variables)
					if (const Value v = context.read(name); !std::holds_alternative<std::monostate>(v))
						values[name] = number_of(v);
				if (const auto it = values.find(operand); it != values.end())
					return out = it->second, true;
				if (!operand.empty() && operand[0] == '$' && channel_number(operand.substr(1), out))
					return true;
				model::AlgorithmExpression expression(values, memory(context).lists, channel_number);
				return expression.evaluate(operand, out);
			}

			// Executes the node, then jumps to the next one by name
			Flow run(Context& context) const override
			{
				if (!context.holds(node.enabled))
					return { Flow::Kind::Wait, {} };		// an inactive node holds the run
				if (node.kind == End_)
					return { Flow::Kind::Stop, {} };
				const Flow fail{ Flow::Kind::Fail, "ALGO_BAD_VALUE" }, unlinked{ Flow::Kind::Fail, "ALGO_BAD_LINK" };
				if (node.kind == Start || node.kind == Function || node.kind == LoopEnd || node.kind == Continue)
					return jump(node.next);
				if (node.kind == Break)
				{
					memory(context).counters.erase(node.next);
					return jump(loop_exit);
				}
				double a = 0.0, b = 0.0;
				if (node.kind == Call)
				{
					Memory& m = memory(context);
					if (!shared->functions.count(node.otherwise) || node.next.empty() || m.returns.size() >= 128)
						return unlinked;
					if (!node.parameter.empty())
					{
						if (!value(context, node.argument, {}, a))
							return fail;
						context.write({ node.parameter, a });
					}
					m.returns.emplace_back(node.next, node.result);
					return jump(node.otherwise);
				}
				if (node.kind == Return_)
				{
					Memory& m = memory(context);
					if (m.returns.empty())
						return unlinked;
					const auto [next, result] = m.returns.back();
					if (!result.empty())
					{
						if (!value(context, node.returned, {}, a))
							return fail;
						context.write({ result, a });
					}
					m.returns.pop_back();
					return jump(next);
				}
				if (node.kind == List)
				{
					if (node.variable.empty())
						return fail;
					memory(context).lists[node.variable].clear();
					show(context, node.variable, {});
					return jump(node.next);
				}
				if (!value(context, node.left, node.left_channel, a))
					return fail;
				if (node.kind == Delay_)
					return a < 0.0 ? fail : context.elapsed() < a ? Flow{ Flow::Kind::Wait, {} } : jump(node.next);
				if (node.kind == Append || node.kind == ListSet)
				{
					auto& lists = memory(context).lists;
					const auto list = lists.find(node.variable);
					if (list == lists.end())
						return fail;
					if (node.kind == Append)
					{
						if (list->second.size() >= 65536)
							return fail;
						list->second.push_back(a);
					}
					else
					{
						if (a < 0 || a != std::floor(a) || a >= list->second.size() || !value(context, node.right, node.right_channel, b))
							return fail;
						list->second[(size_t)a] = b;
					}
					show(context, node.variable, list->second);
					return jump(node.next);
				}
				if (node.kind == For)
				{
					double increment = 0.0;
					if (node.variable.empty() || !value(context, node.right, node.right_channel, b)
						|| !value(context, node.increment, {}, increment) || increment == 0.0)
						return fail;
					auto& counters = memory(context).counters;
					const auto previous = counters.find(node.name);
					const double current = previous == counters.end() ? a : previous->second + increment;
					if (!std::isfinite(current) || (previous != counters.end() && current == previous->second))
						return fail;
					if (increment > 0 ? current > b : current < b)
					{
						counters.erase(node.name);
						return jump(node.otherwise);
					}
					counters[node.name] = current;
					context.write({ node.variable, current });
					return jump(node.next);
				}
				if (node.kind == Input)
				{
					if (node.variable.empty())
						return fail;
					context.write({ node.variable, a });
					return jump(node.next);
				}
				if (node.kind == Output)
				{
					if (!node.output.empty())
						context.write({ node.output, a });
					return jump(node.next);
				}
				const bool binary = node.kind != Assign_ || node.operation != 0;
				if (binary && !value(context, node.right, node.right_channel, b))
					return fail;
				if (node.kind == Assign_)
				{
					const double results[] = { a, a + b, a - b, a * b, b == 0 ? NAN : a / b, b == 0 ? NAN : std::fmod(a, b) };
					if (!std::isfinite(results[node.operation]) || node.variable.empty())
						return fail;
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

		// Reads a node of presentation.json, with the defaults of the application
		Node read_node(const json::Value& w)
		{
			Node n;
			n.kind = std::clamp((int)w.num("kind"), 0, (int)Output);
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
			n.parameter = w.str("parameter");
			n.argument = w.str("argument");
			n.result = w.str("result_variable");
			n.returned = w.str("return_value");
			n.increment = w.str("increment", "1");
			n.breakpoint = w.flag("breakpoint");
			n.speed = std::clamp((int)w.num("speed", 2), 0, 3);
			return n;
		}

		// Names after "$" in an operand
		// Adds the channels named in an operand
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

		// Makes the program of one start node: a group of its nodes, whose variables are its own channels
		Program build(const std::vector<Node>& nodes, const Node& start, const std::string& name)
		{
			auto shared = std::make_shared<Shared>();
			std::set<std::string> outer;		// channels of the presentation that the program reads or writes
			for (const Node& n : nodes)
			{
				if (n.kind == Assign_ || n.kind == For || n.kind == Input)
					shared->variables.insert(n.variable);
				if (n.kind == Function)
					shared->functions.insert(n.name);
				for (const std::string* variable : { &n.parameter, &n.result })
					if (!variable->empty())
						shared->variables.insert(*variable);
				for (const std::string* operand : { &n.left, &n.right, &n.argument, &n.returned, &n.increment })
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
				step.shared = shared;
				step.breakpoint = n.breakpoint;
				if (n.kind == Break)
					for (const Node& loop : nodes)
						if (loop.name == n.next && (loop.kind == Loop || loop.kind == For || loop.kind == Repeat))
							step.loop_exit = loop.kind == Repeat ? loop.next : loop.otherwise;
				group.content.add(std::move(step), n.name);
			};
			group.locals.assign(shared->variables.begin(), shared->variables.end());
			for (const Node& n : nodes)
				if (n.kind == List)
					group.locals.push_back(n.variable + "[]");
			add(start);
			for (const Node& n : nodes)
				if (&n != &start)
					add(n);
			Program program{ name, std::make_unique<Sequence>() };
			program.sequence->add(std::move(group), name);
			return program;
		}
	}

	// Controllers are not steps: they are only recorded as places which command a program
	void add_algorithms(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out)
	{
		std::map<std::string, std::vector<Node>> programs;
		std::vector<Node> controllers;
		int index = 0;
		for (const json::Value& w : slide.get("widgets").items)
		{
			const Place place{ number - 1, index++ };
			if (w.str("type") != "algorithm")
				continue;
			if ((int)w.num("kind") > Output)
				continue;		// a grafcet, see grafcet.cpp
			Node node = read_node(w);
			node.place = place;
			if (node.kind == Controller)
			{
				controllers.push_back(std::move(node));
				continue;
			}
			programs[node.program].push_back(std::move(node));
		}
		for (const auto& [program, nodes] : programs)
			for (const Node& start : nodes)
				if (start.kind == Start)
				{
					// two programs of the same name keep their variables apart
					std::string name = program;
					for (int i = 2; !names.insert(name).second; i++)
						name = program + "#" + std::to_string(number) + "." + std::to_string(i);
					Program built = build(nodes, start, name);
					built.control = { name, start.speed };
					built.places.push_back(start.place);
					// a controller commands the start it names, or the only one of its program
					const auto starts = std::count_if(nodes.begin(), nodes.end(), [](const Node& n) { return n.kind == Start; });
					for (const Node& c : controllers)
						if (c.program == program && (c.next.empty() ? starts == 1 : c.next == start.name))
							built.places.push_back(c.place);
					out.programs.push_back(std::move(built));
				}
	}
}
