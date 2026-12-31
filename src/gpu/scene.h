// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Kept meshes in one view, hiding each other

#pragma once
#include "common/skin.h"
#include "common/transform.h"
#include "gpu/passes.h"
#include "imgui.h"
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace gpu
{
	struct SceneDraw
	{
		int mesh = 0;
		std::array<float, 3> at{};
		std::array<float, 3> turn{};				// yaw, pitch and roll, in turns
		float scale = 1.0f;
		uint32_t color = 0x6FC3F7FF;				// RGBA
		std::array<float, 4> params{};				// param[3] of the own shader
		// Copies of the mesh, drawn at once, in place of the single one; at, turn and scale then place them all. The data
		// is only read by draw_scene(). Without the buffers of the graphics card (OpenGL), they are drawn one by one.
		std::optional<std::span<const Transform>> instances;
		// Copies placed by a computation: a buffer of open_buffer(), drawn where it is. Empty: none
		std::string buffer;
		int kept = 0;								// copies of upload_copies(), in place of `instances`; 0: none
		bool blend = false;							// see-through: mixed with what is behind, drawn after the rest
		bool shadow = true;							// casts one, when the scene has a light
		bool seen = true;							// false: only its shadow is there
		// Drawn in place of the mesh, as it is now; only read by draw_scene()
		std::optional<Skin> skin;
		bool pick = true;							// may be found under the pointer; never the copies of `buffer`
	};
	// What is under a place of the picture of a scene
	struct ScenePick
	{
		ImVec2 at;									// on the screen
		int draw = -1, copy = 0;					// the entry of the draws, -1: nothing; its copy
		std::array<float, 3> point{};				// where, in the scene
	};
	struct SceneView
	{
		std::vector<SceneDraw> draws;
		std::array<float, 3> eye{ 0.0f, 2.0f, -5.0f }, target{};
		float fov = 45.0f, near_at = 0.1f, far_at = 500.0f;
		std::array<ShaderInput, 4> images{};
		bool repeat = false;						// the image files go round past their edges
		std::string code;							// its own shader; empty: lit, coloured or textured
		std::string move;							// moves the vertices, see create_mesh_shader(); empty: none
		std::array<float, 3> light{ 0.40f, 0.82f, -0.41f };	// towards the sun, of length 1
		// Where the sun casts shadows: in a ball around `center`, with a picture of `size` pixels a side. Vulkan
		struct Shadow { std::array<float, 3> center{}; float radius = 0.0f; int size = 2048; };
		std::optional<Shadow> shadow;
		std::string name;							// of the pass the picture makes; empty: none
		bool shown = true;							// false: only a pass, `a` and `b` give its size
		int samples = 1;							// per pixel: 2, 4 or 8 smooth the edges, at most what the card has
		float resolution = 1.0f;					// pixels worked out along a side, for one of the rectangle; the picture is then stretched
		double time = 0.0;
		uint32_t background = 0x10151FFF;			// RGBA
		ScenePick* pick = nullptr;					// filled by draw_scene()
	};
	// The meshes of `owner` named by the draws, hiding each other; returns why it could not
	std::string draw_scene(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SceneView& view, const void* owner, const void* key);
}
