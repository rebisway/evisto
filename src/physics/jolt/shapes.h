// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Jolt shapes out of the descriptions

#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <string>

namespace physics
{
	struct Shape;

	// Null when it cannot be made; `error` then says why
	JPH::ShapeRefC make_shape(const Shape& shape, std::string& error);
	JPH::ShapeRefC scale_shape(const JPH::ShapeRefC& shape, float scale, std::string& error);
}
