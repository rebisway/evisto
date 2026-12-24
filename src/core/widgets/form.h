// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Forms

#pragma once
#include "core/widgets/source.h"
#include "core/sequence.h"

namespace json
{
	struct Value;
}

namespace core
{
	std::unique_ptr<Widget> create_form(const json::Value& widget, const Source& source);
}
