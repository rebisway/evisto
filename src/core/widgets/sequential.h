// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Sequential blocks: flip-flops, shift registers and binary counters. They are latched: those of a common clock
// advance by one state together.

#pragma once
#include "core/widgets/input.h"
#include "core/widgets/source.h"

namespace core
{
	std::unique_ptr<Widget> create_dynamics(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_arithmetic(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_sequential(const json::Value& widget, const Source& source);
}
