// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/meshes.h"
#include "gpu/pictures.h"
#include "gpu/shapes.h"
#include "imgui_app_render.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace gpu
{
	namespace
	{
		struct Kept { const void* owner; imgui_app::render::Mesh mesh; MeshPoints points; };
		std::map<int, Kept> kept;					// by the number given to the script
		int last_kept = 0;

		struct KeptCopies { const void* owner; std::vector<Transform> places; InstanceBuffer buffer; imgui_app::render::Instances sent; };
		std::map<int, KeptCopies> kept_copies;
		int last_copies = 0;

		// Sent once, here
		void send(KeptCopies& copies)
		{
			copies.sent = !copies.places.empty() && imgui_app::render::has_instances() ? copies.buffer.fill(copies.places) : 0;
		}

		imgui_app::render::Mesh make_mesh(const std::vector<float>& vertices, const std::vector<uint32_t>& indices)
		{
			static_assert(sizeof(imgui_app::render::Vertex) == 8 * sizeof(float));
			return imgui_app::render::create_mesh(reinterpret_cast<const imgui_app::render::Vertex*>(vertices.data()), (int)(vertices.size() / 8), nullptr, 0,
				indices.empty() ? nullptr : indices.data(), (int)indices.size());
		}

		MeshPoints points_of(const imgui_app::render::Vertex* vertices, size_t count)
		{
			MeshPoints out;
			out.corners.resize(count);
			std::array<float, 3> low{}, high{};
			for (size_t i = 0; i < count; i++)
				for (int k = 0; k < 3; k++)
				{
					const float v = out.corners[i][k] = vertices[i].position[k];
					low[k] = i ? std::min(low[k], v) : v, high[k] = i ? std::max(high[k], v) : v;
				}
			float square = 0.0f;
			for (int k = 0; k < 3; k++)
			{
				const float half = (high[k] - low[k]) * 0.5f;
				out.center[k] = low[k] + half, square += half * half;
			}
			out.radius = std::sqrt(square);
			return out;
		}
		MeshPoints points_of(const std::vector<float>& vertices, const std::vector<uint32_t>& indices)
		{
			MeshPoints out = points_of(reinterpret_cast<const imgui_app::render::Vertex*>(vertices.data()), vertices.size() / 8);
			if (indices.empty())
				return out;
			const std::vector<std::array<float, 3>> each = std::move(out.corners);
			out.corners.clear();
			out.corners.reserve(indices.size());
			for (const uint32_t i : indices)
				out.corners.push_back(each[i]);
			return out;
		}

		int keep(const void* owner, imgui_app::render::Mesh mesh, MeshPoints points)
		{
			if (!mesh)
				return 0;
			kept[++last_kept] = { owner, mesh, std::move(points) };
			return last_kept;
		}
	}

	int upload_mesh(const void* owner, const std::vector<float>& vertices, const std::vector<uint32_t>& indices)
	{
		return keep(owner, make_mesh(vertices, indices), points_of(vertices, indices));
	}

	int upload_shape(const void* owner, Shape shape, float a, float b, float c)
	{
		const std::vector<imgui_app::render::Vertex> vertices = shape == Shape::Box ? box_vertices(a, b, c)
			: shape == Shape::Sphere ? sphere_vertices(a) : shape == Shape::Capsule ? capsule_vertices(a, b) : cylinder_vertices(a, b);
		return keep(owner, imgui_app::render::create_mesh(vertices.data(), (int)vertices.size()), points_of(vertices.data(), vertices.size()));
	}

	bool update_mesh(const void* owner, int number, const std::vector<float>& vertices, const std::vector<uint32_t>& indices)
	{
		const auto it = kept.find(number);
		if (it == kept.end() || it->second.owner != owner)
			return false;
		const imgui_app::render::Mesh mesh = make_mesh(vertices, indices);
		if (!mesh)
			return false;
		// the backend frees the old one once no frame reads it
		imgui_app::render::destroy_mesh(it->second.mesh);
		it->second.mesh = mesh;
		it->second.points = points_of(vertices, indices);
		return true;
	}

	bool release_mesh(const void* owner, int number)
	{
		const auto it = kept.find(number);
		if (it == kept.end() || it->second.owner != owner)
			return false;
		imgui_app::render::destroy_mesh(it->second.mesh);
		kept.erase(it);
		return true;
	}

	void release_meshes(const void* owner)
	{
		std::erase_if(kept_copies, [owner](const auto& entry) { return !owner || entry.second.owner == owner; });
		std::erase_if(kept, [owner](const auto& entry) {
			if (owner && entry.second.owner != owner)
				return false;
			imgui_app::render::destroy_mesh(entry.second.mesh);
			return true;
		});
	}

	int owned_meshes(const void* owner)
	{
		return (int)std::count_if(kept.begin(), kept.end(), [owner](const auto& entry) { return entry.second.owner == owner; });
	}

	const MeshPoints* find_points(const void* owner, int number)
	{
		const auto it = kept.find(number);
		return it == kept.end() || it->second.owner != owner ? nullptr : &it->second.points;
	}

	std::uintptr_t find_mesh(const void* owner, int number)
	{
		const auto it = kept.find(number);
		return it == kept.end() || it->second.owner != owner ? 0 : it->second.mesh;
	}

	int upload_copies(const void* owner, std::vector<Transform> copies)
	{
		KeptCopies& made = kept_copies[++last_copies] = { owner, std::move(copies), InstanceBuffer(), 0 };
		send(made);
		return last_copies;
	}

	bool update_copies(const void* owner, int number, std::vector<Transform> places)
	{
		const auto it = kept_copies.find(number);
		if (it == kept_copies.end() || it->second.owner != owner)
			return false;
		it->second.places = std::move(places);
		send(it->second);
		return true;
	}

	bool release_copies(const void* owner, int number)
	{
		const auto it = kept_copies.find(number);
		if (it == kept_copies.end() || it->second.owner != owner)
			return false;
		kept_copies.erase(it);
		return true;
	}

	bool find_copies(const void* owner, int number, std::span<const Transform>& places, std::uintptr_t& buffer)
	{
		const auto it = kept_copies.find(number);
		if (it == kept_copies.end() || it->second.owner != owner)
			return false;
		places = it->second.places, buffer = it->second.sent;
		return true;
	}
}
