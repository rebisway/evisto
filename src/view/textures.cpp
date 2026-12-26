// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/textures.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#ifdef _WIN32
#include <Windows.h>
#endif
#include "imgui_app_render.h"
#include <chrono>
#include <fstream>
#include <iterator>
#include <vector>

// The formats offered for the images; the decoders of the others are left out, their files may be forged
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_ONLY_TGA
#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

namespace view
{
	// Whole file as bytes; on Windows the UTF-8 path is converted to UTF-16 (a narrow path would use the ANSI code page)
	static bool read_file(const std::string& path, std::vector<unsigned char>& data)
	{
#ifdef _WIN32
		const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
		std::wstring wide(n > 0 ? n - 1 : 0, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), n);
		std::ifstream in(wide, std::ios::binary);
#else
		std::ifstream in(path, std::ios::binary);
#endif
		if (!in)
			return false;
		data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
		return !data.empty();
	}

	static constexpr size_t max_file = 256u << 20;		// the decoder counts in int
	static constexpr int max_side = 16384;				// the largest texture of most graphics cards

	// The pixels in RGBA, null when the file is not an image or is too large
	static unsigned char* decode(const std::vector<unsigned char>& file, int& w, int& h)
	{
		int channels = 0;
		if (file.size() > max_file || !stbi_info_from_memory(file.data(), (int)file.size(), &w, &h, &channels) || w > max_side || h > max_side)
			return nullptr;
		return stbi_load_from_memory(file.data(), (int)file.size(), &w, &h, &channels, 4);
	}

	const Texture& Textures::get(const std::string& path)
	{
		auto it = _cache.find(path);
		if (it != _cache.end())
			return it->second;

		Texture tex;
		std::vector<unsigned char> file;
		int w = 0, h = 0;
		unsigned char* pixels = read_file(path, file) ? decode(file, w, h) : nullptr;
		if (!pixels)
			Logger::error("cannot load the image " + path);
		else
		{
			tex.id = (uint64_t)imgui_app::render::create_texture(w, h, imgui_app::render::Format::RGBA, true, false, pixels);
			stbi_image_free(pixels);
			tex.width = w;
			tex.height = h;
		}
		return _cache.insert({ path, tex }).first->second;
	}

	const Texture& Textures::get_soon(const std::string& path)
	{
		static const Texture waiting{ 0, 0, 0, true };
		static constexpr double budget = 0.012;		// seconds by frame; one image at least is read
		if (!_progressive || _cache.count(path))
			return get(path);
		if (_spent > budget)
			return waiting;
		const auto start = std::chrono::steady_clock::now();
		const Texture& texture = get(path);
		_spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
		return texture;
	}

	void Textures::retry(const std::string& path)
	{
		if (const auto it = _cache.find(path); it != _cache.end() && !it->second.valid())
			_cache.erase(it);
	}

	void Textures::clear()
	{
		for (auto& [path, tex] : _cache)
			if (tex.id)
				imgui_app::render::destroy_texture((ImTextureID)tex.id);
		_cache.clear();
	}
}
