// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets: the pieces of a slide (text, image, code). A widget has a frame in slide units (origin at the top left
// of the slide) and the properties of its type. Each type reads and writes its own JSON members.

#pragma once
#include "model/wire_mode.h"
#ifndef _WIDGET_H
#define _WIDGET_H

#include "common/json.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <map>
#include <string>
#include <vector>

namespace model
{
	struct Point { float x = 0.0f, y = 0.0f; };
	struct Rect { float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f; };

	// Colour as 0xRRGGBBAA, written "#RRGGBBAA"
	std::string color_to_text(uint32_t rgba);
	uint32_t color_from_text(const std::string& text, uint32_t fallback);

	enum class WidgetType { Text, Image, Code, Shape, Script, Media, Drawing, Data, Form, Qr, Camera, Clock, Poll, Instrument, Control, Block, Gear, Connection, TruthTable, Speaker, Audio, Algorithm, Gantt, Kanban, Generative, Physics };
	enum class PortType { Control, Midi, Audio };
	const char* type_name(WidgetType type);

	// What Alt+click on a widget does during the talk
	// Action: a name the scripts read with ui.action(name)
	enum class LinkKind { None, Url, File, Command, Presentation, Action };
	const char* link_name(LinkKind kind);

	// How the view reaches a step of the talk: the camera flies there, the new view fades in over the old one, or the
	// old view slides away like a page and uncovers the new one, or the picture turns over like a card, or the view goes
	// through the old one to reach the new one behind it. Default: the one of the slide, then of the presentation.
	enum class Transition { Default, Fly, Fade, Page, Flip, Zoom };
	const char* transition_name(Transition t);
	Transition transition_from_name(const std::string& name, Transition fallback);

	// How a widget comes into view during the talk: None = shown with its slide; the others keep it out of view until the
	// talk reaches it (or, for a widget that is not a step, the next step after it), then fade it in, move it in from
	// below, from the left or from the right, grow it, or grow it past its size and back
	enum class Appear { None, Fade, Rise, Left, Right, Zoom, Pop };
	const char* appear_name(Appear a);
	Appear appear_from_name(const std::string& name, Appear fallback);

	// What the physics of its slide makes of a widget during the talk: nothing, an obstacle, or a body which falls and bounces
	enum class Body { None, Fixed, Free };
	const char* body_name(Body b);
	Body body_from_name(const std::string& name);

	// How the whole talk comes on screen when the presentation starts: the one that suits the layout, the view goes back
	// from a close-up, a point grows, the slides turn and slow down, come in from the left, appear one after another, are
	// dealt from a pile in the middle, follow their path in a line, unfold from the centre, fall from the top, gather from
	// all sides, or the view flies over them before it goes back
	enum class Opening { None, Auto, ZoomOut, Grow, Spin, Enter, Appear, Deal, Follow, Unfold, Drop, Gather, Tour };
	const char* opening_name(Opening o);
	Opening opening_from_name(const std::string& name, Opening fallback);

	// How the focused widget stands out during the talk, outside the creation mode: the rest is dimmed and blurred, the widget
	// lifted on a card
	struct Highlight
	{
		float dim = 0.5f;							// opacity of the veil over the rest, 0..1; 0 = none
		float shadow = 0.6f;						// strength of the card and its shadow, 0..1; 0 = none
		float frame = 0.0f;							// width of the frame, slide units; 0 = none
		uint32_t frame_color = 0x5AA0FFFF;
		float glow = 0.0f;							// size of the glow around the widget, fraction of the mean of its sides; 0 = none
		uint32_t glow_color = 0xFFC84AFF;			// golden
		float zoom = 0.0f;							// how much larger the widget becomes, 0..max_zoom; 0 = not at all
		float blur = 0.0f;							// of the rest, 0..1; 0 = none
		static constexpr float max_zoom = 0.5f;

		// The members are called `prefix` + name; the ones absent keep their value
		void read(const json::Value& value, const std::string& prefix);
		void write(json::Value& value, const std::string& prefix) const;
	};

