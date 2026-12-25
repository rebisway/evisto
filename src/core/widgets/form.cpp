// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/form.h"
#include "core/widgets/initial.h"
#include "common/json.h"
#include <algorithm>

namespace core
{
	// A form only gives their first value to the channels of its fields; "copy" fields have no value of their own
	std::unique_ptr<Widget> create_form(const json::Value& w, const Source&)
	{
		auto form = std::make_unique<InitialValues>();
		for (const json::Value& field : w.get("fields").items)
		{
			const std::string name = field.str("name"), kind = field.str("kind", "text"), text = field.str("text");
			if (name.empty() || kind == "copy")
				continue;
			Value value;
			if (kind == "text")
				value = text;
			else if (kind == "choice")
			{
				const auto& options = field.get("options").items;
				value = text.empty() && !options.empty() ? options[0].string : text;
			}
			else if (kind == "check")
				value = field.num("value") != 0.0;
			else if (kind == "button")
				value = 0.0;
			else
			{
				const double min = field.num("min", 0.0), max = field.num("max", 100.0);
				value = std::clamp(field.num("value"), std::min(min, max), std::max(min, max));
			}
			ChannelInfo info;
			info.type = std::holds_alternative<std::string>(value) ? ChannelInfo::Type::Text
				: std::holds_alternative<bool>(value) || kind == "button" ? ChannelInfo::Type::Switch : ChannelInfo::Type::Number;
			if (kind == "button")
				info.type = ChannelInfo::Type::Number;			// it counts its presses
			else if (info.type == ChannelInfo::Type::Number)
			{
				info.ranged = true;
				info.min = std::min(field.num("min", 0.0), field.num("max", 100.0));
				info.max = std::max(field.num("min", 0.0), field.num("max", 100.0));
			}
			form->infos[name] = info;
			form->values.emplace_back(name, std::move(value));
		}
		return form;
	}
}
