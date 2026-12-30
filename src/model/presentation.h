// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A presentation is a folder: presentation.json (title, slides, widgets) and assets/ (images and other files,
// referenced by paths relative to the folder, so the folder can be moved or copied).

#pragma once
#ifndef _PRESENTATION_H
#define _PRESENTATION_H

#include "common/curve.h"
#include "model/widget.h"
#include "model/project.h"
#include "model/application.h"
#include "model/wire_mode.h"
#include "model/widgets/content.h"
#include <map>
#include <memory>
#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace model
{
	// Where the slides go: on a wheel around the title, along an S path, on a line, on a grid, where the author puts them, or
	// in stars (each centre slide has the slides that follow it around it)
	enum class LayoutKind { Wheel, Snake, Line, Grid, Free, Star, Spiral, Tree, Nested, Rectangle };
	static constexpr int layout_kinds = 10;
	// What is drawn under the widgets of a slide; with None only the widgets are seen
	enum class SlideShape { Disc, Square, None };
	// How the background image covers the screen: stretched, filled (cropped, proportions kept), tiled, or centred at
	// its own size
	enum class BackgroundMode { Stretch, Fill, Tile, Center };

	// A line chosen by the user from the slide that holds it to any other, whatever the layout and their order
	struct SlideLink
	{
		int to = 0;									// Slide::id of the other end
		float bend = 0.15f;							// height of the curve over the distance, on the left when negative; 0 = straight
		uint32_t color = 0x5AA0FFFF;
		float width = 16.0f;						// slide units
		ShapeWidget::Dash dash = ShapeWidget::Dash::Solid;
		ShapeWidget::Head heads[2] = { ShapeWidget::Head::None, ShapeWidget::Head::Triangle };
	};

	// A review note pinned on a slide, with its replies; seen in creation mode only
	struct Comment
	{
		struct Message { std::string author, date, text; };
		float x = 0.0f, y = 0.0f;					// on the slide, slide units
		bool done = false;							// settled: hidden unless asked for
		std::vector<Message> messages;				// the first one, then the replies
	};

	// Look shared by widgets other than texts: the colours and sizes of the widget it was made from
	struct WidgetStyle
	{
		std::string name;							// unique in the presentation
		std::shared_ptr<const Widget> look;
	};

	// Whether widgets of this type can have a style of their own
	bool has_look(const Widget& widget);
	// Gives `to` the colours and sizes of `from`, of the same type; true when that changed something
	bool copy_look(const Widget& from, Widget& to);

	struct Slide
	{
		static constexpr float min_scale = 0.05f, max_scale = 20.0f;
		std::string title;
		std::string notes;							// speaker notes, shown on the presenter screen only
		std::vector<Comment> comments;
		float rehearsed = 0.0f;						// seconds spent on it at the last rehearsal; 0 = never rehearsed
		// Centre in world units, used when the slide is freely placed
		float x = 0.0f, y = 0.0f;
		// Size of a freely placed slide, in the units of the presentation; 0 = the diameter of the others
		float width = 0.0f, height = 0.0f;
		bool placed = false;
		bool free_placement = false;			// independent of the automatic layout
		bool is_free(LayoutKind layout) const { return layout == LayoutKind::Free || free_placement; }
		bool center = false;						// star layout: the slides after this one, up to the next centre, go around it
		int id = 0;									// given when a link reaches the slide: it follows it when the order changes; 0 = none
		std::vector<SlideLink> links;
		std::string opens;							// another presentation the slide leads to, as the target of a widget; empty = none
		int level = 1;								// tree layout: 1 under the first slide, 2 under the last slide of level 1 before it...
		float angle = 0.0f;							// degrees, clockwise; the view turns with the slide
		float scale = 1.0f;							// of the slide and of what it holds, whatever the layout
		bool visible = true;						// false: skipped by the talk, where only a jump by a script shows it
		bool locked = false;						// creation mode: neither it nor its widgets change
		std::string routes;							// names of the routes which show it, separated by commas
		// Indices of the widgets in the order of the talk, which may differ from the order they are drawn in
		std::vector<int> step_order() const
		{
			std::vector<int> order(widgets.size());
			for (size_t i = 0; i < order.size(); i++)
				order[i] = (int)i;
			auto key = [&](int i) { return widgets[i]->step > 0 ? widgets[i]->step : (int)widgets.size() + 100000; };
			std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return key(a) < key(b); });
			return order;
		}
		// Place of a widget in that order; -1 for the whole slide
		int step_rank(int widget) const
		{
			const std::vector<int> order = step_order();
			const auto it = std::find(order.begin(), order.end(), widget);
			return it == order.end() ? -1 : (int)(it - order.begin());
		}
		// The names of `routes`, without their surrounding spaces
		std::vector<std::string> route_names() const
		{
			std::vector<std::string> names;
			for (size_t from = 0; from < routes.size();)
			{
				const size_t to = std::min(routes.find(',', from), routes.size());
				const size_t first = routes.find_first_not_of(" \t", from), last = routes.find_last_not_of(" \t", to - 1);
				if (first < to && last != std::string::npos && last >= first)
					names.push_back(routes.substr(first, last - first + 1));
				from = to + 1;
			}
			return names;
		}
		// Wires reaching its widgets: -1 = as in the preferences
		int wire_style = -1;						// curved, straight, right angles, around the widgets
		int wire_labels = -1;						// the name of the channel: 0 hidden, 1 shown
		// Creation mode: lines placed by hand, which the widgets snap to; vertical ones (x), then horizontal ones (y)
		std::vector<float> guides[2];
		bool still = false;							// its steps keep the whole slide in view instead of going to each widget
		// For its widgets which are bodies: metres per second squared, 100 slide units being one metre; whether its edge holds them
		float gravity = 9.81f;
		bool closed = true;
		bool hidden = false;						// not saved: not shown now
		Transition transition = Transition::Default;	// to reach the slide, and its widgets that have none
		std::vector<std::unique_ptr<Widget>> widgets;	// in navigation order

		Slide() = default;
		Slide(Slide&&) = default;
		Slide& operator=(Slide&&) = default;
		Slide clone() const;
		static Slide from_json(const json::Value& value);
		json::Value to_json() const;
	};

	// A named look shared by texts. The widgets of a style hold a copy of its values, kept equal to it
	struct TextStyle
	{
		std::string name;							// unique in the presentation
		std::string font;							// file of the fonts folder; empty = default font
		float size = 48.0f;							// slide units
		uint32_t color = 0xFFFFFFFF;
		TextWidget::Align align = TextWidget::Align::Left;
	};

	// Brings the numbers of a file back to what can be drawn: a size of 1e38 would overflow the geometry. The scales and values of
	// the instruments, controls, blocks and tables keep a wider range
	void bound_numbers(json::Value& value);

	// Information about the document. Nothing is filled in by Evisto but the dates: a name is always typed by its owner
	struct Meta
	{
		std::string author, organization, description, comment, copyright, license, version, keywords, sources;
		std::string created, modified;				// "2026-12-19"; empty = unknown
		json::Value other = json::Value::object();	// members of other programs, kept as they are

		void read(const json::Value& v);
		json::Value to_json() const;				// without members when there is nothing to write
		static std::string today();
	};

	class Presentation
	{
	public:
		static constexpr const char* file_name = "presentation.json";
		static constexpr const char* assets_folder = "assets";
		static constexpr const char* thumbnail_name = "thumbnail.png";	// the overview, written at each save
		static constexpr int format_version = 1;

		std::string title;
		std::string sample_type;					// of an example: the submenu of Help > Examples which lists it
		std::string language = "fr";				// of the texts, for spelling and grammar: "fr", "en_US"...
		LayoutKind layout = LayoutKind::Rectangle;
		int layout_columns = 0;						// slides per row of the S path and of the grid; 0 = automatic
		float layout_spacing = 1.25f;				// distance between the centres of neighbour slides, in diameters
		SlideShape slide_shape = SlideShape::Square;
		// Widgets are placed in the square around a slide (slide units, origin at its top left corner)
		float slide_diameter = 1200.0f;
		float wheel_radius = 0.0f;					// distance from the centre of the wheel to the centre of a slide; 0 = automatic
		uint32_t slide_color = 0x2A2E38FF;			// background of the slides, 0xRRGGBBAA
		uint32_t title_color = 0xEBEBF0FF;			// title of the presentation, at the centre of the wheel
		float title_scale = 1.0f;					// size of the title, as a factor of the default size
		float slide_border = 8.0f;				// width of the circle drawn around each slide, slide units; 0 = none
		uint32_t slide_border_color = 0x000000FF;
		float ring = 28.0f;							// width of the link between the slides, along the layout; 0 = none
		uint32_t ring_color = 0x454B5AFF;
		bool free_links = false;					// the free layout draws the links too: slides placed by hand rarely follow a path
		Highlight highlight;						// of the widgets that have none of their own
		std::string theme;							// colour theme last given (model::themes); empty = the default one
		const Highlight& highlight_of(const Widget& w) const { return w.own_highlight ? w.highlight : highlight; }
		bool slide_numbers = true;
		// Layers, by name (Widget::layer): the widgets of a hidden one are shown nowhere, the ones of a locked one not edited
		std::set<std::string> hidden_layers, locked_layers;
		WireMode talk_wires = WireMode::Hidden;	// channel wires during the talk
		bool tree_across = false;					// tree layout: grows to the right instead of down
		float duration = 0.0f;						// planned length of the talk, minutes; 0 = none
		bool loop = false;							// the talk starts again after its last step, and goes back before its first one
		bool autostart = false;						// the talk starts when the presentation is opened
		bool full_script = false;					// a talk with one script widget alone starts on it, full screen as with F11
		// Presentations opened after the last step and before the first one, as the targets of the links ("other.evo#3");
		// empty = none; the loop comes first
		std::string after, before;
		// Image behind the talk, fixed on the screen: it moves neither with the zoom nor with the view; empty = the
		// colour of the background only
		std::string background_image;				// relative to the folder
		BackgroundMode background_mode = BackgroundMode::Fill;
		float background_opacity = 1.0f;			// 0..1, over the colour of the background
		Transition transition = Transition::Fly;	// of the steps that have none of their own (never Default)
		float transition_duration = 0.7f;			// seconds, of every transition but the flight, which follows the preferences
		Curve transition_curve;						// pace of the transitions, and of the moves of the view during the talk
		Opening opening = Opening::None;			// played when the presentation starts
		float opening_duration = 3.0f;				// seconds
		std::string script_data;					// what its scripts keep (ui.data), as JSON; empty = nothing
		// Values the channels take at the opening and at each restart, by name, as typed
		std::map<std::string, std::string> initial_values;
		// Arbitration of the sources of a channel, by name; see core::arbitrated()
		std::map<std::string, std::string> channel_rules;
		// Writes per second and smallest change of a channel, by name; see core::Limit
		std::map<std::string, std::array<double, 2>> channel_limits;
		Meta meta;
		std::vector<TextStyle> styles;
		std::vector<WidgetStyle> widget_styles;
		std::vector<Slide> slides;
		std::vector<Project> projects;
		// the texts of the "@KEY" labels, by language (see common/i18n.h)
		std::map<std::string, std::map<std::string, std::string>> translations;
		// the languages of those texts, as declared in the properties: code ("fr-fr") and name
		std::vector<std::pair<std::string, std::string>> text_languages;
		std::vector<Application> apps;		// slides used as programs of their own, in tabs
		bool app_mode = false;				// opened as its applications alone, without the wheel of slides
		// Set in a data file: the presentation it keeps the data of, from its own folder or absolute; empty in a model
		std::string model_file;
		// Takes what was filled in while using `from`: script data, poll votes and projects
		void take_data(const Presentation& from);
		// Id of the slide at `index`, given to it when it has none
		int identify(int index);
		Project* project(int id) { for(auto& p:projects) if(p.id==id) return &p; return nullptr; }
		const Project* project(int id) const { for(const auto& p:projects) if(p.id==id) return &p; return nullptr; }

		// Index of the slide of an id; -1 if none
		int slide_of(int id) const;
		// Links two slides and returns the index of the link in the first one, the one that is already there if any; -1 = refused
		int link_slides(int from, int to);
		// Drops the links to slides that no longer exist
		void clean_links();

		// Null when there is no style of that name
		TextStyle* style(const std::string& name);
		// Null when there is no style of that name for this type of widget
		const WidgetStyle* widget_style(const std::string& name, WidgetType type) const;
		// New style from the look of a widget, named "base" or "base 2"...; the widget takes it
		void add_widget_style(Widget& from, const std::string& base);
		// The style of a widget takes its look, and so do all the widgets of the style
		void update_widget_style(const Widget& from);
		void remove_widget_style(const std::string& name);
		// Gives every styled text and widget the values of its style; a name without a style is dropped
		void apply_styles();
		// New style from the look of a text, named "base" or "base 2"...; the text takes it
		void add_style(TextWidget& from, const std::string& base);
		// The style of a text takes its look, and so do all the texts of the style
		void update_style(const TextWidget& from);
		// False when the new name is empty or taken
		bool rename_style(const std::string& name, const std::string& new_name);
		// The texts of the style keep their look
		void remove_style(const std::string& name);

		static const char* layout_name(LayoutKind kind);
		static const char* shape_name(SlideShape shape);
		static const char* background_mode_name(BackgroundMode mode);

		// Folder of the presentation; empty while it was never saved
		const std::string& folder() const { return _folder; }
		// Changes the folder without writing anything
		void use_folder(const std::string& folder) { _folder = folder; }
		// Whether a path read in a presentation stays in its folder: relative, without "..", drive, share nor device
		static bool inside(const std::string& relative);
		// Absolute path of a file referenced relative to the folder; empty when it would leave the folder
		std::string path_of(const std::string& relative) const;

		// Reads <folder>/presentation.json; on failure the presentation is left unchanged and `error` says why
		bool load(const std::string& folder, std::string& error);
		// Writes <folder>/presentation.json and creates assets/; the folder becomes the folder of the presentation
		bool save(const std::string& folder, std::string& error);

		json::Value to_json() const;
		// Replaces the content (not the folder) by the one of a JSON object written by to_json
		void read(const json::Value& root);
		// Copies a file into assets/ under a free name; returns its path relative to the folder, empty on failure
		std::string import_asset(const std::string& source, std::string& error);

	private:
		std::string _folder;
	};
}

#endif
