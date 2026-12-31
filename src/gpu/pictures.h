// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Internal to gpu/: the compiled shaders, the pictures they draw and the passes, shared by the solids, the scenes and the
// pictures of shaders

#pragma once
#include "common/transform.h"
#include "gpu/passes.h"
#include "imgui_app_render.h"
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gpu
{
	struct Compiled { imgui_app::render::Shader shader = 0; std::string error; };
	// One compiled shader per source
	extern std::map<std::string, Compiled> picture_shaders, mesh_shaders;
	// The shader of meshes of this source, compiled the first time; `move` displaces their vertices, see create_mesh_shader()
	const Compiled& mesh_shader(const std::string& code, const std::string& move = std::string());

	// The copies of a mesh on the graphics card; the buffer is kept while it is large enough
	class InstanceBuffer
	{
	public:
		InstanceBuffer() = default;
		InstanceBuffer(InstanceBuffer&& other) noexcept { swap(other); }
		InstanceBuffer& operator=(InstanceBuffer&& other) noexcept { swap(other); return *this; }
		~InstanceBuffer() { imgui_app::render::destroy_instances(_buffer); }
		// 0 when the buffer cannot be made
		imgui_app::render::Instances fill(std::span<const Transform> transforms);

	private:
		void swap(InstanceBuffer& other) { std::swap(_buffer, other._buffer), std::swap(_capacity, other._capacity); }

		imgui_app::render::Instances _buffer = 0;
		size_t _capacity = 0;
	};

	// A mesh made for one picture
	class PassingMesh
	{
	public:
		explicit PassingMesh(const std::vector<imgui_app::render::Vertex>& vertices) : _mesh(imgui_app::render::create_mesh(vertices.data(), (int)vertices.size())) {}
		PassingMesh(PassingMesh&& other) noexcept : _mesh(std::exchange(other._mesh, 0)) {}
		PassingMesh& operator=(PassingMesh&&) = delete;
		~PassingMesh()
		{
			if (_mesh)
				imgui_app::render::destroy_mesh(_mesh);		// the backend frees it once the picture is drawn
		}
		operator imgui_app::render::Mesh() const { return _mesh; }

	private:
		imgui_app::render::Mesh _mesh = 0;
	};

	struct Picture
	{
		std::unique_ptr<imgui_app::render::Target> target[2];	// the second one only when passes are read
		int front = 0;
		std::string name;
		std::array<float, imgui_app::render::shader_params> drawn{};
		imgui_app::render::Shader shader = 0;
		std::array<ImTextureID, imgui_app::render::shader_images> images{};
		uint64_t mesh = 0;				// of a solid
		int samples = 1;				// of a solid
		std::vector<InstanceBuffer> instances;	// of a scene, one by draw which has some
		int used = 0;
	};
	// One picture per widget and size
	extern std::map<std::tuple<const void*, int, int>, Picture> pictures;

	// The last finished picture of each name
	struct Pass
	{
		imgui_app::render::Target* target = nullptr;	// of one of the pictures
		int width = 0, height = 0;
		float aspect = 1.0f;			// of the place it is made for: the size of the picture goes by steps
	};
	extern std::map<std::string, Pass> passes;
	// Before the targets of a picture go away
	void forget_passes(const Picture& picture);
	// The textures of the images and of the passes; true when a pass is read: it may change without its texture changing
	bool read_images(const std::array<ShaderInput, 4>& images, std::array<ImTextureID, imgui_app::render::shader_images>& textures);
	// Just before a picture is drawn: with `repeat`, its image files go round past their edges; the passes never do
	void repeat_images(const std::array<ShaderInput, 4>& images, bool repeat);
}
