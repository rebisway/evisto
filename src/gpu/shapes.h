// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Internal to gpu/: the triangles of the solids, three vertices each

#pragma once
#include "common/skin.h"
#include "imgui_app_render.h"
#include <vector>

namespace gpu
{
	// Cube, sphere, torus or relief, `detail` from 1 to 10; `seed` and `relief` (the height) are those of the relief
	std::vector<imgui_app::render::Vertex> solid_vertices(int shape, int detail, int seed, float relief);
	// The triangles of points given by a script (x, y, z, u, v), flat shaded
	std::vector<imgui_app::render::Vertex> faceted_vertices(const std::vector<float>& points);
	// Shapes of given dimensions, around their centre; the axis of the round ones is vertical. `height` of a capsule holds its ends.
	std::vector<imgui_app::render::Vertex> box_vertices(float width, float height, float depth);
	std::vector<imgui_app::render::Vertex> sphere_vertices(float radius);
	std::vector<imgui_app::render::Vertex> capsule_vertices(float radius, float height);
	std::vector<imgui_app::render::Vertex> cylinder_vertices(float radius, float height);
	// Smooth; both sides of an open one, its thickness apart
	std::vector<imgui_app::render::Vertex> skin_vertices(const Skin& skin);
}
