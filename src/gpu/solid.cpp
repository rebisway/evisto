// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/solid.h"
#include "gpu/camera.h"
#include "gpu/pictures.h"
#include "gpu/shapes.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <map>
#include <utility>

namespace gpu
{
	using imgui_app::render::Vertex;

	namespace
	{
		constexpr float pi = 3.14159265f;

		constexpr const char* solid_shader = R"(vec4 shade(vec3 position, vec3 normal, vec2 uv)
{
    float light = max(dot(normalize(normal), param[0].xyz), 0.0) * sunlight();
    // param[3].x: an image; else a colour by the height, from param[1].w over 1 / param[2].w
    vec3 c = param[3].x > 0.5 ? texture(image0, uv).rgb
        : mix(param[1].rgb, param[2].rgb, clamp((position.y - param[1].w) * param[2].w, 0.0, 1.0));
    return vec4(c * (0.25 + 0.75 * light), 1.0 - param[3].y);
}
)";

		// FNV-1a of what makes a mesh
		uint64_t mesh_id(const SolidView& view)
		{
			uint64_t hash = 14695981039346656037ull;
			auto add = [&hash](const void* data, size_t size) {
				for (size_t i = 0; i < size; i++)
					hash = (hash ^ ((const unsigned char*)data)[i]) * 1099511628211ull;
			};
			if (view.points)
				add(view.points->data(), view.points->size() * sizeof(float));
			else
			{
				const int made[] = { view.shape, view.detail, view.shape == 3 ? view.seed : 0 };
				add(made, sizeof(made));
			}
			if (view.instances)
				add(view.instances->data(), view.instances->size() * sizeof(float));
			return hash;
		}
	}

	const char* default_solid_shader() { return solid_shader; }

	// The nearest triangle of the copies which the ray crosses (Moller-Trumbore)
	static void hit(const std::vector<imgui_app::render::Vertex>& vertices, const std::vector<float>* instances, const float* origin, const float* direction, SolidPick& pick)
	{
		static const float alone[5] = { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
		const int copies = instances && !instances->empty() ? (int)(instances->size() / 5) : 1;
		float nearest = FLT_MAX;
		auto cross = [](const float* u, const float* v, float* out) {
			out[0] = u[1] * v[2] - u[2] * v[1], out[1] = u[2] * v[0] - u[0] * v[2], out[2] = u[0] * v[1] - u[1] * v[0];
		};
		auto dot = [](const float* u, const float* v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
		for (int i = 0; i < copies; i++)
		{
			const float* at = instances && !instances->empty() ? &(*instances)[(size_t)i * 5] : alone;
			if (at[3] == 0.0f)
				continue;
			// the ray as the copy sees it: moved, turned back, scaled; distances along it stay the same
			const float c = std::cos(2.0f * pi * at[4]), s = std::sin(2.0f * pi * at[4]);
			const float o[3] = { origin[0] - at[0], origin[1] - at[1], origin[2] - at[2] };
			const float from[3] = { (c * o[0] - s * o[2]) / at[3], o[1] / at[3], (s * o[0] + c * o[2]) / at[3] };
			const float way[3] = { (c * direction[0] - s * direction[2]) / at[3], direction[1] / at[3], (s * direction[0] + c * direction[2]) / at[3] };
			for (size_t v = 0; v + 2 < vertices.size(); v += 3)
			{
				const float* a = vertices[v].position;
				float e1[3], e2[3], t[3], p[3], q[3];
				for (int k = 0; k < 3; k++)
					e1[k] = vertices[v + 1].position[k] - a[k], e2[k] = vertices[v + 2].position[k] - a[k], t[k] = from[k] - a[k];
				cross(way, e2, p);
				const float det = dot(e1, p);
				if (std::fabs(det) < 1e-9f)
					continue;
				const float u = dot(t, p) / det;
				cross(t, e1, q);
				const float w = dot(way, q) / det, distance = dot(e2, q) / det;
				if (u < 0.0f || w < 0.0f || u + w > 1.0f || distance <= 0.0f || distance >= nearest)
					continue;
				nearest = distance, pick.instance = i;
				for (int k = 0; k < 3; k++)
					pick.point[k] = origin[k] + direction[k] * distance;
			}
		}
	}

	std::string draw_solid(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SolidView& view, const void* key)
	{
		const Compiled& compiled = mesh_shader(view.code.empty() ? solid_shader : view.code);
		const imgui_app::render::Shader shader = compiled.shader;
		struct Mesh
		{
			imgui_app::render::Mesh mesh = 0;
			float low = 0.0f, high = 1.0f;			// its heights
			std::vector<Vertex> vertices;			// kept to find what a click hits
		};
		static std::map<uint64_t, Mesh> meshes;
		const uint64_t id = mesh_id(view);
		if (meshes.size() > 64)
		{
			for (const auto& [old, made] : meshes)
				imgui_app::render::destroy_mesh(made.mesh);
			meshes.clear();
		}
		Mesh& made = meshes[id];
		if (!made.mesh)
		{
			std::vector<Vertex> vertices = view.points ? faceted_vertices(*view.points) : solid_vertices(view.shape, std::clamp(view.detail, 1, 10), view.seed, 0.9f);
			made.low = FLT_MAX, made.high = -FLT_MAX;
			for (const Vertex& v : vertices)
				made.low = std::min(made.low, v.position[1]), made.high = std::max(made.high, v.position[1]);
			const int copies = view.instances ? (int)(view.instances->size() / 5) : 0;
			if (vertices.size() * (size_t)std::max(copies, 1) > 5000000)
				return "too many instances for this shape: lower the detail";
			std::vector<imgui_app::render::Instance> instances((size_t)copies);
			for (int i = 0; i < copies; i++)
			{
				const float* from = &(*view.instances)[(size_t)i * 5];		// x, y, z, scale, turn around the vertical
				instances[i] = { { from[0], from[1], from[2] }, from[3], { 0.0f, std::sin(pi * from[4]), 0.0f, std::cos(pi * from[4]) } };
			}
			if (copies)
			{
				// the colour goes over the heights of all the copies
				float low = FLT_MAX, high = -FLT_MAX;
				for (int i = 0; i < copies; i++)
				{
					low = std::min(low, instances[i].at[1] + instances[i].scale * made.low);
					high = std::max(high, instances[i].at[1] + instances[i].scale * made.high);
				}
				made.low = low, made.high = high;
			}
			made.mesh = imgui_app::render::create_mesh(vertices.data(), (int)vertices.size(), instances.data(), copies);
			made.vertices = std::move(vertices);
		}
		const imgui_app::render::Mesh mesh = made.mesh;

		auto step = [](float v) { return std::clamp(((int)v + 63) / 64 * 64, 64, 1024); };
		const int width = step(b.x - a.x), height = step(b.y - a.y), frame = ImGui::GetFrameCount();
		Picture& s = pictures[{ key, width, height }];
		s.used = frame;
		if (!shader || !mesh)
			return compiled.error.empty() ? "3D is not available" : compiled.error;

		// the camera: `r` holds its right, up and forward directions, `move` the origin seen from it
		float r[3][3], move[3];
		float distance = std::max(view.distance, 0.1f);
		if (view.eye)
		{
			auto unit = [](float* v) {
				const float length = std::max(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), 1e-6f);
				v[0] /= length, v[1] /= length, v[2] /= length;
			};
			float* f = r[2];
			for (int k = 0; k < 3; k++)
				f[k] = view.target[k] - (*view.eye)[k];
			unit(f);
			// right = vertical x forward, any level direction when looking straight down
			r[0][0] = f[2], r[0][1] = 0.0f, r[0][2] = -f[0];
			if (std::fabs(f[0]) + std::fabs(f[2]) < 1e-5f)
				r[0][0] = 1.0f;
			unit(r[0]);
			r[1][0] = f[1] * r[0][2] - f[2] * r[0][1], r[1][1] = f[2] * r[0][0] - f[0] * r[0][2], r[1][2] = f[0] * r[0][1] - f[1] * r[0][0];
			for (int i = 0; i < 3; i++)
				move[i] = -(r[i][0] * (*view.eye)[0] + r[i][1] * (*view.eye)[1] + r[i][2] * (*view.eye)[2]);
		}
		else
		{
			camera_axes(view.turn, view.tilt, r);
			for (int i = 0; i < 3; i++)
				move[i] = (i == 2 ? distance : 0.0f) - (r[i][0] * view.target[0] + r[i][1] * view.target[1] + r[i][2] * view.target[2]);
		}
		// perspective: y of clip space goes down
		const float focal = 1.0f / std::tan(std::clamp(view.fov, 10.0f, 120.0f) * pi / 360.0f);
		const float near_at = 0.3f, far_at = 100.0f, depth = far_at / (far_at - near_at);
		const float aspect = (b.x - a.x) / (b.y - a.y);
		std::array<float, imgui_app::render::shader_params> params{};
		for (int j = 0; j < 3; j++)
		{
			float* column = &params[16 + 4 * j];
			column[0] = focal * r[0][j] / aspect, column[1] = -focal * r[1][j], column[2] = depth * r[2][j], column[3] = r[2][j];
		}
		params[28] = focal * move[0] / aspect, params[29] = -focal * move[1], params[30] = depth * (move[2] - near_at), params[31] = move[2];
		if (view.ortho)
		{
			// same framing at the point looked at; depths from -50 to 100 units
			const float scale = focal / distance;
			for (int j = 0; j < 3; j++)
			{
				float* column = &params[16 + 4 * j];
				column[0] = scale * r[0][j] / aspect, column[1] = -scale * r[1][j], column[2] = r[2][j] / 150.0f, column[3] = 0.0f;
			}
			params[28] = scale * move[0] / aspect, params[29] = -scale * move[1], params[30] = (move[2] + 50.0f) / 150.0f, params[31] = 1.0f;
		}
		if (view.pick)
		{
			// the ray of the place, in the camera then in the solid: p = r^T (seen - move)
			const float x = (view.pick->at.x - a.x) / (b.x - a.x) * 2.0f - 1.0f, y = (view.pick->at.y - a.y) / (b.y - a.y) * 2.0f - 1.0f;
			const float across = view.ortho ? distance / focal : 1.0f / focal;
			const float from[3] = { view.ortho ? x * aspect * across : 0.0f, view.ortho ? -y * across : 0.0f, view.ortho ? -100.0f : 0.0f };
			const float way[3] = { view.ortho ? 0.0f : x * aspect * across, view.ortho ? 0.0f : -y * across, 1.0f };
			float origin[3], direction[3];
			for (int k = 0; k < 3; k++)
			{
				origin[k] = r[0][k] * (from[0] - move[0]) + r[1][k] * (from[1] - move[1]) + r[2][k] * (from[2] - move[2]);
				direction[k] = r[0][k] * way[0] + r[1][k] * way[1] + r[2][k] * way[2];
			}
			hit(made.vertices, view.instances, origin, direction, *view.pick);
		}
		// the light stays with the camera: brought back into the frame of the solid
		const float light[3] = { 0.40f, 0.70f, -0.59f };
		for (int j = 0; j < 3; j++)
			params[j] = r[0][j] * light[0] + r[1][j] * light[1] + r[2][j] * light[2];
		const uint32_t colors[] = { view.color, view.accent };
		for (int i = 0; i < 8; i++)
			params[4 + i] = (float)((colors[i / 4] >> (24 - i % 4 * 8)) & 0xFF) / 255.0f;
		params[7] = made.low, params[11] = 1.0f / std::max(made.high - made.low, 0.001f);
		if (view.code.empty())
			params[12] = view.images[0].texture || !view.images[0].pass.empty() ? 1.0f : 0.0f;
		else
		{
			params[3] = (float)view.time;
			std::copy(view.params.begin(), view.params.end(), params.begin() + 12);
		}
		float clear[4];
		for (int i = 0; i < 4; i++)
			clear[i] = (float)((view.background >> (24 - i * 8)) & 0xFF) / 255.0f;
		std::array<ImTextureID, imgui_app::render::shader_images> textures{};
		const bool chained = read_images(view.images, textures);
		// a picture read is never the one written: a solid which reads passes takes turns between two
		const int back = chained ? 1 - s.front : s.front;
		if (!s.target[back])
			s.target[back] = imgui_app::render::create_target(width, height);
		if (!s.target[back] || !s.target[back]->valid())
			return "3D is not available";
		// a still picture is drawn once
		if (chained || s.shader != shader || s.drawn != params || s.mesh != id || s.samples != view.samples || s.images != textures)
		{
			s.target[back]->draw_mesh(shader, mesh, params.data(), clear, textures.data(), (int)textures.size(), view.samples);
			s.front = back, s.shader = shader, s.drawn = params, s.mesh = id, s.samples = view.samples, s.images = textures;
		}
		const auto& shown = s.target[s.front];
		if (!view.name.empty())
			passes[view.name] = { shown.get(), width, height, (b.x - a.x) / (b.y - a.y) };
		dl->AddImage(shown->texture(), a, b, shown->uv0(), shown->uv1());
		return std::string();
	}
}
