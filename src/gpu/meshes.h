// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Meshes kept on the graphics card from a frame to the next, each one for its owner (a script, a widget)

#pragma once
#include "common/transform.h"
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace gpu
{
	// Geometry kept on the graphics card for `owner` (a script, a widget): eight floats per vertex (position, normal, uv), then
	// three indices per triangle; without indices, three vertices per triangle. 0 when it cannot be kept
	int upload_mesh(const void* owner, const std::vector<float>& vertices, const std::vector<uint32_t>& indices);
	// The same for a basic shape around its centre, its axis vertical. Sphere: a radius; capsule and cylinder: a radius
	// and the whole height
	enum class Shape { Box, Sphere, Capsule, Cylinder };
	int upload_shape(const void* owner, Shape shape, float a, float b = 0.0f, float c = 0.0f);
	// New geometry under the same number; the old one stays when this one cannot be made
	bool update_mesh(const void* owner, int mesh, const std::vector<float>& vertices, const std::vector<uint32_t>& indices);
	bool release_mesh(const void* owner, int mesh);
	// All those of an owner, with its copies; nullptr: of everyone
	void release_meshes(const void* owner);
	int owned_meshes(const void* owner);
	// The corners of a kept mesh, to find what is under the pointer, and a sphere around them
	struct MeshPoints
	{
		std::vector<std::array<float, 3>> corners;	// three per triangle
		std::array<float, 3> center{};
		float radius = 0.0f;
	};
	const MeshPoints* find_points(const void* owner, int mesh);
	// The mesh of the drawing layer (imgui_app::render::Mesh); 0 when `owner` has none under this number
	std::uintptr_t find_mesh(const void* owner, int mesh);

	// Copies kept from a frame to the next, to draw a mesh many times without sending their places again. 0 when they cannot be kept
	int upload_copies(const void* owner, std::vector<Transform> copies);
	bool update_copies(const void* owner, int copies, std::vector<Transform> places);
	bool release_copies(const void* owner, int copies);
	// Their places, and their buffer (imgui_app::render::Instances), 0 where the graphics API has none; false when `owner` has none
	// under this number
	bool find_copies(const void* owner, int copies, std::span<const Transform>& places, std::uintptr_t& buffer);
}
