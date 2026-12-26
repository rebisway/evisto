// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Generation engines: numbers computed by rules, without any drawing or dependency, so that a widget, a script or a
// test can use each one alone or combine them. The same settings always give the same result.

#pragma once
#ifndef _ENGINES_H
#define _ENGINES_H

#include <vector>

namespace generation
{
	// A repeatable number between 0 and 1 for a point of a grid
	float hash(int x, int y, int seed);
	// Value noise between 0 and 1, smooth between the points of the grid
	float noise(float x, float y, int seed);
	// Layers of noise, each twice as fine and `gain` times as high; between 0 and 1
	float fbm(float x, float y, int seed, int octaves, float gain);
	// Julia set of c: the number of steps before z leaves the circle of radius 2, `steps` when it stays
	// Between the steps as well, so that a picture shows no band
	float julia(float zr, float zi, float cr, float ci, int steps);

	// How the field of a second engine changes the first one. Distort moves the places where the first one is read,
	// by shift(); the others work on the two values, all between 0 and 1. `amount` 0 leaves the first one as it is.
	enum class Operation { Mix, Multiply, Difference, Distort };
	float combine(float first, float second, Operation operation, float amount);
	float shift(float second, float amount);

	// Gray-Scott reaction-diffusion on a grid that wraps around
	struct Reaction
	{
		int columns = 0, rows = 0, seed = 0, steps = 0;
		std::vector<float> u, v;

		// Fills the grid with a few drops to start from
		void start(int columns, int rows, int seed);
		void step(float feed, float kill, int count);
	};

	// A ground without end: the height of any point, computed when asked
	struct Terrain
	{
		enum class Shape { Mountains, Valley, Canyon };
		Shape shape = Shape::Mountains;
		int seed = 1;
		int detail = 5;								// 1 to 10
		float water = 0.2f;							// level of the lakes and rivers

		// Height between 0 and about 1, never under the water level
		float height(float x, float z) const;
		// The middle of the valley or of the canyon at the distance z
		float path(float z) const;
	};
}

#endif
