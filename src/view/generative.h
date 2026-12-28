// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pictures computed by a rule, without any file: fractal, noise, tiling, particles, reaction-diffusion, L-system.
// Two parameters between 0 and 1 change the picture while it is shown.

#pragma once
#include "model/widgets/generative.h"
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
	// The values of the last picture of the pass `name` at places (u, v), 0 to 1 from the top left, four per place.
	// False when no pass of this name is shown
	bool read_pass(const std::string& name, const std::vector<std::array<float, 2>>& places, std::vector<std::array<float, 4>>& values);
	std::string draw_shader(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const std::string& code, std::array<float, 32> params, double time, const void* key,
		const std::array<ShaderInput, 4>& inputs = {}, const std::string& name = {});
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
		uint32_t color = 0x6FC3F7FF, accent = 0xFFC857FF, background = 0x10151FFF;		// RGBA; color at the bottom, accent at the top
	};
	// Draws the solid into the rectangle a-b, through a picture kept under `key`; returns why it could not
	// The cameras the mouse and the keys drive: around the solid, isometric, first person
	enum class SolidCamera { Orbit, Iso, Fps };
	// Sets `view`, whose turn, tilt and distance are the settings, as `camera` sees it after what `state` holds
	void place_camera(SolidCamera camera, model::CameraState& state, SolidView& view);
	// Reads the mouse and the keys into `state`, for a solid drawn `height` pixels high and placed as `view`:
	// `held` while a drag goes on, `over` while the mouse is on it
	void drive_camera(SolidCamera camera, model::CameraState& state, const SolidView& view, float height, bool held, bool over);
	// A step of a camera path: the eye, then the target
	using CameraStep = std::array<float, 6>;
	// Places the camera at `at` (0 to 1) of the curve through two steps or more; `eye` keeps where it is
	void camera_on_path(const std::vector<CameraStep>& steps, float at, SolidView& view, std::array<float, 3>& eye);
	// Makes the eye and the target go after what is asked in about `seconds`, kept under `key`
	void follow_camera(const void* key, float seconds, SolidView& view, std::array<float, 3>& eye);
	// A key which the camera of a clicked solid takes
	bool camera_key(SolidCamera camera, ImGuiKey key);
	const char* default_solid_shader();
	std::string draw_solid(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SolidView& view, const void* key);
	// ---- Persistent meshes and scenes ----

	// Geometry kept on the graphics card for `owner` (a script): eight floats per corner (position, normal, uv), three
	// corners per triangle. 0 when it cannot be kept
	int upload_mesh(const void* owner, const std::vector<float>& corners);
	// New geometry under the same number; the old one stays when this one cannot be made
	bool update_mesh(const void* owner, int mesh, const std::vector<float>& corners);
	bool release_mesh(const void* owner, int mesh);
	// All those of an owner; nullptr: of everyone
	void release_meshes(const void* owner);
	int owned_meshes(const void* owner);

	struct SceneDraw
	{
		int mesh = 0;
		std::array<float, 3> at{};
		std::array<float, 3> turn{};				// yaw, pitch and roll, in turns
		float scale = 1.0f;
		uint32_t color = 0x6FC3F7FF;				// RGBA
		std::array<float, 4> params{};				// param[3] of the own shader
	};
	struct SceneView
	{
		std::vector<SceneDraw> draws;
		std::array<float, 3> eye{ 0.0f, 2.0f, -5.0f }, target{};
		float fov = 45.0f, near_at = 0.1f, far_at = 500.0f;
		std::array<ShaderInput, 4> images{};
		std::string code;							// its own shader; empty: lit, coloured or textured
		std::string name;							// of the pass the picture makes; empty: none
		double time = 0.0;
		uint32_t background = 0x10151FFF;			// RGBA
	};
	// The meshes of `owner` named by the draws, hiding each other; returns why it could not
	std::string draw_scene(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SceneView& view, const void* owner, const void* key);

	float draw_generative(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key, ImTextureID image = 0);
}
