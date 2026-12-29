// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The cameras around a solid: driven by the mouse and the keys, or along a path

#pragma once
#include "common/camera_state.h"
#include "imgui.h"
#include <array>
#include <vector>

namespace gpu
{
	struct SolidView;

	// The cameras the mouse and the keys drive: around the solid, isometric, first person
	enum class SolidCamera { Orbit, Iso, Fps };
	// Sets `view`, whose turn, tilt and distance are the settings, as `camera` sees it after what `state` holds
	void place_camera(SolidCamera camera, CameraState& state, SolidView& view);
	// Reads the mouse and the keys into `state`, for a solid drawn `height` pixels high and placed as `view`:
	// `held` while a drag goes on, `over` while the mouse is on it
	void drive_camera(SolidCamera camera, CameraState& state, const SolidView& view, float height, bool held, bool over);
	// A step of a camera path: the eye, then the target
	using CameraStep = std::array<float, 6>;
	// Places the camera at `at` (0 to 1) of the curve through two steps or more; `eye` keeps where it is
	void camera_on_path(const std::vector<CameraStep>& steps, float at, SolidView& view, std::array<float, 3>& eye);
	// Makes the eye and the target go after what is asked in about `seconds`, kept under `key`
	void follow_camera(const void* key, float seconds, SolidView& view, std::array<float, 3>& eye);
	// A key which the camera of a clicked solid takes
	bool camera_key(SolidCamera camera, ImGuiKey key);
	// Right, up and forward of a camera which turned by `turn` (1 = a full turn) and tilts by `tilt` (0.5 is level)
	void camera_axes(float turn, float tilt, float (&r)[3][3]);
}
