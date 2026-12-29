// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// One solid in space, seen by a camera: a basic shape or the triangles of a script, with its copies

#pragma once
#include "gpu/passes.h"
#include "imgui.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gpu
{
	// What is under a place of the picture of a solid
	struct SolidPick
	{
		ImVec2 at;									// on the screen
		int instance = -1;							// the copy hit, 0 without instances; -1: nothing
		std::array<float, 3> point{};				// where, in the space of the solid
	};

	// A solid in space seen by a camera
	struct SolidView
	{
		int shape = 0;								// cube, sphere, torus, relief
		int detail = 5, seed = 1;
		const std::vector<float>* points = nullptr;	// x, y, z, u, v of the corners, three corners per triangle; replaces `shape`
		// (u < 0: the corner has no uv of its own, the image is then laid from above)
		float turn = 0.0f, tilt = 0.5f;				// in turns around the vertical; 0.5 is level, 1 sees from above
		float distance = 4.0f, fov = 45.0f;			// of the camera from `target`; its field of view in degrees
		std::array<float, 3> target{};				// what the camera looks at
		const std::array<float, 3>* eye = nullptr;	// where the camera is; replaces turn, tilt and distance
		bool ortho = false;							// no perspective
		const std::vector<float>* instances = nullptr;	// x, y, z, scale, turn of each copy of the solid
		SolidPick* pick = nullptr;					// filled by draw_solid()
		std::array<ShaderInput, 4> images{};		// image0 to image3; image0 is laid on the solid by the standard shader
		std::string name;							// of the pass the picture makes, for shaders to read; empty: none
		std::string code;							// its own shader; empty: lit, coloured or textured
		std::array<float, 4> params{};				// param[3] of `code`
		double time = 0.0;							// param[0].w of `code`
		int samples = 1;							// per pixel: 2, 4 or 8 smooth the edges, at most what the card has
		uint32_t color = 0x6FC3F7FF, accent = 0xFFC857FF, background = 0x10151FFF;		// RGBA; color at the bottom, accent at the top
	};
	// GLSL of the shader of Evisto for the solids and the scenes
	const char* default_solid_shader();
	// Draws the solid into the rectangle a-b, through a picture kept under `key`; returns why it could not
	std::string draw_solid(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SolidView& view, const void* key);
}
