// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/pictures.h"

namespace gpu
{
	std::map<std::string, Compiled> picture_shaders, mesh_shaders;
	std::map<std::tuple<const void*, int, int>, Picture> pictures;
	std::map<std::string, Pass> passes;

	const Compiled& mesh_shader(const std::string& code)
	{
		auto [entry, added] = mesh_shaders.try_emplace(code);
		if (added)
			entry->second.shader = imgui_app::render::create_mesh_shader(code, &entry->second.error);
		return entry->second;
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
}
