// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/shapes.h"
#include "generation/engines.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace gpu
{
	using imgui_app::render::Vertex;

	namespace
	{
		constexpr float pi = 3.14159265f;

		// A surface (u, v) -> vertex cut into columns x rows squares
		template<class Surface> void grid(std::vector<Vertex>& out, int columns, int rows, Surface at)
		{
			for (int i = 0; i < columns; i++)
				for (int j = 0; j < rows; j++)
				{
					const float u0 = (float)i / columns, u1 = (float)(i + 1) / columns, v0 = (float)j / rows, v1 = (float)(j + 1) / rows;
					out.insert(out.end(), { at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v0), at(u1, v1), at(u0, v1) });
				}
		}
	}

	std::vector<Vertex> solid_vertices(int shape, int detail, int seed, float relief)
	{
		std::vector<Vertex> out;
		const float turn = 2.0f * pi;
		if (shape == 0)
			for (int face = 0; face < 6; face++)
				grid(out, 1, 1, [face](float u, float v) {
					const int axis = face / 2;
					Vertex s{};
					s.normal[axis] = face % 2 ? 1.0f : -1.0f;
					s.position[axis] = 0.75f * s.normal[axis];
					s.position[(axis + 1) % 3] = 1.5f * (u - 0.5f);
					s.position[(axis + 2) % 3] = 1.5f * (v - 0.5f);
					// an image stands upright on the sides
					const float x = s.position[0] / 1.5f, y = s.position[1] / 1.5f, z = s.position[2] / 1.5f, way = s.normal[axis];
					s.uv[0] = 0.5f + (axis == 0 ? -way * z : axis == 2 ? way * x : x);
					s.uv[1] = 0.5f + (axis == 1 ? way * z : -y);
					return s;
				});
		else if (shape == 1)
			grid(out, 8 * detail, 4 * detail, [turn](float u, float v) {
				const float ring = std::sin(pi * v);
				const float n[3] = { ring * std::cos(turn * u), std::cos(pi * v), ring * std::sin(turn * u) };
				return Vertex{ { n[0], n[1], n[2] }, { n[0], n[1], n[2] }, { u, v } };
			});
		else if (shape == 2)
			grid(out, 10 * detail, 5 * detail, [turn](float u, float v) {
				const float c = std::cos(turn * u), s = std::sin(turn * u), cv = std::cos(turn * v), sv = std::sin(turn * v);
				return Vertex{ { (0.8f + 0.35f * cv) * c, 0.35f * sv, (0.8f + 0.35f * cv) * s }, { cv * c, sv, cv * s }, { u, v } };
			});
		else
		{
			generation::Terrain ground;
			ground.seed = seed, ground.detail = detail, ground.water = 0.2f;
			auto height = [&](float u, float v) { return (ground.height(6.0f * u, 6.0f * v) - 0.3f) * relief; };
			grid(out, 16 * detail, 16 * detail, [&](float u, float v) {
				const float e = 0.005f, width = 2.6f, y = height(u, v);
				Vertex s{ { width * (u - 0.5f), y, width * (v - 0.5f) }, { height(u - e, v) - height(u + e, v), 2.0f * e * width, height(u, v - e) - height(u, v + e) }, { u, v } };
				return s;
			});
		}
		return out;
	}

	std::vector<Vertex> faceted_vertices(const std::vector<float>& points)
	{
		float low[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, high[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
		for (size_t i = 0; i < points.size(); i++)
			if (i % 5 < 3)
				low[i % 5] = std::min(low[i % 5], points[i]), high[i % 5] = std::max(high[i % 5], points[i]);
		std::vector<Vertex> out(points.size() / 15 * 3);
		for (size_t i = 0; i < out.size(); i += 3)
		{
			const float* p = &points[i * 5];
			const float u[3] = { p[5] - p[0], p[6] - p[1], p[7] - p[2] }, v[3] = { p[10] - p[0], p[11] - p[1], p[12] - p[2] };
			float n[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
			// towards the outside, taken as away from the origin
			const bool inward = n[0] * (p[0] + p[5] + p[10]) + n[1] * (p[1] + p[6] + p[11]) + n[2] * (p[2] + p[7] + p[12]) < 0.0f;
			for (int c = 0; c < 3; c++)
			{
				const float* q = p + c * 5;
				Vertex& s = out[i + c];
				for (int k = 0; k < 3; k++)
					s.position[k] = q[k], s.normal[k] = inward ? -n[k] : n[k];
				s.uv[0] = q[3], s.uv[1] = q[4];
				if (q[3] < 0.0f)				// none given: seen from above
					s.uv[0] = (q[0] - low[0]) / std::max(high[0] - low[0], 0.001f), s.uv[1] = (q[2] - low[2]) / std::max(high[2] - low[2], 0.001f);
			}
		}
		return out;
	}
}
