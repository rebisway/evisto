// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What surrounds a widget being created

#pragma once
#include <compare>
#include <string>

namespace json
{
	struct Value;
}

namespace physics
{
	class Worlds;
}

namespace core
{
	class ScriptRuntime;
	class Devices;

	// Where a widget is in the presentation, both from 0
	struct Place
	{
		int slide = 0, widget = 0;
		auto operator<=>(const Place&) const = default;
	};

	struct Source
	{
		const json::Value& slide;
		ScriptRuntime* scripts;					// null: scripts are not allowed to run
		Devices* devices = nullptr;				// null: the equipment is not driven
		Place place = {};
		std::string folder = {};					// of the presentation; empty: no file is read or written
		physics::Worlds* worlds = nullptr;		// null: no physics
	};
}
