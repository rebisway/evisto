// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// An input of a widget: a channel, or a fixed value when none is named

#pragma once
#include "common/json.h"
#include "core/sequence.h"

namespace core
{
	struct Input
	{
		std::string channel;
		double value = 0.0;
		double read(const Context& context) const { return channel.empty() ? value : number_of(context.read(channel)); }
	};

	inline Input read_input(const json::Value& v)
	{
		return { v.type == json::Value::String ? v.string : std::string(), v.type == json::Value::Number ? v.number : 0.0 };
	}
}
