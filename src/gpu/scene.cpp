// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/scene.h"
#include "gpu/meshes.h"
#include "gpu/pictures.h"
#include "gpu/solid.h"
#include <algorithm>
#include <cmath>

namespace gpu
{
	static constexpr float pi = 3.14159265f;

	std::string draw_scene(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SceneView& view, const void* owner, const void* key)
	{
		const Compiled& compiled = mesh_shader(view.code.empty() ? default_solid_shader() : view.code);
		if (!compiled.shader)
			return compiled.error.empty() ? "3D is not available" : compiled.error;
		auto step = [](float v) { return std::clamp(((int)v + 63) / 64 * 64, 64, 2048); };
		const int width = step(b.x - a.x), height = step(b.y - a.y);
		Picture& s = pictures[{ key, width, height }];
		s.used = ImGui::GetFrameCount();
		if (!s.target[0])
			s.target[0] = imgui_app::render::create_target(width, height);
		if (!s.target[0] || !s.target[0]->valid())
			return "3D is not available";

		// the camera: right, up and forward
		float r[3][3], move[3];
		auto unit = [](float* v) {
			const float length = std::max(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), 1e-6f);
			v[0] /= length, v[1] /= length, v[2] /= length;
		};
		for (int k = 0; k < 3; k++)
			r[2][k] = view.target[k] - view.eye[k];
		unit(r[2]);
		r[0][0] = r[2][2], r[0][1] = 0.0f, r[0][2] = -r[2][0];
		if (std::fabs(r[2][0]) + std::fabs(r[2][2]) < 1e-5f)
			r[0][0] = 1.0f;
		unit(r[0]);
		r[1][0] = r[2][1] * r[0][2] - r[2][2] * r[0][1], r[1][1] = r[2][2] * r[0][0] - r[2][0] * r[0][2], r[1][2] = r[2][0] * r[0][1] - r[2][1] * r[0][0];
		for (int i = 0; i < 3; i++)
			move[i] = -(r[i][0] * view.eye[0] + r[i][1] * view.eye[1] + r[i][2] * view.eye[2]);
		const float focal = 1.0f / std::tan(std::clamp(view.fov, 10.0f, 120.0f) * pi / 360.0f);
		const float depth = view.far_at / (view.far_at - view.near_at), aspect = (b.x - a.x) / (b.y - a.y);
		const float light[3] = { 0.40f, 0.82f, -0.41f };		// stays in the world

		std::array<ImTextureID, imgui_app::render::shader_images> textures{};
		read_images(view.images, textures);

		std::vector<imgui_app::render::MeshDraw> draws;
		draws.reserve(view.draws.size());
		for (const SceneDraw& d : view.draws)
		{
			const imgui_app::render::Mesh mesh = find_mesh(owner, d.mesh);
			if (!mesh)
				return "scene3d: unknown mesh " + std::to_string(d.mesh);
			// turn of the mesh: roll, then pitch, then yaw
			const float y = d.turn[0] * 2.0f * pi, p = d.turn[1] * 2.0f * pi, q = d.turn[2] * 2.0f * pi;
			const float cy = std::cos(y), sy = std::sin(y), cp = std::cos(p), sp = std::sin(p), cq = std::cos(q), sq = std::sin(q);
			const float m[3][3] = {
				{ cy * cq + sy * sp * sq, -cy * sq + sy * sp * cq, sy * cp },
				{ cp * sq, cp * cq, -sp },
				{ -sy * cq + cy * sp * sq, sy * sq + cy * sp * cq, cy * cp } };
			// from the mesh to the camera: `turned` then `at`
			float turned[3][3], at[3];
			for (int i = 0; i < 3; i++)
			{
				for (int j = 0; j < 3; j++)
					turned[i][j] = d.scale * (r[i][0] * m[0][j] + r[i][1] * m[1][j] + r[i][2] * m[2][j]);
				at[i] = r[i][0] * d.at[0] + r[i][1] * d.at[1] + r[i][2] * d.at[2] + move[i];
			}
			imgui_app::render::MeshDraw& out = draws.emplace_back();
			out.mesh = mesh;
			float* params = out.params;
			for (int j = 0; j < 3; j++)
			{
				params[j] = m[0][j] * light[0] + m[1][j] * light[1] + m[2][j] * light[2];
				float* column = &params[16 + 4 * j];
				column[0] = focal * turned[0][j] / aspect, column[1] = -focal * turned[1][j], column[2] = depth * turned[2][j], column[3] = turned[2][j];
			}
			params[28] = focal * at[0] / aspect, params[29] = -focal * at[1], params[30] = depth * (at[2] - view.near_at), params[31] = at[2];
			// one colour from bottom to top: the accent is the colour too
			for (int i = 0; i < 8; i++)
				params[4 + i] = (float)((d.color >> (24 - i % 4 * 8)) & 0xFF) / 255.0f;
			params[7] = 0.0f, params[11] = 1.0f;
			if (view.code.empty())
				params[12] = textures[0] ? 1.0f : 0.0f;
			else
			{
				params[3] = (float)view.time;
				std::copy(d.params.begin(), d.params.end(), params + 12);
			}
		}
		float clear[4];
		for (int i = 0; i < 4; i++)
			clear[i] = (float)((view.background >> (24 - i * 8)) & 0xFF) / 255.0f;
		s.target[0]->draw_meshes(compiled.shader, draws.data(), (int)draws.size(), clear, textures.data(), (int)textures.size());
		if (!view.name.empty())
			passes[view.name] = { s.target[0].get(), width, height };
		dl->AddImage(s.target[0]->texture(), a, b, s.target[0]->uv0(), s.target[0]->uv1());
		return std::string();
	}
}
