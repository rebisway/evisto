// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Library of widgets: one window that lists the widgets Evisto brings and the widget files (.evw) of the user. The user finds
// a widget by category or by name, reads what it does and adds it to the slide.

#pragma once
#include "app/window_zoom.h"
#include "imgui.h"
#include "model/widgets/content.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace model
{
	class Presentation;
	struct PluginInfo;
}
namespace view { class Textures; }

namespace ui
{
	class ObjectLibrary;
	class WidgetFiles;
	struct Preferences;
	struct SlideModel;

	class WidgetsWindow
	{
	public:
		// What the window asks of the application; the additions go to the current slide
		struct Actions
		{
			std::function<void(int id)> add_builtin;
			std::function<void(const std::string& file)> add_file;
			std::function<void(model::ShapeWidget::Kind)> add_shape;
			std::function<bool(model::ShapeWidget::Kind&)> shape_grid;	// true: one was picked
			std::function<void()> data_menu;
			std::function<void()> export_selection;
			std::function<void(const model::PluginInfo&)> show_guide;
			std::function<void(const std::string& code)> review_script;
			std::function<void(SlideModel&)> adopt;	// gives it the look of the presentation
			std::function<void(const SlideModel*, const ImVec2& a, const ImVec2& b)> draw_model;
			std::function<std::string(const model::Widget&)> label;
			std::function<void(const std::string&)> status;
			std::function<void()> save_preferences;
		};
		WidgetsWindow(const model::Presentation& presentation, Preferences& prefs, view::Textures& textures, WidgetFiles& files, ObjectLibrary& objects, Actions actions);
		~WidgetsWindow();
		bool show = false;
		// `locked`: nothing can be added to the current slide
		void draw(ImFont* mono, bool active, bool locked, bool has_selection);
		void pick(int category, const std::string& key = {});	// key: "b<id>" or "f<file>"
		void show_own() { _origin = 2; }
		void reread();								// a widget file changed: its preview is made again

	private:
		void clear_picture();
		void sample_picture(int id);
		std::unique_ptr<SlideModel> picture(int id);
		void read_preview(const std::string& file);
		void used(const std::string& key);			// first of the recent ones

		const model::Presentation& _presentation;
		Preferences& _prefs;
		view::Textures& _textures;
		WidgetFiles& _files;
		ObjectLibrary& _objects;
		Actions _actions;
		// Picture of the widget picked: a slide of its own, and the working folder of its files
		std::unique_ptr<SlideModel> _model;
		std::string _model_key, _work;
		std::map<int, std::unique_ptr<SlideModel>> _icons;	// the small pictures of the list, by entry
		struct Preview { std::string file; std::vector<std::string> items; bool script = false; };
		Preview _preview;
		WindowZoom _zoom;
		float _side = 0.0f, _list = 0.0f;			// widths of the first two panes in pixels, 0 = not set yet; the third takes the rest
		int _origin = 0, _category = -1;			// 0 all, 1 delivered (with a category), 2 the user's, 3 favourites, 4 recent
		std::string _find, _pick, _delete;			// pick: "b<id>" or "f<file>"
	};
}
