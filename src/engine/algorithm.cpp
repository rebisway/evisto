// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "engine/algorithm.h"
#include "engine/channels.h"
#include "model/algorithm_expression.h"
#include "model/presentation.h"
#include <cmath>

namespace engine
{
	Program find_program(model::Slide& slide, model::AlgorithmWidget& control)
	{
		using Node = model::AlgorithmWidget;
		using Kind = Node::Kind;
		Node* entry = &control;
		if (control.kind == Kind::Controller)
		{
			entry = nullptr;
			for (auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Algorithm)
				{
					auto& node = static_cast<Node&>(*widget);
					if (node.kind == Kind::Start && node.program == control.program && (control.next.empty() || node.name == control.next))
					{
						if (entry) return {};
						entry = &node;
					}
				}
		}
		if (!entry) return {};
		Program program;
		program.start = entry;
		Node& start = *entry;
		for (auto& widget : slide.widgets)
			if (widget->type() == model::WidgetType::Algorithm)
			{
				auto& node = static_cast<Node&>(*widget);
				if (node.program == start.program && node.kind != Kind::Controller)
					program.duplicate |= node.name.empty() || !program.nodes.emplace(node.name, &node).second;
			}
		return program;
	}

	void advance(Program& program, Channels& channels, bool reset, bool step, bool run, int speed, double now)
	{
		using Node = model::AlgorithmWidget;
		using Kind = Node::Kind;
		Node& start = *program.start;
		auto& nodes = program.nodes;
		const bool duplicate = program.duplicate;
		if (reset || ((step || run) && (!start.started || start.current.empty())))
		{
			start.variables.clear(); start.lists.clear(); start.for_counters.clear(); start.returns.clear(); start.error.clear();
			start.waiting.clear(); start.breakpoint_pass.clear(); start.trace.clear(); start.trace_index = -1; start.current = start.name;
			start.started = true; start.running = false; start.next_step_time = 0.0;
		}
		if (run && !start.current.empty())
		{
			if (start.running) { start.running = false; start.started = false; start.current.clear(); }
			else start.running = speed != 0;
		}
		if (step) start.running = false;
		const int budget = step ? 1 : speed == 3 ? 256 : 1;
		for (int instruction = 0; instruction < budget && !start.current.empty() &&
			(step || (start.running && (speed == 3 || now >= start.next_step_time))); ++instruction)
		{
			// Pace continuous execution so each highlighted instruction can be seen.
			start.next_step_time = now + (speed == 1 ? 1.0 : 0.15);
			auto fail = [&](const std::string& error) { start.error = error; start.running = false; };
			model::AlgorithmExpression expression(start.variables,start.lists,[&](const std::string& name,double& out) { return channels.number(name,out); });
			auto value = [&](const std::string& operand, double& result) {
				if (!operand.empty() && operand[0] == '$' && channels.number(operand.substr(1),result)) return std::isfinite(result);
				if (auto it = start.variables.find(operand); it != start.variables.end()) { result = it->second; return true; }
				return expression.evaluate(operand,result);
			};
			auto current = nodes.find(start.current);
			if (duplicate || current == nodes.end()) fail("ALGO_BAD_LINK");
			else if (channels.active(*current->second))
			{
				Node& node = *current->second;
				auto left_value = [&](double& out) { return node.left_channel.empty() ? value(node.left,out) : channels.number(node.left_channel,out) && std::isfinite(out); };
				auto right_value = [&](double& out) { return node.right_channel.empty() ? value(node.right,out) : channels.number(node.right_channel,out) && std::isfinite(out); };
				if (node.breakpoint && !step && start.breakpoint_pass != node.name)
				{
					start.breakpoint_pass = node.name; start.running = false; break;
				}
				start.error.clear();
				if (node.kind == Kind::End) { start.current.clear(); start.running = false; }
				else if (node.kind == Kind::Start || node.kind == Kind::Function) start.current = node.next;
				else if (node.kind == Kind::Call)
				{
					auto function = nodes.find(node.otherwise);
					if (function == nodes.end() || function->second->kind != Kind::Function || nodes.find(node.next) == nodes.end() || start.returns.size() >= 128)
						fail("ALGO_BAD_LINK");
					else
					{
						double argument = 0;
						const std::string& parameter = function->second->parameter;
						if (!parameter.empty() && !value(node.argument, argument)) fail("ALGO_BAD_VALUE");
						else
						{
							if (!parameter.empty()) start.variables[parameter] = argument;
							start.returns.push_back({node.next,node.result_variable});
							start.current = node.otherwise;
						}
					}
				}
				else if (node.kind == Kind::Return)
				{
					if (start.returns.empty()) fail("ALGO_BAD_LINK");
					else
					{
						const auto& frame = start.returns.back();
						double result = 0;
						if (!frame.result.empty() && !value(node.return_value,result)) fail("ALGO_BAD_VALUE");
						else
						{
							if (!frame.result.empty()) start.variables[frame.result] = result;
							start.current = frame.next;
							start.returns.pop_back();
						}
					}
				}
				else if (node.kind == Kind::LoopEnd || node.kind == Kind::Break || node.kind == Kind::Continue)
				{
					auto loop = nodes.find(node.next);
					if (loop == nodes.end() || !node.accepts_flow(0,loop->second->kind)) fail("ALGO_BAD_LINK");
					else if (node.kind == Kind::Break)
					{
						start.for_counters.erase(node.next);
						start.current = loop->second->kind == Kind::Repeat ? loop->second->next : loop->second->otherwise;
					}
					else start.current = node.next;
				}
				else if (node.kind == Kind::Delay)
				{
					double seconds = 0;
					if (!left_value(seconds) || seconds < 0) fail("ALGO_BAD_VALUE");
					else
					{
						if (start.waiting != node.name) { start.waiting = node.name; start.wait_until = now+seconds; }
						if (now < start.wait_until) break;
						start.waiting.clear(); start.current = node.next;
					}
				}
				else if (node.kind == Kind::For)
				{
					double first = 0, last = 0, increment = 0;
					if (node.variable.empty() || !left_value(first) || !right_value(last) || !value(node.increment,increment) || increment == 0) fail("ALGO_BAD_VALUE");
					else
					{
						auto previous = start.for_counters.find(node.name);
						const double current = previous == start.for_counters.end() ? first : previous->second + increment;
						if (!std::isfinite(current) || (previous != start.for_counters.end() && current == previous->second)) fail("ALGO_BAD_VALUE");
						else if (increment > 0 ? current <= last : current >= last)
						{
							start.for_counters[node.name] = current; start.variables[node.variable] = current; start.current = node.next;
						}
						else { start.for_counters.erase(node.name); start.current = node.otherwise; }
					}
				}
				else if (node.kind == Kind::List || node.kind == Kind::Append || node.kind == Kind::ListSet)
				{
					if (node.variable.empty()) fail("ALGO_BAD_VALUE");
					else if (node.kind == Kind::List) { start.lists[node.variable].clear(); start.current = node.next; }
					else
					{
						auto list = start.lists.find(node.variable); double a = 0, b = 0;
						if (list == start.lists.end() || !left_value(a)) fail("ALGO_BAD_VALUE");
						else if (node.kind == Kind::Append)
						{
							if (list->second.size() >= 65536) fail("ALGO_BAD_VALUE");
							else { list->second.push_back(a); start.current = node.next; }
						}
						else if (a < 0 || a != std::floor(a) || a >= list->second.size() || !right_value(b)) fail("ALGO_BAD_VALUE");
						else { list->second[(size_t)a] = b; start.current = node.next; }
					}
				}
				else
				{
					double a = 0, b = 0;
					const bool left_ok = left_value(a);
					const bool right_ok = right_value(b);
					if (!left_ok || ((node.kind != Kind::Assign || node.operation != 0) && !right_ok)) fail("ALGO_BAD_VALUE");
					else if (node.kind == Kind::Assign)
					{
						double result = a;
						switch (node.operation)
						{
						case 1: result = a + b; break;
						case 2: result = a - b; break;
						case 3: result = a * b; break;
						case 4: result = b == 0 ? NAN : a / b; break;
						case 5: result = b == 0 ? NAN : std::fmod(a, b); break;
						}
						if (!std::isfinite(result) || node.variable.empty()) fail("ALGO_BAD_VALUE");
						else { start.variables[node.variable] = result; if (!node.output.empty()) channels.set_live(node.output, result); start.current = node.next; }
					}
					else
					{
						const bool comparisons[] = { a == b, a != b, a < b, a <= b, a > b, a >= b };
						if (node.kind == Kind::Wait && !comparisons[node.operation]) break;
						start.current = comparisons[node.operation] ? node.next : node.otherwise;
					}
				}
				if (node.kind != Kind::End && start.current.empty()) fail("ALGO_BAD_LINK");
				if (start.error.empty())
				{
					start.breakpoint_pass.clear();
					if (start.trace.size() >= 256) start.trace.erase(start.trace.begin());
					start.trace.push_back({node.name,start.variables}); start.trace_index = -1;
				}
			}
			else start.running = false;
		}
		for (const auto& entry : nodes) entry.second->highlighted = start.started && entry.first == start.current;
	}
}
