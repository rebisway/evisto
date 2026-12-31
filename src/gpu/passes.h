// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pictures drawn by a fragment shader, and the passes: pictures with a name, which other shaders read

#pragma once
#include "imgui.h"
#include <array>
#include <string>
#include <vector>

namespace gpu
{
	// GLSL of the shader of Evisto, used when a widget has none
	const char* default_shader();
	// Log of the compiler for this source, of a picture or of a mesh; empty when it compiled, or was never drawn
	std::string shader_error(const std::string& code);
	// A texture read by a shader: an image, or the picture of a named pass
	struct ShaderInput
	{
		ImTextureID texture = 0;
		std::string pass;
	};
	// Draws the shader `code` into the rectangle a-b, through a picture kept under `key`; `params` are the eight vec4 it reads,
	// of which the first three floats of param[0] are its time, width and height. Returns the log of the compiler on failure.
	// With a `name`, the picture is a pass which others read, itself included: it then sees its previous picture, kept in 16-bit floats.
	std::string draw_shader(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const std::string& code, std::array<float, 32> params, double time, const void* key,
		const std::array<ShaderInput, 4>& inputs = {}, const std::string& name = {}, bool repeat = false);
	// The values of the last picture of the pass `name` at places (u, v), 0 to 1 from the top left, four per place.
	// False when no pass of this name is shown
	bool read_pass(const std::string& name, const std::vector<std::array<float, 2>>& places, std::vector<std::array<float, 4>>& values);
	// The last picture of a pass as a texture, with its corners and its size in the proportions of its place. False when there is none
	struct PassTexture { ImTextureID texture = 0; ImVec2 uv0, uv1; int width = 0, height = 0; };
	bool find_pass(const std::string& name, PassTexture& out);
	// The same as RGBA bytes, rows from the top, opaque
	bool copy_pass(const std::string& name, std::vector<unsigned char>& rgba, int& width, int& height);
	// Milliseconds the graphics card spent on the last picture of a pass; without a name, on those of all the shaders and scenes shown
	float card_time(const std::string& name);
}
