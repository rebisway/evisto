// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What surrounds a widget being created

#pragma once

namespace json
{
	struct Value;
}

namespace core
{
	class ScriptRuntime;

	struct Source
	{
		const json::Value& slide;
		ScriptRuntime* scripts;					// null: scripts are not allowed to run
	};
}
