// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets which only show channels: the core gives them their place in the sequence, the view draws them

#pragma once
#include "core/widgets/source.h"
#include "core/sequence.h"

namespace core
{
	inline std::unique_ptr<Widget> create_view(const json::Value&, const Source&) { return std::make_unique<Widget>(); }
}
