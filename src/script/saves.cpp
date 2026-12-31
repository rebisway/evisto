// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/saves.h"
#include "common/json.h"
#include "common/portable.h"
#include "common/sha256.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>

namespace fs = std::filesystem;

namespace saves
{
	namespace
	{
		std::string g_folder;
		std::map<std::string, std::string> g_pictures;	// paths already looked for, by the folder of the name; under g_mutex
		std::mutex g_mutex;							// step(io) runs in another thread than the application

		bool plain(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; }

		// The name of a folder: capitals and signs become %XX, since some systems mix them up or refuse them
		std::string encoded(const std::string& name)
		{
			std::string out;
			for (const unsigned char c : name)
			{
				char hex[4];
				std::snprintf(hex, sizeof(hex), "%%%02X", c);
				out += plain(c) ? std::string(1, (char)c) : hex;
			}
			return out;
		}

		std::string decoded(const std::string& folder)
		{
			std::string out;
			for (size_t i = 0; i < folder.size(); i++)
				if (folder[i] == '%' && i + 2 < folder.size())
					out += (char)std::strtol(folder.substr(i + 1, 2).c_str(), nullptr, 16), i += 2;
				else
					out += folder[i];
			return out;
		}

		fs::path place(const std::string& folder, const std::string& name) { return portable::utf8_path(folder) / encoded(name); }
		fs::path file(const std::string& folder, const std::string& name, int number) { return place(folder, name) / (std::to_string(number) + ".json"); }

		// The numbers of the versions, in order
		std::vector<int> numbers(const std::string& folder, const std::string& name)
		{
			std::vector<int> out;
			std::error_code error;
			for (fs::directory_iterator it(place(folder, name), error), end; !error && it != end; it.increment(error))
				if (const int number = std::atoi(it->path().stem().string().c_str()); number > 0 && it->path().extension() == ".json")
					out.push_back(number);
			std::sort(out.begin(), out.end());
			return out;
		}
	}

	void open(const std::string& document)
	{
		static std::string opened;
		if (document == opened)
			return;
		opened = document;
		const std::string root = imgui_app::platform::combine(portable::data_folder(), "saves");
		set_folder(document.empty() ? "" : imgui_app::platform::combine(root, sha256::hex(document).substr(0, 16)));
	}

	void set_folder(const std::string& folder)
	{
		const std::lock_guard lock(g_mutex);
		g_folder = folder;
	}

	std::string folder()
	{
		const std::lock_guard lock(g_mutex);
		return g_folder;
	}

	std::string refusal(const std::string& name)
	{
		return name.empty() || name.size() > 64 ? "the name of a save has 1 to 64 characters" : "";
	}

	std::vector<Version> versions(const std::string& folder, const std::string& name)
	{
		std::vector<Version> out;
		for (const int number : numbers(folder, name))
		{
			std::ifstream in(file(folder, name, number), std::ios::binary);
			std::string line;
			json::Value head;
			if (std::getline(in, line) && json::parse(line, head))
				out.push_back({ number, head.str("label"), head.num("time") });
		}
		return out;
	}

	std::vector<std::string> names(const std::string& folder)
	{
		std::vector<std::string> out;
		std::error_code error;
		for (fs::directory_iterator it(portable::utf8_path(folder), error), end; !error && it != end; it.increment(error))
			if (const std::string name = decoded(it->path().filename().string()); !numbers(folder, name).empty())
				out.push_back(name);
		std::sort(out.begin(), out.end());
		return out;
	}

	int save(const std::string& folder, const std::string& name, const std::string& value, int number, const std::string& label, int keep)
	{
		std::vector<int> known = numbers(folder, name);
		if (number <= 0)
			number = known.empty() ? 1 : known.back() + 1;
		const double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
		std::error_code error;
		fs::create_directories(place(folder, name), error);
		// written beside then renamed: a crash while writing keeps the former one
		const fs::path path = file(folder, name, number), temporary = fs::path(path).concat(".tmp");
		std::ofstream out(temporary, std::ios::binary);
		out << json::dump(json::Value::object().set("label", json::Value::of(label)).set("time", json::Value::of(now)), false) << '\n' << value;
		out.close();
		if (out)
			fs::rename(temporary, path, error);
		if (!out || error)
			return 0;
		if (std::find(known.begin(), known.end(), number) == known.end())
			known.push_back(number);
		std::sort(known.begin(), known.end());
		for (size_t i = 0; keep > 0 && i + (size_t)keep < known.size(); i++)
			if (known[i] != number)
				fs::remove(file(folder, name, known[i]), error);
		return number;
	}

	bool load(const std::string& folder, const std::string& name, int number, std::string& value)
	{
		if (number <= 0)
		{
			const std::vector<int> known = numbers(folder, name);
			if (known.empty())
				return false;
			number = known.back();
		}
		std::ifstream in(file(folder, name, number), std::ios::binary);
		std::string line;
		if (!std::getline(in, line))
			return false;
		value.assign(std::istreambuf_iterator<char>(in), {});
		return true;
	}

	bool save_picture(const std::string& folder, const std::string& name, const std::vector<unsigned char>& png)
	{
		std::error_code error;
		const fs::path here = place(folder, name);
		fs::create_directories(here, error);
		// another file each time: a texture is known by its path
		const auto now = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		const fs::path path = here / ("picture-" + std::to_string(now) + ".png");
		std::ofstream out(path, std::ios::binary);
		out.write(reinterpret_cast<const char*>(png.data()), (std::streamsize)png.size());
		out.close();
		if (!out)
			return false;
		std::vector<fs::path> old;
		for (fs::directory_iterator it(here, error), end; !error && it != end; it.increment(error))
			if (it->path().extension() == ".png" && it->path() != path)
				old.push_back(it->path());
		for (const fs::path& p : old)
			fs::remove(p, error);
		std::lock_guard lock(g_mutex);
		g_pictures.clear();
		return true;
	}

	std::string picture(const std::string& folder, const std::string& name)
	{
		const fs::path here = place(folder, name);
		const std::u8string text = here.u8string();
		const std::string key(text.begin(), text.end());
		std::lock_guard lock(g_mutex);
		const auto [entry, added] = g_pictures.try_emplace(key);
		std::error_code error;
		if (added)
			for (fs::directory_iterator it(here, error), end; !error && it != end; it.increment(error))
				if (it->path().extension() == ".png")
				{
					const std::u8string found = it->path().u8string();
					entry->second.assign(found.begin(), found.end());
				}
		return entry->second;
	}

	bool remove(const std::string& folder, const std::string& name, int number)
	{
		{
			std::lock_guard lock(g_mutex);
			g_pictures.clear();
		}
		std::error_code error;
		return number > 0 ? fs::remove(file(folder, name, number), error) : fs::remove_all(place(folder, name), error) > 0 && !error;
	}
}
