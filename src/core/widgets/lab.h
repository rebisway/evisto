// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Laboratory blocks: electric circuit, motor, sensor, Grafcet, mechanisms, three-state logic and MIDI tools

#pragma once
#include "core/widgets/input.h"
#include "core/widgets/source.h"

namespace core
{
	std::unique_ptr<Widget> create_lab(const json::Value& widget, const Source& source);
}
