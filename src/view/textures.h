// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Images as textures, loaded on first use and kept until cleared. Textures have mipmaps: an image stays smooth
// when the wheel is seen from far away.

#pragma once
#ifndef _TEXTURES_H
#define _TEXTURES_H

#include "imgui.h"
#include <cstdint>
#include <map>
#include <string>

namespace view
{
	struct Texture
	{
		uint64_t id = 0;						// 0 = the file could not be read
		int width = 0, height = 0;
		bool valid() const { return id != 0; }
		ImTextureRef ref() const { return ImTextureRef((ImTextureID)id); }
	};

	class Textures
	{
	public:
		~Textures() { clear(); }
		// Texture of an image file (absolute path); a failed load is remembered and not retried
		const Texture& get(const std::string& path);
		// The next get() reads the file again, if it could not be read
		void retry(const std::string& path);
		// Deletes every texture (needs the graphics context)
		void clear();

	private:
		std::map<std::string, Texture> _cache;
	};
}

#endif
