// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pictures computed by a rule, without any file: fractal, noise, tiling, particles, reaction-diffusion, L-system.
// Two parameters between 0 and 1 change the picture while it is shown.

#pragma once
#include "model/widget.h"
#include "imgui.h"
#include <array>
#include <string>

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
	std::string draw_shader(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const std::string& code, std::array<float, 32> params, double time, const void* key,
		const ImTextureID* images = nullptr, int count = 0);
	float draw_generative(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key, ImTextureID image = 0);
}
