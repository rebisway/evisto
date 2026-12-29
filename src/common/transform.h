// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The place of an object in space: what a simulation computes, and what the graphics card reads for each copy of a mesh

#pragma once

struct Transform
{
	float at[3] = {}, scale = 1.0f;
	float turn[4] = { 0.0f, 0.0f, 0.0f, 1.0f };		// unit quaternion x, y, z, w
};
static_assert(sizeof(Transform) == 8 * sizeof(float));
