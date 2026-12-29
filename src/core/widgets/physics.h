// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A scene of rigid bodies: fills a world, drives it with channels and publishes what it gives

#pragma once
#include "core/sequence.h"

namespace json
{
	struct Value;
}

namespace core
{
	struct Source;

	std::unique_ptr<Widget> create_physics(const json::Value& widget, const Source& source);
}
