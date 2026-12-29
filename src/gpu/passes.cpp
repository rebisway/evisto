// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/passes.h"
#include "gpu/pictures.h"
#include <algorithm>
#include <cstdint>
#include <utility>

namespace gpu
{
	const char* default_shader()
	{
		return R"(vec4 shade(vec2 uv)
{
    float time = param[0].x, a = param[1].x, b = param[1].y;
    vec2 p = (uv - 0.5) * vec2(param[0].y / param[0].z, 1.0) * (2.0 + 8.0 * a);
    for (int i = 1; i <= int(param[1].z); i++)
        p += (0.2 + 0.6 * b) / float(i) * sin(float(i) * p.yx + time + param[0].w);
    float v = 0.5 + 0.5 * sin(p.x + p.y);
    vec3 c = mix(param[4].rgb, param[2].rgb, v);
    return vec4(mix(c, param[3].rgb, smoothstep(0.7, 1.0, v)), 1.0);
}
)";
	}

	std::string shader_error(const std::string& code)
	{
		const auto it = picture_shaders.find(code.empty() ? default_shader() : code);
		if (it != picture_shaders.end())
			return it->second.error;
		const auto solid = mesh_shaders.find(code);
		return solid == mesh_shaders.end() ? std::string() : solid->second.error;
	}

	bool read_pass(const std::string& name, const std::vector<std::array<float, 2>>& places, std::vector<std::array<float, 4>>& values)
	{
		const auto it = passes.find(name);
		if (it == passes.end())
			return false;
		const Pass& pass = it->second;
		// floats for the shaders, bytes for the solids
		std::vector<float> floats;
		std::vector<uint8_t> bytes;
		if (!pass.target->read_floats(floats) && !pass.target->read(bytes))
			return false;
		values.clear();
		for (const auto& [u, v] : places)
		{
			const int x = std::clamp((int)(u * pass.width), 0, pass.width - 1), y = std::clamp((int)(v * pass.height), 0, pass.height - 1);
			const size_t at = ((size_t)y * pass.width + x) * 4;
			std::array<float, 4> value{};
			for (int k = 0; k < 4; k++)
				value[k] = floats.empty() ? bytes[at + k] / 255.0f : floats[at + k];
			values.push_back(value);
		}
		return true;
	}

	std::string draw_shader(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const std::string& code, std::array<float, 32> params, double time, const void* key,
		const std::array<ShaderInput, 4>& inputs, const std::string& name)
	{
		auto [entry, added] = picture_shaders.try_emplace(code);
		Compiled& c = entry->second;
		if (added)
			c.shader = imgui_app::render::create_shader(code, &c.error);
		// sizes by steps of 64 pixels, so that a zoom does not make a new picture at every frame
		auto step = [](float v) { return std::clamp(((int)v + 63) / 64 * 64, 64, 1024); };
		const int width = step(b.x - a.x), height = step(b.y - a.y);
		const int frame = ImGui::GetFrameCount();
		// the pictures no longer shown, and the passes which were theirs
		std::erase_if(pictures, [&](const auto& entry) {
			const Picture& old = entry.second;
			if (old.used >= frame - 120)
				return false;
			forget_passes(old);
			return true;
		});
		Picture& s = pictures[{ key, width, height }];
		const bool done = s.used == frame;			// drawn already in this frame: a pass goes on once per frame
		s.used = frame;
		std::array<ImTextureID, imgui_app::render::shader_images> textures{};
		const bool chained = read_images(inputs, textures);
		// a picture read is never the one written: a pass which reads passes takes turns between two
		const int back = chained ? 1 - s.front : s.front;
		// a pass keeps floats, so that it can hold the state of a simulation
		if (s.name != name)
			forget_passes(s), s.target[0].reset(), s.target[1].reset(), s.name = name, s.shader = 0;
		if (!s.target[back])
			s.target[back] = imgui_app::render::create_target(width, height, !name.empty());
		if (!c.shader || !s.target[back] || !s.target[back]->valid())
			return c.error.empty() ? "shaders are not available" : c.error;
		params[0] = (float)time, params[1] = b.x - a.x, params[2] = b.y - a.y;
		// a picture which does not change is drawn once
		if (!done && (chained || s.shader != c.shader || s.drawn != params || s.images != textures))
		{
			s.target[back]->shade(c.shader, params.data(), textures.data(), (int)textures.size());
			s.front = back, s.shader = c.shader, s.drawn = params, s.images = textures;
		}
		const auto& shown = s.target[s.front];
		if (!shown)
			return std::string();
		if (!name.empty())
			passes[name] = { shown.get(), width, height };
		dl->AddImage(shown->texture(), a, b, shown->uv0(), shown->uv1());
		return std::string();
	}
}
