// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A widget which the user operates: the view writes its channels, and the widget gives them their first value

#pragma once
#include "core/sequence.h"
#include <utility>

namespace json
{
	struct Value;
}

namespace core
{
	struct InitialValues : Widget
	{
		std::vector<std::pair<std::string, Value>> values;		// channel, first value
		ChannelInfos infos;										// type and range of those channels
		void describe(ChannelInfos& out) const override;
		bool continuous() const override { return true; }
		std::vector<std::string> outputs() const override;
		void update(Context& context, std::any& state, double dt) const override;
	};

	// The channels of a form or of a control and their first value, for the application which writes them itself
	std::vector<std::pair<std::string, Value>> initial_values(const json::Value& widget);
}
