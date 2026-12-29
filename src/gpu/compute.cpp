// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/compute.h"
#include "imgui.h"
#include "imgui_app_render.h"
#include <algorithm>
#include <map>

namespace gpu
{
	namespace render = imgui_app::render;

	namespace
	{
		constexpr const char* unavailable = "the computations of the graphics card need Vulkan";
		constexpr int forget_after = 120;				// frames without a use, for the places sent

		struct Kept
		{
			render::Storage storage = 0;
			size_t floats = 0;
			int vectors = 0;							// vec4 per element
			const void* owner = nullptr;
			std::vector<float> values;					// see read_buffer()
			bool followed = false;						// the values come back after each computation
			int used = 0;
		};
		std::map<std::string, Kept> buffers;			// of the scripts
		std::map<std::string, Kept> sent;				// places, by "world/group"

		struct Compiled { render::ComputeShader shader = 0; std::string error; };
		std::map<std::string, Compiled> shaders;		// by source

		// The places on the card; 0 when there is no memory
		render::Storage send(const std::string& name, std::span<const Transform> places)
		{
			Kept& kept = sent[name];
			kept.used = ImGui::GetFrameCount();
			const size_t floats = std::max<size_t>(places.size(), 1) * sizeof(Transform) / sizeof(float);
			if (!kept.storage || kept.floats != floats)
			{
				render::destroy_storage(kept.storage);
				kept.storage = render::create_storage(floats);
				kept.floats = floats;
			}
			render::update_storage(kept.storage, reinterpret_cast<const float*>(places.data()), places.size_bytes() / sizeof(float));
			return kept.storage;
		}
	}

	std::string open_buffer(const std::string& name, int items, int vectors, std::span<const float> data, const void* owner, bool& created)
	{
		created = false;
		if (!render::has_compute())
			return unavailable;
		const size_t floats = (size_t)items * vectors * 4;
		if (name.empty() || name.find('/') != std::string::npos)
			return "the name of a buffer is not empty and holds no \"/\"";
		if (items < 1 || vectors < 1 || floats * sizeof(float) > max_buffer_bytes)
			return "a buffer holds one element at least, and 64 MB at most";
		if (!data.empty() && data.size() != floats)
			return "data: " + std::to_string(floats) + " floats are expected, not " + std::to_string(data.size());
		Kept& kept = buffers[name];
		if (kept.storage && kept.floats == floats && kept.vectors == vectors)
		{
			if (!data.empty())
				render::update_storage(kept.storage, data.data(), data.size());
			return std::string();
		}
		render::destroy_storage(kept.storage);
		kept = { render::create_storage(floats, data.empty() ? nullptr : data.data()), floats, vectors, owner };
		if (!kept.storage)
		{
			buffers.erase(name);
			return "not enough memory for this buffer";
		}
		created = true;
		return std::string();
	}

	bool has_buffer(const std::string& name) { return buffers.count(name) > 0; }

	std::uintptr_t find_places(const std::string& name, int& copies, std::string& error)
	{
		const auto it = buffers.find(name);
		if (it == buffers.end())
			error = render::has_compute() ? "unknown buffer: " + name : unavailable;
		else if (it->second.vectors != 2)
			error = "the buffer " + name + " holds 2 vec4 per copy: x, y, z, scale, then the turn";
		if (!error.empty())
			return 0;
		copies = (int)(it->second.floats * sizeof(float) / sizeof(Transform));
		return it->second.storage;
	}

	std::string compute(const std::string& code, std::span<const ComputeInput> inputs, std::array<float, 32> params, double time, int count)
	{
		if (!render::has_compute())
			return unavailable;
		auto [entry, added] = shaders.try_emplace(code);
		if (added)
			entry->second.shader = render::create_compute_shader(code, &entry->second.error);
		if (!entry->second.shader)
			return entry->second.error;
		std::erase_if(sent, [](const auto& item) {
			const bool old = item.second.used < ImGui::GetFrameCount() - forget_after;
			if (old)
				render::destroy_storage(item.second.storage);
			return old;
		});
		std::array<render::Storage, render::compute_buffers> storages{};
		if (inputs.size() > storages.size())
			return "a computation reads four buffers at most";
		for (size_t i = 0; i < inputs.size(); i++)
		{
			if (inputs[i].places)
				storages[i] = send(inputs[i].name, *inputs[i].places);
			else if (const auto kept = buffers.find(inputs[i].name); kept != buffers.end())
			{
				storages[i] = kept->second.storage;
				if (kept->second.followed)
					render::request_storage(storages[i]);
			}
			else
				return "unknown buffer: " + inputs[i].name;
		}
		params[0] = (float)time;
		return render::compute(entry->second.shader, params.data(), storages.data(), (int)inputs.size(), std::clamp(count, 1, max_compute_count))
			? std::string() : "the computation cannot start";
	}

	const std::vector<float>& read_buffer(const std::string& name)
	{
		static const std::vector<float> none;
		const auto it = buffers.find(name);
		if (it == buffers.end())
			return none;
		it->second.followed = true;
		render::read_storage(it->second.storage, it->second.values);
		return it->second.values;
	}

	void release_buffers(const void* owner)
	{
		std::erase_if(buffers, [owner](const auto& item) {
			const bool gone = item.second.owner == owner;
			if (gone)
				render::destroy_storage(item.second.storage);
			return gone;
		});
	}
}
