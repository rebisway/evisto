// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The picture of a physics widget

#pragma once
#include "gpu/solid.h"
#include "imgui.h"
#include <functional>
#include <span>
#include <string>

struct CameraState;
struct Transform;

namespace model
{
	class PhysicsWidget;
}

namespace view
{
	// Its settings, as the cameras of a solid read them
	gpu::SolidView physics_camera(const model::PhysicsWidget& w);
	// Places of the copies of a body in a world; empty: not simulated, the body is then drawn where it starts
	using BodyPlaces = std::function<std::span<const Transform>(const std::string& world, const std::string& body)>;
	// `own_shader` false: the shader of Evisto takes the place of its own. Returns why it could not
	std::string draw_physics(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::PhysicsWidget& w, const BodyPlaces& places, bool own_shader);
}
