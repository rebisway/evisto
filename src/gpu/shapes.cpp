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

		// A point of the outline of a round shape: its distance to the axis, its height and its normal
		struct Outline { float radius, y, across, up; };

		std::vector<Vertex> lathe(const std::vector<Outline>& outline)
		{
			std::vector<Vertex> out;
			for (size_t k = 0; k + 1 < outline.size(); k++)
			{
				const Outline ends[] = { outline[k], outline[k + 1] };
				if (ends[0].radius == ends[1].radius && ends[0].y == ends[1].y)
					continue;						// an edge: only the normal changes
				const float rows = (float)(outline.size() - 1);
				grid(out, 24, 1, [&](float u, float v) {
					const Outline& p = ends[v > 0.5f];
					const float c = std::cos(2.0f * pi * u), s = std::sin(2.0f * pi * u);
					return Vertex{ { p.radius * c, p.y, p.radius * s }, { p.across * c, p.up, p.across * s }, { u, ((float)k + v) / rows } };
				});
			}
			return out;
		}

		// Two half spheres, `apart` from each other
		std::vector<Vertex> rounded(float radius, float apart)
		{
			constexpr int rows = 6;					// of a half
			std::vector<Outline> outline;
			for (int half = 0; half < 2; half++)
				for (int i = 0; i <= rows; i++)
				{
					const float angle = pi * 0.5f * ((float)i / rows + (float)half), across = std::sin(angle), up = std::cos(angle);
					outline.push_back({ radius * across, radius * up + (half ? -0.5f : 0.5f) * apart, across, up });
				}
			return lathe(outline);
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

	std::vector<Vertex> box_vertices(float width, float height, float depth)
	{
		std::vector<Vertex> out = solid_vertices(0, 1, 0, 0.0f);		// the cube, 1.5 wide
		const float size[] = { width, height, depth };
		for (Vertex& v : out)
			for (int k = 0; k < 3; k++)
				v.position[k] *= size[k] / 1.5f;
		return out;
	}

	std::vector<Vertex> sphere_vertices(float radius) { return rounded(radius, 0.0f); }

	std::vector<Vertex> capsule_vertices(float radius, float height) { return rounded(radius, std::max(height - 2.0f * radius, 0.0f)); }

	std::vector<Vertex> cylinder_vertices(float radius, float height)
	{
		const float top = 0.5f * height;
		return lathe({ { 0.0f, top, 0.0f, 1.0f }, { radius, top, 0.0f, 1.0f }, { radius, top, 1.0f, 0.0f },
			{ radius, -top, 1.0f, 0.0f }, { radius, -top, 0.0f, -1.0f }, { 0.0f, -top, 0.0f, -1.0f } });
	}

	std::vector<Vertex> skin_vertices(const Skin& skin)
	{
		// the normal of a point is the mean of those of its triangles, weighted by their areas
		std::vector<std::array<float, 3>> normals(skin.points.size());
		for (size_t t = 0; t + 2 < skin.triangles.size(); t += 3)
		{
			const auto &a = skin.points[skin.triangles[t]], &b = skin.points[skin.triangles[t + 1]], &c = skin.points[skin.triangles[t + 2]];
			float u[3], v[3];
			for (int k = 0; k < 3; k++)
				u[k] = b[k] - a[k], v[k] = c[k] - a[k];
			for (int i = 0; i < 3; i++)
			{
				auto& normal = normals[skin.triangles[t + i]];
				normal[0] += u[1] * v[2] - u[2] * v[1], normal[1] += u[2] * v[0] - u[0] * v[2], normal[2] += u[0] * v[1] - u[1] * v[0];
			}
		}
		for (auto& n : normals)
		{
			const float length = std::max(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1e-20f);
			for (float& v : n)
				v /= length;
		}
		std::vector<Vertex> out;
		out.reserve(skin.triangles.size() * (skin.thickness > 0.0f ? 2 : 1));
		auto side = [&](float way) {
			for (size_t i = 0; i < skin.triangles.size(); i++)
			{
				const size_t corner = way < 0.0f ? i / 3 * 3 + 2 - i % 3 : i;		// the back turns the other way
				const auto &at = skin.points[skin.triangles[corner]], &normal = normals[skin.triangles[corner]];
				Vertex& v = out.emplace_back();
				for (int k = 0; k < 3; k++)
					v.position[k] = at[k] + 0.5f * way * skin.thickness * normal[k], v.normal[k] = way * normal[k];
				v.uv[0] = v.uv[1] = 0.0f;
				if (!skin.uvs.empty())
					v.uv[0] = skin.uvs[corner][0], v.uv[1] = skin.uvs[corner][1];
			}
		};
		side(1.0f);
		if (skin.thickness > 0.0f)
			side(-1.0f);
		return out;
	}
}
