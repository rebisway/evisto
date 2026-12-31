// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/pictures.h"
#include <algorithm>
#include <cstddef>

namespace gpu
{
	std::map<std::string, Compiled> picture_shaders, mesh_shaders;
	std::map<std::tuple<const void*, int, int>, Picture> pictures;
	std::map<std::string, Pass> passes;

	const Compiled& mesh_shader(const std::string& code, const std::string& move)
	{
		auto [entry, added] = mesh_shaders.try_emplace(move.empty() ? code : code + '\0' + move);
		if (added)
			entry->second.shader = imgui_app::render::create_mesh_shader(code, &entry->second.error, move);
		return entry->second;
	}

	imgui_app::render::Instances InstanceBuffer::fill(std::span<const Transform> transforms)
	{
		using imgui_app::render::Instance;
		static_assert(sizeof(Transform) == sizeof(Instance) && offsetof(Transform, at) == offsetof(Instance, at)
			&& offsetof(Transform, scale) == offsetof(Instance, scale) && offsetof(Transform, turn) == offsetof(Instance, turn));
		if (transforms.size() > _capacity)
		{
			imgui_app::render::destroy_instances(_buffer);
			// some room, so that a group which grows does not make a buffer at every frame
			_capacity = std::max(transforms.size(), _capacity * 3 / 2);
			_buffer = imgui_app::render::create_instances((int)_capacity);
			if (!_buffer)
				_capacity = 0;
		}
		imgui_app::render::update_instances(_buffer, reinterpret_cast<const Instance*>(transforms.data()), (int)transforms.size());
		return _buffer;
	}

	void forget_passes(const Picture& picture)
	{
		std::erase_if(passes, [&](const auto& pass) {
			return pass.second.target == picture.target[0].get() || pass.second.target == picture.target[1].get();
		});
	}

	bool read_images(const std::array<ShaderInput, 4>& images, std::array<ImTextureID, imgui_app::render::shader_images>& textures)
	{
		bool chained = false;
		for (size_t i = 0; i < textures.size(); i++)
		{
			textures[i] = images[i].texture;
			if (images[i].pass.empty())
				continue;
			const auto it = passes.find(images[i].pass);
			textures[i] = it == passes.end() ? ImTextureID() : it->second.target->texture();
			chained = true;
		}
		return chained;
	}

	void repeat_images(const std::array<ShaderInput, 4>& images, bool repeat)
	{
		unsigned int mask = 0;
		for (size_t i = 0; repeat && i < images.size(); i++)
			if (images[i].texture && images[i].pass.empty())
				mask |= 1u << i;
		imgui_app::render::repeat_images(mask);
	}
}
