// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/initial.h"
#include "core/widgets/control.h"
#include "core/widgets/form.h"
#include "common/json.h"

namespace core
{
	std::vector<std::pair<std::string, Value>> initial_values(const json::Value& widget)
	{
		const std::string type = widget.str("type");
		const Source source{ widget, nullptr };			// no equipment: a mixer only gives its values
		std::unique_ptr<Widget> made;
		if (type == "control")
			made = create_control(widget, source);
		else if (type == "form")
			made = create_form(widget, source);
		return made ? std::move(static_cast<InitialValues&>(*made).values) : std::vector<std::pair<std::string, Value>>();
	}

	std::vector<std::string> InitialValues::outputs() const
	{
		std::vector<std::string> names;
		for (const auto& [channel, value] : values)
			names.push_back(channel);
		return names;
	}

	void InitialValues::update(Context& context, std::any&, double) const
	{
		for (const auto& [channel, value] : values)
			if (std::holds_alternative<std::monostate>(context.read(channel)))
				context.write({ channel, value, Write::Operation::Default });
	}
}
