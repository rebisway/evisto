// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "common/json.h"

namespace model
{
	enum class WireMode { Hidden, Permanent, Activity };

	// Keep the boolean values used by earlier presentations and preferences.
	inline WireMode wire_mode_from_json(const json::Value& value, WireMode fallback)
	{
		if (value.type == json::Value::Bool)
			return value.boolean ? WireMode::Permanent : WireMode::Hidden;
		if (value.type == json::Value::String && value.string == "activity")
			return WireMode::Activity;
		return fallback;
	}

	inline json::Value wire_mode_json(WireMode mode)
	{
		return mode == WireMode::Activity ? json::Value::of("activity") : json::Value::of(mode == WireMode::Permanent);
	}
}
