// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pictures computed by a rule, without any file: fractal, noise, tiling, particles, reaction-diffusion, L-system.
// Two parameters between 0 and 1 change the picture while it is shown.

#pragma once
#include "model/widget.h"
#include "imgui.h"
#include <array>
#include <string>
#include <vector>

namespace model
{
	class GenerativeWidget;
}

namespace view
{
	// Draws the picture, with the settings of `w`, in the screen rectangle a-b; `time` in seconds drives the animation, 0 for a still picture.
	// `key` names the widget shown, for what is kept between the frames.
	// Returns the measure of the picture, between 0 and 1.
	// GLSL of the shader of Evisto, used when a widget has none
	const char* default_shader();
	// Log of the compiler for this source; empty when it compiled, or was never drawn
	std::string shader_error(const std::string& code);
	// Draws the shader `code` into the rectangle a-b, through a picture kept under `key`; `params` are the eight vec4 it reads,
	// of which the first three floats of param[0] are its time, width and height. Returns the log of the compiler on failure.
	// With a `name`, the picture is a pass which others read, itself included: it then sees its previous picture, kept in 16-bit floats.
	// A texture read by a shader: an image, or the picture of a named pass
	struct ShaderInput
	{
		ImTextureID texture = 0;
		std::string pass;
	};
	std::string draw_shader(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const std::string& code, std::array<float, 32> params, double time, const void* key,
		const std::array<ShaderInput, 4>& inputs = {}, const std::string& name = {});
	// A solid in space seen by a camera
	struct SolidView
	{
		int shape = 0;								// cube, sphere, torus, relief
		int detail = 5, seed = 1;
		const std::vector<float>* points = nullptr;	// x, y, z of the corners, three corners per triangle; replaces `shape`
		float turn = 0.0f, tilt = 0.5f;				// in turns around the vertical; 0.5 is level, 1 sees from above
		uint32_t color = 0x6FC3F7FF, accent = 0xFFC857FF, background = 0x10151FFF;		// RGBA; color at the bottom, accent at the top
	};
	// Draws the solid into the rectangle a-b, through a picture kept under `key`; returns why it could not
	std::string draw_solid(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SolidView& view, const void* key);
	float draw_generative(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key, ImTextureID image = 0);
}
