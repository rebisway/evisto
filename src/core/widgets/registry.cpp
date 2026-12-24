// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/registry.h"
#include "core/widgets/algorithm.h"
#include "core/widgets/control.h"
#include "core/widgets/form.h"
#include "core/widgets/gear.h"
#include "core/widgets/oscillator.h"
#include "core/widgets/script.h"
#include "core/widgets/table.h"

namespace core
{
	std::unique_ptr<Widget> create(const json::Value& w, const json::Value& slide, Loaded& out)
	{
		// one line per kind: "type", or "block/kind"; no factory: see create_programs()
		using Factory = std::unique_ptr<Widget> (*)(const json::Value&, const Source&);
		static const std::map<std::string, Factory> registry = {
			{ "algorithm", nullptr },
			{ "block/logic", create_logic },
			{ "block/pendulum", create_oscillator },
			{ "block/spring", create_oscillator },
			{ "control", create_control },
			{ "form", create_form },
			{ "gear", create_gear },
			{ "script", create_script },
			{ "truth_table", create_table } };
		const std::string type = w.str("type"), key = type == "block" ? type + "/" + w.str("kind") : type;
		const auto it = registry.find(key);
		if (it != registry.end() && !it->second)
			return nullptr;
		std::unique_ptr<Widget> widget = it == registry.end() ? nullptr : it->second(w, { slide, out.scripts });
		if (!widget)
		{
			// it keeps its place in the sequence, without behaviour
			++out.ignored[key];
			widget = std::make_unique<Widget>();
		}
		widget->enabled = w.str("enabled_if");
		return widget;
	}

	void create_programs(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out)
	{
		add_algorithms(slide, number, names, out);
	}
}
