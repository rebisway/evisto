// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/initial.h"

namespace core
{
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
