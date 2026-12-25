// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The one place which knows the kinds of widgets: neither the engine nor the loader does

#pragma once
#include "core/load.h"
#include "core/widgets/source.h"

namespace json
{
	struct Value;
}

namespace core
{
	// The behaviour of a widget of a slide; a plain Widget, counted as ignored, when its kind has none; null when the
	// kind is read for the whole slide
	std::unique_ptr<Widget> create(const json::Value& widget, const json::Value& slide, Place place, Loaded& out);
	// What belongs to the presentation and not to a slide
	void create_shared(const json::Value& presentation, Loaded& out, Sequence& all);
	// The kinds made of several widgets of a slide
	void create_programs(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out);
}
