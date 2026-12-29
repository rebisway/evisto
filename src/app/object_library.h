// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Media library: the objects drawn for Evisto (objects/<order>-<category>/<name>.svg, beside the program), the images and
// drawings the user keeps, and any file of the computer. Images are added as images, SVG and DXF files as drawings.

#pragma once
#include <functional>
#include <string>
#include <vector>

namespace view
{
	class Renderer;
	class Textures;
}

namespace ui
{
	class ObjectLibrary
	{
	public:
		struct Entry { std::string path, label; };
		struct Category { std::string order, label, folder; bool own = false; std::vector<Entry> objects; };
		// What the window asks of the application; both add to the current slide and tell whether they could
		struct Actions
		{
			std::function<bool(const std::string&)> add_file;		// of the computer, as an image or a drawing
			std::function<bool(const std::string&)> add_object;		// of the library, at the size of a detail
			std::function<void(const std::string&)> status;
		};
		bool show = false;
		int current = 0;							// category shown
		void open() { show = true, _once = 0; }
		void open_once() { show = true, _once = 1; }	// closes once an element is inserted
		void draw(view::Renderer& renderer, view::Textures& textures, const Actions& actions);

		void load();
		const std::vector<Category>& categories();	// read when they are not yet
		static bool is_media(const std::string& path);
		static bool is_drawing(const std::string& path);
		// Objects of the user, in <data>/objects/<category>/<name>.svg: a folder of SVG files becomes a category
		int import_folder(const std::string& folder);	// number of files taken; 0 = none
		bool add_files(const std::vector<std::string>& files, const std::string& category);
		bool rename(const std::string& path_or_folder, const std::string& name);
		bool remove(const std::string& path_or_folder);

	private:
		static std::string own_root();
		void question();

		std::vector<Category> _categories;
		bool _keep = false;							// the browsed file joins the elements of the user
		int _once = 0;								// opened to insert one element: 1 asked, 2 shown
		std::string _filter;
		struct Ask { int kind = 0; std::string target, text; };	// 1 rename, 2 delete: the question being asked
		Ask _ask;
	};
}
