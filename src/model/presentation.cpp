// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/presentation.h"
#include "imgui_app_platform.h"
#include <filesystem>

namespace platform = imgui_app::platform;

namespace model
{
	// std::filesystem path from UTF-8 (on Windows a narrow string would be read in the ANSI code page)
	static std::filesystem::path fs_path(const std::string& utf8)
	{
		return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
	}

	Slide Slide::clone() const
	{
		Slide copy;
		copy.title = title;
		copy.notes = notes;
		for (const auto& w : widgets)
			copy.widgets.push_back(w->clone());
		return copy;
	}

	std::string Presentation::path_of(const std::string& relative) const
	{
		return platform::combine(_folder, relative);
	}

	bool Presentation::load(const std::string& folder, std::string& error)
	{
		std::string text;
		if (!platform::read_text(platform::combine(folder, file_name), text))
		{
			error = "cannot read " + platform::combine(folder, file_name);
			return false;
		}
		json::Value root;
		if (!json::parse(text, root) || root.type != json::Value::Object)
		{
			error = "invalid JSON in " + platform::combine(folder, file_name);
			return false;
		}

		Presentation p;
		p.read(root);
		p._folder = folder;
		*this = std::move(p);
		return true;
	}

	void Presentation::read(const json::Value& root)
	{
		Presentation& p = *this;
		p.slides.clear();
		p.title = root.str("title");
		if (!root.str("language").empty())
			p.language = root.str("language");
		p.slide_diameter = (float)root.num("slide_diameter", p.slide_diameter);
		p.wheel_radius = (float)root.num("wheel_radius", p.wheel_radius);
		p.slide_color = color_from_text(root.str("slide_color"), p.slide_color);
		p.title_color = color_from_text(root.str("title_color"), p.title_color);
		p.slide_border = (float)root.num("slide_border", p.slide_border);
		p.slide_border_color = color_from_text(root.str("slide_border_color"), p.slide_border_color);
		p.ring = (float)root.num("ring", p.ring);
		p.ring_color = color_from_text(root.str("ring_color"), p.ring_color);
		for (const json::Value& s : root.get("slides").items)
		{
			Slide slide;
			slide.title = s.str("title");
			slide.notes = s.str("notes");
			for (const json::Value& w : s.get("widgets").items)
				if (auto widget = Widget::from_json(w))			// an unknown type (newer version) is skipped
					slide.widgets.push_back(std::move(widget));
			p.slides.push_back(std::move(slide));
		}
	}

	std::string Presentation::import_asset(const std::string& source, std::string& error)
	{
		if (_folder.empty())
		{
			error = "the presentation has no folder yet";
			return "";
		}
		// a name not used yet in assets/: "photo.png", then "photo-2.png"...
		const std::string name = platform::file_name(source);
		const size_t dot = name.rfind('.');
		const std::string stem = dot == std::string::npos ? name : name.substr(0, dot), ext = dot == std::string::npos ? "" : name.substr(dot);
		std::string relative = std::string(assets_folder) + "/" + name;
		for (int i = 2; platform::exists(path_of(relative)); i++)
			relative = std::string(assets_folder) + "/" + stem + "-" + std::to_string(i) + ext;
		platform::make_directories(path_of(assets_folder));
		std::error_code ec;
		std::filesystem::copy_file(fs_path(source), fs_path(path_of(relative)), ec);
		if (ec)
		{
			error = "cannot copy " + source + ": " + ec.message();
			return "";
		}
		return relative;
	}

	json::Value Presentation::to_json() const
	{
		json::Value root = json::Value::object();
		root.set("format", format_version).set("title", title).set("language", language).set("slide_diameter", slide_diameter)
			.set("wheel_radius", wheel_radius).set("slide_color", color_to_text(slide_color)).set("title_color", color_to_text(title_color))
			.set("slide_border", slide_border).set("slide_border_color", color_to_text(slide_border_color))
			.set("ring", ring).set("ring_color", color_to_text(ring_color));
		json::Value slides_value = json::Value::array();
		for (const Slide& s : slides)
		{
			json::Value widgets = json::Value::array();
			for (const auto& w : s.widgets)
				widgets.add(w->to_json());
			slides_value.add(json::Value::object().set("title", s.title).set("notes", s.notes).set("widgets", std::move(widgets)));
		}
		root.set("slides", std::move(slides_value));
		return root;
	}

	bool Presentation::save(const std::string& folder, std::string& error)
	{
		// saved elsewhere: the assets go along
		if (!_folder.empty() && folder != _folder && platform::is_directory(path_of(assets_folder)))
		{
			std::error_code ec;
			std::filesystem::copy(fs_path(path_of(assets_folder)), fs_path(platform::combine(folder, assets_folder)),
				std::filesystem::copy_options::recursive | std::filesystem::copy_options::skip_existing, ec);
			if (ec)
			{
				error = "cannot copy the assets to " + folder + ": " + ec.message();
				return false;
			}
		}
		platform::make_directories(platform::combine(folder, assets_folder));
		const std::string path = platform::combine(folder, file_name);
		if (!platform::write_text(path, json::dump(to_json()) + "\n"))
		{
			error = "cannot write " + path;
			return false;
		}
		_folder = folder;
		return true;
	}
}
