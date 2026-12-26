// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "generation/engines.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace generation
{
	float hash(int x, int y, int seed)
	{
		uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 2246822519u;
		h = (h ^ (h >> 13)) * 1274126177u;
		return (float)((h ^ (h >> 16)) & 0xFFFFFF) / (float)0xFFFFFF;
	}

	float noise(float x, float y, int seed)
	{
		const float fx = std::floor(x), fy = std::floor(y);
		const int ix = (int)fx, iy = (int)fy;
		float u = x - fx, v = y - fy;
		u *= u * (3.0f - 2.0f * u), v *= v * (3.0f - 2.0f * v);
		const float top = hash(ix, iy, seed) + (hash(ix + 1, iy, seed) - hash(ix, iy, seed)) * u;
		const float bottom = hash(ix, iy + 1, seed) + (hash(ix + 1, iy + 1, seed) - hash(ix, iy + 1, seed)) * u;
		return top + (bottom - top) * v;
	}

	float fbm(float x, float y, int seed, int octaves, float gain)
	{
		float sum = 0.0f, weight = 0.0f, part = 1.0f;
		for (int n = 0; n < octaves; n++, part *= gain, x *= 2.0f, y *= 2.0f)
			sum += noise(x, y, seed + n) * part, weight += part;
		return weight > 0.0f ? sum / weight : 0.0f;
	}

	float julia(float zr, float zi, float cr, float ci, int steps)
	{
		int n = 0;
		for (; n < steps && zr * zr + zi * zi < 64.0f; n++)
		{
			const float next = zr * zr - zi * zi + cr;
			zi = 2.0f * zr * zi + ci, zr = next;
		}
		if (n == steps)
			return (float)steps;
		return std::clamp((float)n + 1.0f - std::log2(std::log2(std::max(zr * zr + zi * zi, 4.0f)) * 0.5f), 0.0f, (float)steps);
	}

	float combine(float first, float second, Operation operation, float amount)
	{
		const float value = operation == Operation::Mix ? second : operation == Operation::Multiply ? first * second
			: operation == Operation::Difference ? std::fabs(first - second) : first;
		return first + (value - first) * std::clamp(amount, 0.0f, 1.0f);
	}

	float shift(float second, float amount)
	{
		return (second - 0.5f) * std::clamp(amount, 0.0f, 1.0f) * 0.3f;
	}

	void Reaction::start(int c, int r, int s)
	{
		columns = c, rows = r, seed = s, steps = 0;
		u.assign((size_t)columns * rows, 1.0f), v.assign(u.size(), 0.0f);
		for (int drop = 0; drop < 6; drop++)
		{
			const int cx = (int)(hash(drop, 1, seed) * std::max(columns - 5, 0)), cy = (int)(hash(drop, 2, seed) * std::max(rows - 5, 0));
			for (int y = cy; y < std::min(cy + 5, rows); y++)
				for (int x = cx; x < std::min(cx + 5, columns); x++)
					u[(size_t)y * columns + x] = 0.5f, v[(size_t)y * columns + x] = 0.25f;
		}
	}

	void Reaction::step(float feed, float kill, int count)
	{
		std::vector<float> next_u(u.size()), next_v(v.size());
		for (int n = 0; n < count; n++, steps++)
		{
			for (int y = 0; y < rows; y++)
				for (int x = 0; x < columns; x++)
				{
					const size_t i = (size_t)y * columns + x;
					const size_t left = (size_t)y * columns + (x + columns - 1) % columns, right = (size_t)y * columns + (x + 1) % columns;
					const size_t up = (size_t)((y + rows - 1) % rows) * columns + x, down = (size_t)((y + 1) % rows) * columns + x;
					const float uvv = u[i] * v[i] * v[i];
					next_u[i] = u[i] + 0.2f * (u[left] + u[right] + u[up] + u[down] - 4.0f * u[i]) - uvv + feed * (1.0f - u[i]);
					next_v[i] = v[i] + 0.1f * (v[left] + v[right] + v[up] + v[down] - 4.0f * v[i]) + uvv - (feed + kill) * v[i];
				}
			u.swap(next_u), v.swap(next_v);
		}
	}

	float Terrain::path(float z) const
	{
		return (noise(z * 0.12f, 0.5f, seed + 40) - 0.5f) * 8.0f;
	}

	float Terrain::height(float x, float z) const
	{
		const int octaves = std::clamp(2 + detail / 2, 2, 7);
		const float base = fbm(x * 0.45f, z * 0.45f, seed, octaves, 0.5f);
		float h = 0.0f;
		if (shape == Shape::Mountains)
			h = base * base * 1.8f;
		else
		{
			const float off = std::fabs(x - path(z));
			auto smooth = [](float t) {
				t = std::clamp(t, 0.0f, 1.0f);
				return t * t * (3.0f - 2.0f * t);
			};
			if (shape == Shape::Valley)
				h = base * 0.45f + smooth((off - 0.3f) / 2.2f) * (0.25f + base * 0.7f);
			else
			{
				// steep walls cut in steps, then a plateau
				const float wall = smooth((off + (base - 0.5f) * 1.2f - 0.5f) / 1.3f);
				const float steps = std::floor(wall * 4.0f);
				const float terrace = (steps + smooth((wall * 4.0f - steps) * 2.0f - 0.5f)) / 4.0f;
				h = base * 0.2f + terrace * 0.75f;
			}
		}
		return std::max(h, water);
	}
}