	class Widget
	{
	public:
		virtual ~Widget() = default;
		virtual WidgetType type() const = 0;
		virtual std::unique_ptr<Widget> clone() const = 0;

		// A new widget of a type with its default properties
		static std::unique_ptr<Widget> create(WidgetType type);
		// Null when the type is unknown
		static std::unique_ptr<Widget> from_json(const json::Value& value);
		json::Value to_json() const;
		// The lengths of its content, in slide units, which follow its frame when it is scaled: text size, stroke...
		std::vector<float*> lengths();

		Rect frame{ 0.0f, 0.0f, 400.0f, 300.0f };
		float angle = 0.0f;							// degrees, clockwise, around the centre of the frame
		// Where it is seen: at its frame, unless the physics of its slide has moved it
		struct Place { Rect frame; float angle = 0.0f; bool resting = true; };
		std::optional<Place> moved;					// not saved
		Place place() const { return moved ? *moved : Place{ frame, angle }; }
		Transition transition = Transition::Default;	// to reach this widget
		bool own_highlight = false;					// true: `highlight`, false: the one of the presentation
		Highlight highlight;
		LinkKind link = LinkKind::None;
		// Url: address; File: path, relative to the folder of the presentation or absolute; Command: command line,
		// run in the folder of the presentation; Presentation: path of another one, with #3 at its end to start at its third slide
		std::string target;
		int id = 0;									// names the widget in its slide once a connector is attached to it; 0 = none
		int group = 0;								// widgets of a slide with the same number are selected and moved together; 0 = none
		std::string tooltip;						// shown when the mouse rests on the widget; empty = none
		json::Value plugin;							// name and guide of the widget file it came from (PluginInfo); null = none
		// false: not a step of the talk (a title, a decoration): the arrows skip it and a click on it frames its slide
		int step = 0;								// place in the talk of its slide; 0: after the numbered ones, as listed
		std::string widget_style;				// name of its style (Presentation::widget_styles); empty = none
		bool focusable = true;
		bool visible = true, active = true;		// current visibility and activation, evaluated from the channels
		bool mirror_ports = false;
		// Waypoints of the wires which reach an input, by input: x, y pairs from the centre of the slide, in slide diameters
		std::map<int, std::vector<float>> wire_points;
		// Visibility of the wires which reach an input, by input; absent: as the presentation says
		std::map<int, WireMode> wire_modes;
		std::string layer;							// name of its layer; empty = none
		bool locked = false;						// creation mode: selected, but not moved, edited or deleted
		// Sides of the slide the widget stays attached to when an application tab is larger; two opposite sides stretch it
		enum Anchor { AnchorLeft = 1, AnchorRight = 2, AnchorTop = 4, AnchorBottom = 8 };
		int anchors = 0;
		std::string visible_if = "on", enabled_if = "on";	// channel names or conditions; empty also means on
		void set_visibility(bool on) { visible_if = on ? "on" : "off"; visible = on; }
		bool hidden = false;						// not saved: not shown during the talk
		Appear appear = Appear::None;
		float appear_duration = 0.6f;				// seconds
		float appear_delay = 0.0f;					// seconds between the step and the start of the appearance
		Body body = Body::None;
		float friction = 0.5f, bounce = 0.4f;		// of its body, 0..1
		bool can_be_body() const;					// drawn whole by the view, unlike a script or a form, and not held by its ends
		bool unbuilt = false;						// not saved: kept out of view by `appear` until the talk reaches it; still a step
		double appear_start = -1.0;					// not saved: when it came into view; < 0 = shown at once
		float appear_progress = 1.0f;				// not saved: 0..1, how far its appearance has gone

	protected:
		virtual void read(const json::Value& value) = 0;
		virtual void write(json::Value& value) const = 0;
	};

	inline constexpr const char* logic_names[] = { "AND", "OR", "XOR", "NOT", "NAND", "NOR", "XNOR", "BUF" };
}

#endif
