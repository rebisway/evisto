// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Connections: rows which link a channel to a value outside the presentation

#pragma once
#include "core/widgets/source.h"
#include "core/sequence.h"

namespace core
{
	std::unique_ptr<Widget> create_connection(const json::Value& widget, const Source& source);
}
