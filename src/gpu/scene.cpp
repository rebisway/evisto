// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/scene.h"
#include "gpu/compute.h"
#include "gpu/meshes.h"
#include "gpu/pictures.h"
#include "gpu/shapes.h"
#include "gpu/solid.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace gpu
{
	namespace
	{
		constexpr float pi = 3.14159265f;
		using Matrix = std::array<std::array<float, 3>, 3>;			// rows

		// Roll, then pitch, then yaw, in turns
		Matrix turned_by(const std::array<float, 3>& turn)
		{
			const float y = turn[0] * 2.0f * pi, p = turn[1] * 2.0f * pi, q = turn[2] * 2.0f * pi;
			const float cy = std::cos(y), sy = std::sin(y), cp = std::cos(p), sp = std::sin(p), cq = std::cos(q), sq = std::sin(q);
			return { { { cy * cq + sy * sp * sq, -cy * sq + sy * sp * cq, sy * cp },
				{ cp * sq, cp * cq, -sp },
				{ -sy * cq + cy * sp * sq, sy * sq + cy * sp * cq, cy * cp } } };
		}

		Matrix turned_by(const Transform& transform)
		{
			const auto& [x, y, z, w] = transform.turn;
			return { { { 1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y - w * z), 2.0f * (x * z + w * y) },
				{ 2.0f * (x * y + w * z), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z - w * x) },
				{ 2.0f * (x * z - w * y), 2.0f * (y * z + w * x), 1.0f - 2.0f * (x * x + y * y) } } };
		}

		Matrix product(const Matrix& a, const Matrix& b)
		{
			Matrix out{};
			for (int i = 0; i < 3; i++)
				for (int j = 0; j < 3; j++)
					out[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
			return out;
		}

		// From the scene to the picture of the light: x and y from 0 to 1, y going down, then the depth from 0 to 1
		struct Light
		{
			Matrix rows{};
			std::array<float, 3> center{};

			float length(int i) const { return std::sqrt(rows[i][0] * rows[i][0] + rows[i][1] * rows[i][1] + rows[i][2] * rows[i][2]); }
			// Where a point goes, on the axis `i`
			float start(int i, const std::array<float, 3>& p) const
			{
				return 0.5f + rows[i][0] * (p[0] - center[0]) + rows[i][1] * (p[1] - center[1]) + rows[i][2] * (p[2] - center[2]);
			}
			// Columns from a mesh to clip space, where x and y go from -1 to 1
			std::array<float, 16> matrix(const Matrix& m, float scale, const float* place) const
			{
				std::array<float, 16> out{};
				for (int i = 0; i < 3; i++)
				{
					const float wide = i < 2 ? 2.0f : 1.0f;
					for (int j = 0; j < 3; j++)
						out[4 * j + i] = wide * scale * (rows[i][0] * m[0][j] + rows[i][1] * m[1][j] + rows[i][2] * m[2][j]);
					out[12 + i] = wide * start(i, { place[0], place[1], place[2] }) - (i < 2 ? 1.0f : 0.0f);
				}
				out[15] = 1.0f;
				return out;
			}
		};

		Light light_of(const SceneView& view)
		{
			const auto& [center, radius, size] = *view.shadow;
			const std::array<float, 3>& l = view.light;
			// two axes across the light; any will do when it falls straight down
			const float flat = std::sqrt(l[0] * l[0] + l[2] * l[2]);
			const std::array<float, 3> right = flat > 1e-4f ? std::array<float, 3>{ l[2] / flat, 0.0f, -l[0] / flat } : std::array<float, 3>{ 1.0f, 0.0f, 0.0f };
			const std::array<float, 3> up{ l[1] * right[2] - l[2] * right[1], l[2] * right[0] - l[0] * right[2], l[0] * right[1] - l[1] * right[0] };
			Light out;
			for (int k = 0; k < 3; k++)
			{
				out.rows[0][k] = right[k] / (2.0f * radius), out.rows[1][k] = up[k] / (2.0f * radius);
				out.rows[2][k] = -l[k] / (6.0f * radius);			// what stands beside the ball still casts its shadow on it
			}
			// by whole pixels, or the edges of the shadows would tremble when the center moves
			const float pixel = 2.0f * radius / (float)size;
			float x = 0.0f, y = 0.0f;
			for (int k = 0; k < 3; k++)
				x += center[k] * right[k], y += center[k] * up[k];
			const float dx = std::round(x / pixel) * pixel - x, dy = std::round(y / pixel) * pixel - y;
			for (int k = 0; k < 3; k++)
				out.center[k] = center[k] + dx * right[k] + dy * up[k];
			return out;
		}

		// From the eye through a place of the picture; distances are depths in front of the camera
		struct Ray
		{
			std::array<float, 3> from, way;
			float near_at, nearest;
		};

		// The nearest triangle the ray crosses (Moller-Trumbore), the mesh being turned by `m`, scaled, then moved to `place`.
		// `corner(i)` gives the place of the corner `i`. True when it is nearer than those found before
		template<class Corner>
		bool crossed(Ray& ray, const Matrix& m, float scale, const float* place, size_t corners, const Corner& corner)
		{
			using Vector = std::array<float, 3>;
			auto cross = [](const Vector& u, const Vector& v) {
				return Vector{ u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
			};
			auto dot = [](const Vector& u, const Vector& v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
			// the ray as the mesh sees it; distances along it stay the same
			Vector from{}, way{};
			for (int j = 0; j < 3; j++)
				for (int i = 0; i < 3; i++)
					from[j] += m[i][j] * (ray.from[i] - place[i]) / scale, way[j] += m[i][j] * ray.way[i] / scale;
			bool found = false;
			for (size_t v = 0; v + 2 < corners; v += 3)
			{
				const Vector &a = corner(v), &b = corner(v + 1), &c = corner(v + 2);
				Vector e1, e2, t;
				for (int k = 0; k < 3; k++)
					e1[k] = b[k] - a[k], e2[k] = c[k] - a[k], t[k] = from[k] - a[k];
				const Vector p = cross(way, e2);
				const float det = dot(e1, p);
				if (std::fabs(det) < 1e-12f)
					continue;
				const float u = dot(t, p) / det;
				if (u < 0.0f || u > 1.0f)
					continue;
				const Vector q = cross(t, e1);
				const float w = dot(way, q) / det, distance = dot(e2, q) / det;
				if (w < 0.0f || u + w > 1.0f || distance < ray.near_at || distance >= ray.nearest)
					continue;
				ray.nearest = distance, found = true;
			}
			return found;
		}

		void find_picked(const SceneView& view, const void* owner, Ray ray, ScenePick& pick)
		{
			const float length = ray.way[0] * ray.way[0] + ray.way[1] * ray.way[1] + ray.way[2] * ray.way[2];
			for (size_t n = 0; n < view.draws.size(); n++)
			{
				const SceneDraw& d = view.draws[n];
				if (!d.pick || !d.seen || !d.buffer.empty())
					continue;
				const Matrix m = turned_by(d.turn);
				if (d.skin)
				{
					const Skin& skin = *d.skin;
					if (d.scale != 0.0f && crossed(ray, m, d.scale, d.at.data(), skin.triangles.size(), [&skin](size_t i) -> const auto& { return skin.points[skin.triangles[i]]; }))
						pick.draw = (int)n, pick.copy = 0;
					continue;
				}
				const MeshPoints* mesh = find_points(owner, d.mesh);
				if (!mesh)
					continue;
				auto test = [&](const Matrix& turned, float scale, const float* place, int copy) {
					if (scale == 0.0f)
						return;
					// far from the sphere around the mesh: no need to look at its triangles
					float to[3], along = 0.0f, square = 0.0f;
					for (int i = 0; i < 3; i++)
					{
						to[i] = place[i] - ray.from[i];
						for (int j = 0; j < 3; j++)
							to[i] += scale * turned[i][j] * mesh->center[j];
						along += to[i] * ray.way[i], square += to[i] * to[i];
					}
					const float radius = std::fabs(scale) * mesh->radius * 1.001f;
					if (square - along * along / length > radius * radius)
						return;
					if (crossed(ray, turned, scale, place, mesh->corners.size(), [mesh](size_t i) -> const auto& { return mesh->corners[i]; }))
						pick.draw = (int)n, pick.copy = copy;
				};
				std::span<const Transform> copies;
				std::uintptr_t unused = 0;
				if (d.kept ? !find_copies(owner, d.kept, copies, unused) : d.instances && (copies = *d.instances, false))
					continue;
				if (!d.instances && !d.kept)
				{
					test(m, d.scale, d.at.data(), 0);
					continue;
				}
				for (size_t c = 0; c < copies.size(); c++)
				{
					const Transform& copy = copies[c];
					float place[3];
					for (int i = 0; i < 3; i++)
						place[i] = d.at[i] + d.scale * (m[i][0] * copy.at[0] + m[i][1] * copy.at[1] + m[i][2] * copy.at[2]);
					test(product(m, turned_by(copy)), d.scale * copy.scale, place, (int)c);
				}
			}
			for (int k = 0; k < 3; k++)
				pick.point[k] = ray.from[k] + ray.way[k] * ray.nearest;
		}
	}

	std::string draw_scene(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SceneView& view, const void* owner, const void* key)
	{
		const Compiled& compiled = mesh_shader(view.code.empty() ? default_solid_shader() : view.code, view.move);
		if (!compiled.shader)
			return compiled.error.empty() ? "3D is not available" : compiled.error;
		auto step = [](float v) { return std::clamp(((int)v + 63) / 64 * 64, 64, 2048); };
		const int width = step((b.x - a.x) * view.resolution), height = step((b.y - a.y) * view.resolution);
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
		const std::array<float, 3>& light = view.light;			// stays in the world

		std::array<ImTextureID, imgui_app::render::shader_images> textures{};
		read_images(view.images, textures);

		std::vector<imgui_app::render::MeshDraw> draws;
		draws.reserve(view.draws.size());
		std::vector<float> depths;								// of the middle of each one, to sort those which blend
		std::vector<bool> seen;									// the others only cast a shadow
		// what casts shadows: its place in `draws`, and its matrix to the picture of the light
		struct Caster { size_t draw; std::array<float, 16> matrix; };
		std::vector<Caster> casters;
		const bool shaded = view.shadow && imgui_app::render::has_shadows();
		const Light sun = shaded ? light_of(view) : Light();
		// adds a mesh turned by `m`, scaled, then moved to `place`
		auto add = [&](const SceneDraw& d, imgui_app::render::Mesh mesh, const Matrix& m, float scale, const float* place) -> imgui_app::render::MeshDraw& {
			// from the mesh to the camera: `turned` then `at`
			float turned[3][3], at[3];
			for (int i = 0; i < 3; i++)
			{
				for (int j = 0; j < 3; j++)
					turned[i][j] = scale * (r[i][0] * m[0][j] + r[i][1] * m[1][j] + r[i][2] * m[2][j]);
				at[i] = r[i][0] * place[0] + r[i][1] * place[1] + r[i][2] * place[2] + move[i];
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
			const float alpha = d.blend ? (float)(d.color & 0xFF) / 255.0f : 1.0f;
			params[3] = (float)view.time;
			params[7] = alpha, params[11] = 1.0f;
			if (view.code.empty())
				params[12] = textures[0] ? 1.0f : 0.0f, params[13] = 1.0f - alpha;
			else
				std::copy(d.params.begin(), d.params.end(), params + 12);
			out.blend = d.blend;
			float far_away = at[2];
			if (const MeshPoints* points = d.blend && !d.skin ? find_points(owner, d.mesh) : nullptr)
				for (int j = 0; j < 3; j++)
					far_away += turned[2][j] * points->center[j];
			depths.push_back(far_away);
			seen.push_back(d.seen);
			if (shaded && d.shadow && !d.blend)
				casters.push_back({ draws.size() - 1, sun.matrix(m, scale, place) });
			return out;
		};
		size_t buffers = 0;
		std::vector<PassingMesh> skins;
		for (const SceneDraw& d : view.draws)
		{
			if (d.skin && d.skin->triangles.empty())
				continue;
			const imgui_app::render::Mesh mesh = d.skin ? (imgui_app::render::Mesh)skins.emplace_back(skin_vertices(*d.skin)) : find_mesh(owner, d.mesh);
			if (!mesh)
				return d.skin ? "scene3d: not enough memory for a soft body" : "scene3d: unknown mesh " + std::to_string(d.mesh);
			const Matrix m = turned_by(d.turn);
			std::span<const Transform> kept;
			if (!d.buffer.empty())
			{
				int copies = 0;
				std::string error;
				const imgui_app::render::Storage places = find_places(d.buffer, copies, error);
				if (!places)
					return "scene3d: " + error;
				imgui_app::render::MeshDraw& out = add(d, mesh, m, d.scale, d.at.data());
				out.places = places, out.instance_count = copies;
			}
			else if (!d.instances && !d.kept)
				add(d, mesh, m, d.scale, d.at.data());
			else if (std::uintptr_t buffer = 0; d.kept && !find_copies(owner, d.kept, kept, buffer))
				return "scene3d: unknown copies " + std::to_string(d.kept);
			else if (buffer)
			{
				imgui_app::render::MeshDraw& out = add(d, mesh, m, d.scale, d.at.data());
				out.instances = buffer, out.instance_count = (int)kept.size();
			}
			else if (const std::span<const Transform> places = d.kept ? kept : *d.instances; places.empty())
				continue;
			else if (imgui_app::render::has_instances())
			{
				if (s.instances.size() <= buffers)
					s.instances.emplace_back();
				const imgui_app::render::Instances copies = s.instances[buffers++].fill(places);
				if (!copies)
					return "scene3d: not enough memory for the instances";
				imgui_app::render::MeshDraw& out = add(d, mesh, m, d.scale, d.at.data());
				out.instances = copies, out.instance_count = (int)places.size();
			}
			else
				for (const Transform& copy : places)
				{
					float place[3];
					for (int i = 0; i < 3; i++)
						place[i] = d.at[i] + d.scale * (m[i][0] * copy.at[0] + m[i][1] * copy.at[1] + m[i][2] * copy.at[2]);
					add(d, mesh, product(m, turned_by(copy)), d.scale * copy.scale, place);
				}
		}
		float clear[4];
		for (int i = 0; i < 4; i++)
			clear[i] = (float)((view.background >> (24 - i * 8)) & 0xFF) / 255.0f;
		std::vector<imgui_app::render::MeshDraw> dark;
		imgui_app::render::Shadow shadow;
		if (shaded)
		{
			for (const Caster& caster : casters)
				std::copy(caster.matrix.begin(), caster.matrix.end(), dark.emplace_back(draws[caster.draw]).params + 16);
			shadow.draws = dark.data(), shadow.count = (int)dark.size(), shadow.size = view.shadow->size;
			// a point of clip space goes back to the scene, then to the picture of the light
			const float back[3] = { aspect / focal, -1.0f / focal, 1.0f };
			for (int i = 0; i < 3; i++)
			{
				shadow.rows[i][3] = sun.start(i, view.eye);
				for (int j = 0; j < 3; j++)
					shadow.rows[i][j] = back[j] * (sun.rows[i][0] * r[j][0] + sun.rows[i][1] * r[j][1] + sun.rows[i][2] * r[j][2]);
			}
			shadow.bias = 1.5f * std::fabs(sun.length(2) / sun.length(0)) / (float)shadow.size;
		}
		// what blends comes last, the furthest first
		std::vector<size_t> order(draws.size());
		std::iota(order.begin(), order.end(), size_t(0));
		std::stable_sort(order.begin(), order.end(), [&](size_t i, size_t j) {
			return draws[i].blend != draws[j].blend ? draws[j].blend : draws[i].blend && depths[i] > depths[j];
		});
		std::vector<imgui_app::render::MeshDraw> sorted;
		sorted.reserve(draws.size());
		for (const size_t i : order)
			if (seen[i])
				sorted.push_back(draws[i]);
		repeat_images(view.images, view.repeat);
		s.target[0]->draw_meshes(compiled.shader, sorted.data(), (int)sorted.size(), clear, textures.data(), (int)textures.size(), view.samples, shaded ? &shadow : nullptr);
		if (view.pick)
		{
			const float x = ((view.pick->at.x - a.x) / (b.x - a.x) * 2.0f - 1.0f) * aspect / focal, y = (1.0f - (view.pick->at.y - a.y) / (b.y - a.y) * 2.0f) / focal;
			Ray ray{ view.eye, {}, view.near_at, view.far_at };
			for (int k = 0; k < 3; k++)
				ray.way[k] = r[0][k] * x + r[1][k] * y + r[2][k];
			find_picked(view, owner, ray, *view.pick);
		}
		if (!view.name.empty())
			passes[view.name] = { s.target[0].get(), width, height, aspect };
		if (view.shown)
			dl->AddImage(s.target[0]->texture(), a, b, s.target[0]->uv0(), s.target[0]->uv1());
		return std::string();
	}
}
