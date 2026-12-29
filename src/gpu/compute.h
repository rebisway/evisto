// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Compute shaders, and the buffers they read and write: named, as the passes are, and kept on the graphics card. Vulkan only

#pragma once
#include "common/transform.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace gpu
{
	constexpr size_t max_buffer_bytes = 64 << 20;
	constexpr int max_compute_count = 1 << 20;

	// Makes the buffer `name` for `owner`, or keeps the one of the same size; `created` tells which. `data` (floats) fills it, else a new
	// one holds zeros. `items` elements of `vectors` vec4. Returns why it cannot be made
	std::string open_buffer(const std::string& name, int items, int vectors, std::span<const float> data, const void* owner, bool& created);
	bool has_buffer(const std::string& name);
	// A buffer to draw copies from, laid out as Transform: its storage (imgui_app::render::Storage), or 0 and why
	std::uintptr_t find_places(const std::string& name, int& copies, std::string& error);

	// A buffer of a computation: one of open_buffer(), or places sent to the card, which the shader reads under this name
	struct ComputeInput
	{
		std::string name;
		std::optional<std::span<const Transform>> places;
	};
	// Calls compute(i) of `code` for each i below `count`, without waiting for the end; `params` are the eight vec4 it reads, of which the
	// first two floats are the time and the count. Returns the log of the compiler, or another error
	std::string compute(const std::string& code, std::span<const ComputeInput> buffers, std::array<float, 32> params, double time, int count);

	// The last values which came back from the card, one or two frames late: the first call asks for them. Empty until they arrive
	const std::vector<float>& read_buffer(const std::string& name);

	// All those of an owner
	void release_buffers(const void* owner);
}
