// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/grafcet.h"
#include "model/formula.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>

namespace core
{
	namespace
	{
		// Values of AlgorithmWidget::Kind, as saved
		constexpr int controller_kind = 6, step_kind = 21, transition_kind = 22, action_kind = 23;

		struct Node
		{
			int kind = 0, operation = 0;	// step: 1 = initial; action: 0 while active, 1 set, 2 reset
			std::string name, receptivity, delay, output, enabled;
			std::vector<std::string> next;
		};

		// "a, b" as names
		std::vector<std::string> names_of(const std::string& list)
		{
			std::vector<std::string> out;
			std::string name;
			for (const char c : list + ",")
				if (c == ',')
				{
					if (!name.empty())
						out.push_back(name);
					name.clear();
				}
				else if (!std::isspace((unsigned char)c))
					name += c;
			return out;
		}

		bool has(const std::vector<std::string>& list, const std::string& name) { return std::find(list.begin(), list.end(), name) != list.end(); }

		struct Chart : Widget
		{
			std::string program;
			std::vector<Node> nodes;

			struct Memory
			{
				bool started = false;
				std::map<std::string, double> active;	// steps, with the time of their activation
			};

			// The receptivity, the names in it read from the channels
			bool holds_text(Context& context, const std::string& text) const
			{
				model::formula::Names values;
				for (size_t i = 0; i < text.size();)
				{
					if (!std::isalpha((unsigned char)text[i]) && text[i] != '_')
					{
						i++;
						continue;
					}
					size_t end = i;
					while (end < text.size() && (std::isalnum((unsigned char)text[end]) || text[end] == '_'))
						end++;
					const std::string name = text.substr(i, end - i);
					if (const Value v = context.read(name); !std::holds_alternative<std::monostate>(v))
						values.emplace_back(name, number_of(v));
					else if (end >= text.size() || text[end] != '(')
						values.emplace_back(name, 0.0);		// a channel nobody wrote yet
					i = end;
				}
				double result = 0.0;
				return model::formula::evaluate(text, values, result) && result != 0.0;
			}

			Flow run(Context& context) const override
			{
				std::any& kept = context.memory(this);
				if (!kept.has_value())
					kept = Memory{};
				Memory& memory = *std::any_cast<Memory>(&kept);
				const double now = context.elapsed();
				std::map<std::string, double> next = memory.active;
				std::vector<std::string> entered;
				if (!memory.started)
				{
					memory.started = true;
					for (const Node& n : nodes)
						if (n.kind == step_kind && n.operation == 1)
							next[n.name] = now, entered.push_back(n.name);
				}
				else
				{
					std::vector<std::string> left;
					// all judged on the same situation
					for (const Node& t : nodes)
					{
						if (t.kind != transition_kind || !context.holds(t.enabled))
							continue;
						std::vector<std::string> before;
						bool ready = true;
						for (const Node& s : nodes)
							if (s.kind == step_kind && has(s.next, t.name))
							{
								before.push_back(s.name);
								const auto at = memory.active.find(s.name);
								ready = ready && at != memory.active.end() && now - at->second >= std::atof(t.delay.c_str());
							}
						if (!ready || before.empty() || !holds_text(context, t.receptivity))
							continue;
						left.insert(left.end(), before.begin(), before.end());
						entered.insert(entered.end(), t.next.begin(), t.next.end());
					}
					for (const std::string& name : left)
						next.erase(name);
					for (const std::string& name : entered)
						next[name] = now;		// a step both left and entered stays active
				}
				memory.active = std::move(next);
				std::map<std::string, bool> continuous;
				for (const Node& s : nodes)
				{
					if (s.kind != step_kind)
						continue;
					const bool active = memory.active.count(s.name) > 0;
					context.write({ program + "." + s.name, active ? 1.0 : 0.0 });
					for (const Node& a : nodes)
					{
						if (a.kind != action_kind || a.output.empty() || !has(s.next, a.name))
							continue;
						if (a.operation == 0)
							continuous[a.output] = continuous[a.output] || active;
						else if (has(entered, s.name))
							context.write({ a.output, a.operation == 1 ? 1.0 : 0.0 });
					}
				}
				for (const auto& [channel, on] : continuous)
					context.write({ channel, on ? 1.0 : 0.0 });
				return { Flow::Kind::Wait, {} };
			}
		};
	}

	void add_grafcets(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out)
	{
		std::map<std::string, std::unique_ptr<Chart>> charts;
		std::map<std::string, std::vector<Place>> places, controllers;
		int index = 0;
		for (const json::Value& w : slide.get("widgets").items)
		{
			const Place place{ number - 1, index++ };
			if (w.str("type") != "algorithm")
				continue;
			const int kind = (int)w.num("kind");
			const std::string program = w.str("program", "main");
			if (kind == controller_kind)
				controllers[program].push_back(place);
			if (kind < step_kind || kind > action_kind)
				continue;
			auto& chart = charts[program];
			if (!chart)
				chart = std::make_unique<Chart>();
			chart->nodes.push_back({ kind, (int)w.num("operation"), w.str("name", "start"), w.str("left", "1"), w.str("right", "0"),
				w.str("output"), w.str("enabled_if"), names_of(w.str("next")) });
			places[program].push_back(place);
		}
		for (auto& [program, chart] : charts)
		{
			std::string name = program;
			for (int i = 2; !names.insert(name).second; i++)
				name = program + "#" + std::to_string(number) + "." + std::to_string(i);
			chart->program = program;
			Program built{ name, std::make_unique<Sequence>() };
			built.places = places[program];
			// without a run control, the grafcet runs by itself
			if (!controllers[program].empty())
			{
				built.control = { name, 3 };
				built.places.insert(built.places.end(), controllers[program].begin(), controllers[program].end());
			}
			built.sequence->add(std::move(*chart), name);
			out.programs.push_back(std::move(built));
		}
	}
}
