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
		struct NodeStep : Widget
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
	}

	void add_algorithms(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out)
	{
		std::map<std::string, std::vector<Node>> programs;
		for (const json::Value& w : slide.get("widgets").items)
		{
			if (w.str("type") != "algorithm")
				continue;
			Node node = read_node(w);
			if (node.kind == Controller)
				continue;
			if (supported(node.kind))
				programs[node.program].push_back(std::move(node));
			else
				++out.ignored["algorithm/" + std::to_string(node.kind)];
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
}
