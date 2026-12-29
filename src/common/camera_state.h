// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <array>

// What the mouse and the keys did to the camera of a solid during the talk; not saved
struct CameraState
{
	float turn = 0.0f, tilt = 0.0f;				// added to the settings, in their units
	float zoom = 1.0f;							// multiplies the distance
	std::array<float, 3> move{};				// of the point looked at, of the camera in first person
	std::array<float, 3> eye{};					// where the first person camera was last placed
};
