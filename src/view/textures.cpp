// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/textures.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#ifdef _WIN32
#include <Windows.h>
#endif
#ifdef __APPLE__
#include <OpenGL/gl3.h>
#else
#include <GL/gl.h>
#endif
#include <GLFW/glfw3.h>
#include <fstream>
#include <iterator>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

// Constants above OpenGL 1.1 (the headers of Windows stop there)
#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace view
{
	// glGenerateMipmap is OpenGL 3.0: loaded at run time
	using GenerateMipmap = void (APIENTRY*)(unsigned int target);

	static GenerateMipmap generate_mipmap()
	{
		static GenerateMipmap f = (GenerateMipmap)glfwGetProcAddress("glGenerateMipmap");
		return f;
	}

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

	const Texture& Textures::get(const std::string& path)
	{
		auto it = _cache.find(path);
		if (it != _cache.end())
			return it->second;

		Texture tex;
		std::vector<unsigned char> file;
		int w = 0, h = 0, channels = 0;
		unsigned char* pixels = read_file(path, file) ? stbi_load_from_memory(file.data(), (int)file.size(), &w, &h, &channels, 4) : nullptr;
		if (!pixels)
			Logger::error("cannot load the image " + path);
		else
		{
			const GenerateMipmap mipmap = generate_mipmap();
			glGenTextures(1, &tex.id);
			glBindTexture(GL_TEXTURE_2D, tex.id);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
			if (mipmap)
				mipmap(GL_TEXTURE_2D);
			stbi_image_free(pixels);
			tex.width = w;
			tex.height = h;
		}
		return _cache.insert({ path, tex }).first->second;
	}

	void Textures::clear()
	{
		for (auto& [path, tex] : _cache)
			if (tex.id)
				glDeleteTextures(1, &tex.id);
		_cache.clear();
	}
}
