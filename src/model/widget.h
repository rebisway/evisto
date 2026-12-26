// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets: the pieces of a slide (text, image, code). A widget has a frame in slide units (origin at the top left
// of the slide) and the properties of its type. Each type reads and writes its own JSON members.

#pragma once
#include "generation/engines.h"
#include "model/wire_mode.h"
#ifndef _WIDGET_H
#define _WIDGET_H

#include "common/json.h"
#include "data/table.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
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

	enum class WidgetType { Text, Image, Code, Shape, Script, Media, Drawing, Data, Form, Qr, Camera, Clock, Poll, Instrument, Control, Block, Gear, Connection, TruthTable, Speaker, Audio, Algorithm, Gantt, Kanban, Generative };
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
		bool focusable = true;
		bool visible = true, active = true;		// current visibility and activation, evaluated from the channels
		bool mirror_ports = false;
		// Waypoints of the wires which reach an input, by input: x, y pairs from the centre of the slide, in slide diameters
		std::map<int, std::vector<float>> wire_points;
		// Visibility of the wires which reach an input, by input; absent: as the presentation says
		std::map<int, WireMode> wire_modes;
		bool locked = false;						// creation mode: selected, but not moved, edited or deleted
		std::string visible_if = "on", enabled_if = "on";	// channel names or conditions; empty also means on
		void set_visibility(bool on) { visible_if = on ? "on" : "off"; visible = on; }
		bool hidden = false;						// not saved: not shown during the talk
		Appear appear = Appear::None;
		float appear_duration = 0.6f;				// seconds
		float appear_delay = 0.0f;					// seconds between the step and the start of the appearance
		bool unbuilt = false;						// not saved: kept out of view by `appear` until the talk reaches it; still a step
		double appear_start = -1.0;					// not saved: when it came into view; < 0 = shown at once
		float appear_progress = 1.0f;				// not saved: 0..1, how far its appearance has gone

	protected:
		virtual void read(const json::Value& value) = 0;
		virtual void write(json::Value& value) const = 0;
	};

	// Markdown with a style applied to the whole text
	class TextWidget : public Widget
	{
	public:
		enum class Align { Left, Center, Right };
		static const char* align_name(Align a);
		static Align align_from_name(const std::string& name, Align fallback);
		WidgetType type() const override { return WidgetType::Text; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<TextWidget>(*this); }

		std::string markdown;
		std::string style;							// name of a text style of the presentation; empty = none
		std::string font;							// file of the fonts folder; empty = default font
		float size = 48.0f;							// slide units
		uint32_t color = 0xFFFFFFFF;
		Align align = Align::Left;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// Image file of the assets folder, cropped, rotated, then fitted into four corners (perspective)
	class ImageWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Image; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ImageWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		std::string pdf;							// a PDF of the assets: `file` is its page number `page` drawn as a picture; empty = none
		int page = 1;
		Rect crop{ 0.0f, 0.0f, 1.0f, 1.0f };		// part of the image kept, as fractions of its size
		float rotation = 0.0f;						// degrees, clockwise
		// Offsets of the corners (top left, top right, bottom right, bottom left) as fractions of the frame; all zero = no perspective
		std::array<Point, 4> corners{};
		uint32_t background = 0;					// 0xRRGGBBAA, behind the image; alpha 0 = transparent
		bool thumbnail = false;						// the thumbnail of the presentation it links to: kept up to date
		enum class Mask { None, Ellipse, Rounded, Hexagon, Star, Fade };	// Fade: an ellipse whose edge dissolves
		Mask mask = Mask::None;						// shape which the image is cut to
		float opacity = 1.0f;						// 0 to 1

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// Source code shown with syntax colouring
	class CodeWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Code; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<CodeWidget>(*this); }

		std::string code;
		std::string language;						// name of the colouring (cpp, python...)
		float size = 32.0f;							// slide units

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A drawn shape filling its frame. Lines and arrows cross the frame from the middle of its left edge to the middle
	// of its right edge (the angle of the widget points them anywhere); a free shape goes through its points.
	class ShapeWidget : public Widget
	{
	public:
		enum class Kind
		{
			Rectangle, Ellipse, Line, Arrow, DoubleArrow,
			Triangle, Diamond, Parallelogram, Trapezoid, RegularPolygon, Star, Cross, BlockArrow,
			BlockDoubleArrow, Chevron, Bubble, Cloud, Heart, Cylinder, Brace,
			Freehand,						// from here: drawn on the slide, not picked
			Connector
		};
		WidgetType type() const override { return WidgetType::Shape; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ShapeWidget>(*this); }
		static const char* kind_name(Kind k);
		// Has an inside to fill
		bool is_closed() const { return kind == Kind::Freehand ? closed : kind != Kind::Connector && kind != Kind::Line && kind != Kind::Arrow && kind != Kind::DoubleArrow && kind != Kind::Brace; }
		// Takes another kind, with its usual proportions
		void set_kind(Kind k);

		Kind kind = Kind::Rectangle;
		uint32_t fill = 0x5AA0FF40;					// 0xRRGGBBAA; alpha 0 = no fill (closed shapes only)
		uint32_t stroke = 0x5AA0FFFF;
		float stroke_width = 8.0f;					// slide units; 0 = no outline
		enum class Dash { Solid, Dashed, Dotted };
		Dash dash = Dash::Solid;					// of the stroke
		float radius = 0.0f;						// rounded corners of the rectangle and of the bubble, slide units
		int sides = 5;								// of the regular polygon; branches of the star
		// 0..1, what it means depends on the kind: place of the top of the triangle or of the tip of the bubble, slant of the
		// parallelogram and the trapezoid, inner radius of the star, width of the cross, length of the heads, rim of the cylinder
		float ratio = 0.5f;
		std::string text;							// centred in the closed shapes, wrapped
		float text_size = 40.0f;					// slide units
		uint32_t text_color = 0xFFFFFFFF;
		std::vector<Point> points;					// free shape, as fractions of the frame
		bool closed = false;						// free shape: the last point joins the first one, with a fill
		bool smooth = false;						// free shape: a curve through the points, else straight segments
		std::vector<int> breaks;					// closed free shape with holes or separate parts: where its other contours start in points

		// What ends a line: an arrow, a connector or an open free shape
		enum class Head { None, Triangle, Stealth, Open, Circle, Diamond, Bar };
		Head heads[2] = { Head::None, Head::None };	// at the start, at the end
		float head_size = 1.0f;						// 1 = in proportion to the stroke
		static const char* dash_name(Dash d);
		static Dash dash_from_name(const std::string& name, Dash fallback);
		static const char* head_name(Head h);
		static Head head_from_name(const std::string& name, Head fallback);
		bool has_heads() const { return kind == Kind::Line || kind == Kind::Arrow || kind == Kind::DoubleArrow || kind == Kind::Connector || (kind == Kind::Freehand && !closed); }

		// Connector: its points and its frame are computed from its ends (see view/connector.h)
		enum class Route { Straight, Elbow, Curve };
		enum class Side { Auto, Left, Right, Top, Bottom };
		struct End
		{
			int id = 0;								// of the widget it is attached to; 0 = free, at its place
			Side side = Side::Auto;
			Point at;								// slide units
		};
		Route route = Route::Straight;
		End ends[2];

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
	inline bool is_connector(const Widget& w)
	{
		return w.type() == WidgetType::Shape && static_cast<const ShapeWidget&>(w).kind == ShapeWidget::Kind::Connector;
	}

	// Python code drawing live controls and plots in the slide (see script/pyscript.h)
	// A property which a script declares with ui.property: edited in the panel of its widget
	struct ScriptProperty
	{
		std::string name, kind;						// text, number, check, color, file, choice, list
		std::string initial;						// JSON
		std::vector<std::string> options;			// of a choice
	};

	class ScriptWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Script; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ScriptWidget>(*this); }

		std::string code;
		float size = 22.0f;							// of the text of the controls, slide units
		std::map<std::string, json::Value> properties;	// values changed in the panel, by name

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A node of a visual program. Runtime state is held by its Start node and never saved.
	class AlgorithmWidget : public Widget
	{
	public:
		 enum class Kind { Start, End, Assign, Condition, Loop, LoopEnd, Controller, Function, Call, Return, Delay, Wait, For, Repeat, Break, Continue, List, Append, ListSet };
		 WidgetType type() const override { return WidgetType::Algorithm; }
		 std::unique_ptr<Widget> clone() const override;
		 static const char* kind_key(Kind kind);
		 bool flow_input() const { return kind != Kind::Controller; }
		 int flow_outputs() const { return kind == Kind::End || kind == Kind::Return ? 0 : kind == Kind::Condition || kind == Kind::Loop || kind == Kind::Call || kind == Kind::For || kind == Kind::Repeat ? 2 : 1; }
		 std::string& flow_target(int slot) { return slot == 0 ? next : otherwise; }
		 const std::string& flow_target(int slot) const { return slot == 0 ? next : otherwise; }
		 bool accepts_flow(int slot, Kind target) const;
		 const char* flow_label(int slot) const;
		 Kind kind = Kind::Start;
		 std::string program = "main", name = "start", next, otherwise;
		 std::string variable = "x", left = "0", right = "1", output;
		 std::string left_channel, right_channel;
		 std::string parameter, argument, result_variable, return_value;
		 std::string increment = "1";
		 bool breakpoint = false;
		 int speed = 2;	// step, slow, normal, instant
		 int operation = 0;
		 // of the run, as the view shows it
		 int trace_index = -1;
		 bool running = false, highlighted = false;
	 protected:
		 void read(const json::Value& value) override;
		 void write(json::Value& value) const override;
	};

	// Both views reference the same project in Presentation::projects.
	class ProjectWidget : public Widget
	{
	public:
		bool gantt = true;
		WidgetType type() const override { return gantt ? WidgetType::Gantt : WidgetType::Kanban; }
		std::unique_ptr<Widget> clone() const override { return Widget::from_json(to_json()); }
		int project_id=1, group=0, grouping=0, state_filter=-1, timeline_scale=1;
		std::string filter;
		std::vector<int> collapsed_groups;
		bool editable=true, show_archived=false;
		int drag_task=0, drag_start=0, drag_duration=0, drag_mode=0;
		float drag_mouse=0;
		bool edit_requested=false;
	protected:
		void read(const json::Value& v) override;
		void write(json::Value& v) const override;
	};

	// A video or a sound (see media/player.h); during the talk it plays while it is the active step
	class MediaWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Media; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<MediaWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		bool autoplay = true;						// plays when it becomes the active step, pauses when the talk moves on
		bool loop = false;
		float volume = 1.0f;						// 0..1

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A SVG or DXF file of the assets folder, sharp at any zoom (see drawing/drawing.h), fitted in the frame
	// A channel-controlled local speaker, playing an asset or a sustained tone.
	class SpeakerWidget : public Widget
	{
	public:
		enum class Source { File, Tone, Midi, Bus };
		WidgetType type() const override { return WidgetType::Speaker; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<SpeakerWidget>(*this); }
		Source source = Source::Bus;
		std::string file, gate = "off", pitch, volume_channel, audio_in, audio_out, device;
		double pitch_value = 440.0, volume = 35.0; // percent
		int wave = 0;
		int channels = 0;									// outputs played on: 0 stereo, 1 left, 2 right, 3 mono
		bool loop = false, sounding = false; // sounding is runtime only
		int input_count() const { return source == Source::File || source == Source::Bus ? 2 : 3; }
		std::string& input_channel(int i) { return i == 0 ? (source == Source::Bus ? audio_in : gate) : i == input_count() - 1 ? volume_channel : pitch; }
	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// Routed audio sources and processors. Native audio and MIDI ports are distinct from numeric channels.
	class AudioWidget : public Widget
	{
	public:
		enum class Kind { Player, Synth, Buzzer, Amplifier, Distortion, Echo, Delay, Reverb, Chorus, Equalizer, Recorder, AudioInput };
		static constexpr const char* keys[] = { "AUDIO_PLAYER", "AUDIO_SYNTH", "AUDIO_BUZZER", "AUDIO_AMPLIFIER", "AUDIO_DISTORTION", "AUDIO_ECHO", "AUDIO_DELAY", "AUDIO_REVERB", "AUDIO_CHORUS", "AUDIO_EQUALIZER", "AUDIO_RECORDER", "AUDIO_INPUT" };
		WidgetType type() const override { return WidgetType::Audio; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<AudioWidget>(*this); }
		Kind kind = Kind::Player;
		std::string file, audio_in, audio_out, midi_in, device, gate = "off", frequency_channel, gain_channel, drive_channel, time_channel, feedback_channel, mix_channel;
		double frequency = 440.0, gain = 35.0, drive = 12.0, delay_ms = 250.0, feedback = 35.0, mix = 50.0;
		std::string decay_channel, rate_channel, depth_channel, low_channel, mid_channel, high_channel;
		double decay = 1.5, rate = 0.8, depth = 4.0, low = 0.0, mid = 0.0, high = 0.0;
		int wave = 0;
		bool loop = false;
		int channels = 0;									// AudioInput: 0 stereo, 1 left, 2 right, 3 mono
		double speed = 1.0;									// Player: 0.25 to 4
		std::string speed_channel, position_channel;		// Player: the position in percent of the file
		int input_count() const;
		PortType input_type(int slot) const;
		const char* input_name(int slot) const;
		std::string& input_channel(int slot);
	protected:
		void read(const json::Value& v) override;
		void write(json::Value& v) const override;
	};

	class DrawingWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Drawing; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<DrawingWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		uint32_t background = 0;					// 0xRRGGBBAA, behind the drawing; alpha 0 = transparent
		uint32_t tint = 0;							// 0xRRGGBBAA, the only colour of the drawing; alpha 0 = its own colours
		float line_width = 2.0f;					// of the lines without a width (DXF), slide units

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A form made of fields placed with the mouse, without Python: each field reads and writes a name of ui.data, so its value
	// is read by the {{names}} of the texts, by the conditions and by the scripts
	class FormWidget : public Widget
	{
	public:
		struct Field
		{
			enum class Kind { Text, Number, Choice, Check, Slider, Button, Copy };	// Copy: a button that puts the answers in the clipboard
			static constexpr int kinds = 7;
			static const char* kind_name(Kind k);
			Kind kind = Kind::Text;
			std::string name;						// key in ui.data
			std::string label;						// shown beside the field; the name when empty
			std::vector<std::string> options;		// Choice: the values on offer
			double min = 0.0, max = 100.0, step = 1.0;	// Number and Slider
			double value = 0.0;						// first value of a Number, a Slider (and a Check: 0 or 1)
			std::string text;						// first value of a Text and a Choice
			// A button adds 1 to its name each time it is pressed
			json::Value initial() const;
		};
		WidgetType type() const override { return WidgetType::Form; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<FormWidget>(*this); }

		std::vector<Field> fields;
		float size = 28.0f;							// of the text, slide units

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A QR code, drawn as a square in the middle of the frame. The {{names}} of its text are replaced first
	class QrWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Qr; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<QrWidget>(*this); }

		std::string text;							// an address most of the time
		int level = 1;								// see qr::Level: part of the code that can be hidden
		uint32_t color = 0x000000FF;
		uint32_t background = 0xFFFFFFFF;			// with the quiet margin that the readers need; alpha 0 = none

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A picture computed by a rule. Its two parameters, between 0 and 1, follow a channel when one is named.
	class GenerativeWidget : public Widget
	{
	public:
		enum class Kind { Fractal, Noise, Tiling, Particles, Reaction, Plant, Terrain };
		// not saved: the grid of a reaction-diffusion between two frames
		struct State
		{
			generation::Reaction reaction;
			int frame = -1;
		};
		WidgetType type() const override { return WidgetType::Generative; }
		std::unique_ptr<Widget> clone() const override
		{
			auto copy = std::make_unique<GenerativeWidget>(*this);
			copy->state.reset();					// a copy runs on its own
			return copy;
		}

		Kind kind = Kind::Fractal;
		std::string channel_a, channel_b;
		// Channels which take over a setting while they hold a value. A colour is a text "#RRGGBB" or a hue from 0 to 1.
		std::string channel_detail, channel_speed, channel_seed, channel_color, channel_accent, channel_background;
		// Written with a measure of the picture between 0 and 1: mean brightness, share of turned tiles, share of the
		// paths inside the frame, or width of the crown of the plant
		std::string channel_out;
		// Written with the data of the picture, an array from 0 to 1: heights of the ground ahead of the camera, or
		// the middle row of a fractal, a noise or a reaction
		std::string channel_data;
		// Terrain: its shape, then the camera and the air
		int shape = 0;								// mountains, valley, canyon
		double altitude = 0.5, heading = 0.0, fog = 0.5;	// height 0 to 1; degrees; 0 to 1
		std::string channel_altitude, channel_heading, channel_fog;
		double a = 0.5, b = 0.5;					// the parameters when no channel gives them
		double range = 1.0;							// the value of a channel that stands for 1
		int detail = 5;								// 1 to 10
		int seed = 1;
		double speed = 1.0;							// 0 = still
		uint32_t color = 0x6FC3F7FFu;
		uint32_t accent = 0x8BD17CFFu;				// tips of the plant
		uint32_t background = 0x10141CFFu;
		mutable std::shared_ptr<State> state;
		mutable std::vector<double> data, sent;		// not saved: of the last picture drawn; last written to the channel
		mutable double measure = -1.0;				// not saved: of the last picture drawn; < 0 = none yet
		mutable double phase = 0.0, clock = -1.0;	// not saved: time of the animation, which follows the speed

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// The time of the day, on a dial or in figures, or a countdown or a stopwatch, which start when the talk reaches the
	// slide and start again each time it comes back
	class ClockWidget : public Widget
	{
	public:
		enum class Kind { Analog, Digital, Countdown, Stopwatch, FrameRate };
		WidgetType type() const override { return WidgetType::Clock; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ClockWidget>(*this); }

		Kind kind = Kind::Digital;
		std::string channel;						// FrameRate: written with the frames per second, empty: none
		float seconds = 300.0f;						// countdown: its duration
		bool show_seconds = true;
		uint32_t color = 0xFFFFFFFFu;				// figures, dial and hands
		uint32_t accent = 0xE8A33DFFu;				// hand of the seconds, ring of the countdown, the end of the countdown
		uint32_t background = 0;					// 0xRRGGBBAA; alpha 0 = transparent
		double started = -1.0;						// not saved: when the talk reached the slide; < 0 = not running
		float elapsed = 0.0f;						// not saved: seconds since then

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A measuring instrument drawn by Evisto: it shows the value of a channel, a name written by the scripts (ui.shared,
	// ui.data) or by the forms, with no code. The value shown is the one of the channel times `scale` plus `offset`.
	class InstrumentWidget : public Widget
	{
	public:
		// Panel: an analog panel meter (voltmeter, ammeter); Tank: a vessel and its level; Trend: the last 30 seconds as a curve;
		// Compass: a direction over a full turn; Vu: a row of lit segments, green, orange then red
		// Segments: the figures of a seven-segment display; Xy: an oscilloscope in XY mode, channel across and channel_y up
		// Light: a traffic light, red in the alarm zone, orange in the warning one, else green (without zones: 0 green, 1
		// orange, 2 red); Pipe: liquid running along it, as fast as the value, backwards below 0; Pump: an impeller turning
		// as fast as the value; Valve: open by the value between min and max; Alarms: a log of the entries into the zones,
		// with their time, acknowledged when `channel_y` rises above 0.5
		// Plot: the curve of `formula` in x from x_min to x_max, y from min to max, with a from `channel` and b from
		// `channel_y`. Pendulum: a pendulum at the angle of the value in degrees. Spring: a mass hanging from a spring, lower
		// as the value rises between min and max. Formatted: the text of `format`, where {} is the value with its decimals,
		// {x} in hexadecimal, {b} in binary, {t} seconds as a time. Positions: the names of `options`, the one whose index
		// is the value is lit. Analyzer: peak, RMS, clipping and spectrum of the sound bus `bus`. Vector: the numbers of an array channel as bars. Scope: the waveform of the bus. Spectrogram: its spectrum over time. File: a file of the folder of the presentation, see `file_mode`. Table: a row per channel named in `options`, with its value of the moment
		enum class Kind { Dial, Digital, Thermometer, Bar, Ring, Led, Meter, Panel, Tank, Trend, Compass, Vu, Segments, Xy, Light, Pipe, Pump, Valve, Alarms, Plot, Pendulum, Spring, Formatted, Positions, Table, Analyzer, Vector, Scope, Spectrogram, File };
		// File. Text: its content in `channel`. Log: a dated line with the value of `channel` at each rise of `channel_y`.
		// JsonRead, JsonWrite: the lines "key=channel" of `options`
		enum class FileMode { Text, Log, JsonRead, JsonWrite };
		FileMode file_mode = FileMode::Text;
		std::string file;							// File: relative to the folder of the presentation
		// The kinds that listen to the sound bus `bus` rather than to a channel
		bool listens() const { return kind == Kind::Analyzer || kind == Kind::Scope || kind == Kind::Spectrogram; }
		WidgetType type() const override { return WidgetType::Instrument; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<InstrumentWidget>(*this); }

		Kind kind = Kind::Dial;
		std::string channel;						// name of the value shown; empty = `value`
		std::string channel_y;						// Xy: the value drawn upwards, on the same scale
		std::string bus;							// Analyzer: the sound listened to
		double value = 0.0;							// shown while the channel has no value
		double min = 0.0, max = 100.0;
		double scale = 1.0, offset = 0.0;			// applied to the value of the channel
		std::string unit, label;
		int decimals = 0;
		bool use_warn = false, use_alarm = false;	// the zones: orange from `warn`, red from `alarm` (or below, when alarm < warn)
		double warn = 70.0, alarm = 90.0;
		double threshold = 0.5;						// LED: lit above it
		std::string formula = "a * sin(b * x)";		// Plot
		std::string format = "{}";					// Formatted
		std::vector<std::string> options;			// Positions: their names; Table: the channels listed
		double x_min = -10.0, x_max = 10.0;
		uint32_t color = 0xEBEBF0FFu;				// texts, scale
		uint32_t accent = 0x5AA0FFFFu;				// needle, bar, lit LED
		uint32_t background = 0x1C2230FFu;			// alpha 0 = none

		// The value to show, from the one of the channel (`present` false: none, `value` then)
		double shown(double channel_value, bool present) const { return present ? channel_value * scale + offset : value; }
		// Colour of a value: the accent, orange in the warning zone, red in the alarm zone
		uint32_t zone_color(double v) const;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A control of a panel that the audience or the speaker works with the mouse during the talk: it writes its value
	// in a channel, a name of ui.data that the instruments, the texts and the scripts read
	class ControlWidget : public Widget
	{
	public:
		// Switch: 0 or 1 at each click. Button: 1 while it is held (or at each click when `latch`). Slider and Knob: a
		// number between min and max. Selector: the index of the position chosen among `options`. Stepper: a number changed by
		// its - and + buttons. Radio: a row of buttons, the index of the one pressed. Stop: an emergency stop, 1 once struck,
		// until a click releases it. Lever: a toggle switch, 0 or 1
		// Joystick: a stick dragged over a square, its across position in `channel` and its upward one in `channel_y`, both
		// between min and max; let go, it springs back to the middle
		// Keypad: figures typed on its keys, written when OK is pressed (C clears them)
		// Piano: the keys of the notes min to max (MIDI numbers, 60 = middle C); the note held is written, 0 when none
		// Mixer: a fader per channel named in `options`, then a master fader writing `channel`, all between min and max
		// Range: a slider with two grips, the low end in `channel` and the high one in `channel_y`
		enum class Kind { Switch, Button, Slider, Knob, Selector, Stepper, Radio, Stop, Lever, Joystick, Keypad, Piano, Mixer, Range };
		WidgetType type() const override { return WidgetType::Control; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ControlWidget>(*this); }

		Kind kind = Kind::Switch;
		std::string channel;						// name of the value written
		std::string channel_y;						// Joystick: the upward value; Range: the high end
		std::string midi_in_bus, midi_out_bus, audio_out;
		std::vector<std::string> audio_inputs; // mixer inputs, one per strip
		mutable std::vector<int> pressed_notes; // piano runtime, local and monitored notes
		double value = 0.0;							// the value before the first use
		double min = 0.0, max = 100.0;
		double high = 80.0;							// Range: the high end before the first use
		bool log = false;							// Slider, Knob, Range: logarithmic travel, when min is above 0
		double step = 0.0;							// 0 = continuous
		bool latch = false;							// Button: stays pressed until the next click
		std::string label, unit;
		int decimals = 0;
		std::vector<std::string> options;			// Selector: the names of the positions; Mixer: the channels of its strips
		uint32_t color = 0xEBEBF0FFu;				// texts, marks
		uint32_t accent = 0x5AA0FFFFu;				// on, grip, pointer
		uint32_t background = 0x1C2230FFu;			// alpha 0 = none

		// A value brought into the range of the control and onto its step
		double clamp(double v) const;
		// The value at a place of the travel, 0 to 1, and the place of a value
		double at(double place) const;
		double place(double value) const;
		bool logarithmic() const { return log && min > 0.0 && max > min; }
		// Number of positions of a selector, at least 2
		int positions() const { return std::max((int)options.size(), 2); }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	inline constexpr const char* logic_names[] = { "AND", "OR", "XOR", "NOT", "NAND", "NOR", "XNOR", "BUF" };
	bool logic_value(int op, bool a, bool b);

	// A combinational truth table: input bits index a row, output bits are published to channels.
	class TruthTableWidget : public Widget
	{
	public:
		static constexpr int max_inputs = 6, max_outputs = 8, custom = 13;
		static constexpr const char* operation_keys[] = { "AND", "OR", "XOR", "NOT", "NAND", "NOR", "XNOR", "BUF",
			"TRUTH_HALF_ADDER", "TRUTH_FULL_ADDER", "TRUTH_MUX", "TRUTH_DEMUX", "TRUTH_DECODER", "TRUTH_CUSTOM" };
		WidgetType type() const override { return WidgetType::TruthTable; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<TruthTableWidget>(*this); }
		int op = 0;
		std::vector<std::string> inputs = { "off", "off" }, outputs = { "" };
		std::vector<int> rows = { 0, 0, 0, 1 }; // output bits, low bit is the first output
		int active_row = -1; // runtime only
		void configure(int operation, int input_count, int output_count);
		int row_count() const { return 1 << (int)inputs.size(); }
		int result(int row) const;
		std::string input_name(int i) const;
		std::string output_name(int i) const;
	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A block of calculation: it reads and writes channels at each frame, without code. Its inputs and its
	// output are connected by wires like those of the controls and the instruments
	class BlockWidget : public Widget
	{
	public:
		// Generator: a wave in time. Compare: 1 above a threshold, 0 below it, with a hysteresis. Logic: AND, OR, XOR,
		// NOT of its inputs. Math: an operation on A and B. Timer: a delay, a pulse or a blinker. Smooth: a first order lag.
		// Integrator: the sum of A over time. Counter: the rising edges of A. Pid: a regulator from a setpoint A and a measure B.
		// Formula: `formula` of a, b, c, t (seconds), dt and out (its last value), see model/formula. Stopwatch: the seconds
		// while A is on (op 0) or between two presses on A (op 1), back to 0 by R. Pendulum: the angle in degrees of a
		// pendulum of length L (m) and damping D, let go from `amplitude` degrees, again when R rises. Spring: the position of
		// a mass M (kg) on a spring of stiffness K (N/m) with damping D, let go from `amplitude`
		enum class Kind { Generator, Compare, Logic, Math, Timer, Smooth, Integrator, Counter, Pid, Formula, Stopwatch, Pendulum, Spring, Relay, FlipFlop, ShiftRegister, BinaryCounter,
			Saturation, DeadZone, Ramp, Derivative, Average, Extremum, Edge, Debounce, Delay,
			Rms, SampleHold, Multiplexer, Interpolation,
			Window, Noise, Collect, Array, Convert, Quality };
		static constexpr int input_slots = 4, max_bits = 16;
		static constexpr const char* flip_names[] = { "RS", "D", "JK", "T" };
		struct Input
		{
			std::string channel;					// empty: `value`
			double value = 0.0;
		};
		WidgetType type() const override { return WidgetType::Block; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<BlockWidget>(*this); }

		Kind kind = Kind::Generator;
		int op = 0;									// the wave, the logic or math operation, the mode of the timer
		Input inputs[input_slots];
		std::string output;							// channel written
		std::string output_not;						// complementary output of a flip-flop
		bool initial_q = false;
		std::vector<std::string> bit_outputs = std::vector<std::string>(4); // Q0 is the least significant bit
		double period = 4.0;						// generator (s); timer: duration (s); smooth: time constant (s)
		double amplitude = 50.0, offset = 50.0;		// generator
		double threshold = 50.0, hysteresis = 0.0;	// compare
		double gain = 1.0;							// integrator
		double kp = 1.0, ki = 0.2, kd = 0.0;		// pid
		double min = 0.0, max = 100.0;				// limits of the integrator and of the pid
		std::string formula = "a * b + c";
		std::string points = "0:0, 100:100";		// Interpolation: x:y pairs
		bool shown = false;							// other blocks: drawn during the talk; always in creation mode
		std::string label;
		uint32_t accent = 0xFFC84AFFu;

		// Number of inputs the kind reads, and their names on the block
		int input_count() const;
		const char* input_name(int i) const;
		bool bit_register() const { return kind == Kind::ShiftRegister || kind == Kind::BinaryCounter; }
		bool sequential() const { return kind == Kind::FlipFlop || bit_register(); }
		int output_count() const { return bit_register() ? 1 + (int)bit_outputs.size() : kind == Kind::FlipFlop ? 2 : 1; }
		std::string& output_channel(int i) { return i == 0 ? output : bit_register() ? bit_outputs[i - 1] : output_not; }
		std::string output_name(int i) const;
		int clock_input() const { return bit_register() ? 1 : op == 0 ? -1 : op == 2 ? 2 : 1; }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A spur gear with involute teeth, which fills its frame (the tip circle). It turns by itself at a speed in turns per
	// minute, or meshes with another gear of the slide: it then turns the other way, at the ratio of their teeth, its
	// teeth between those of the other one. It writes its angle in a channel, which another gear can mesh with
	class GearWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Gear; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<GearWidget>(*this); }

		int teeth = 20;
		double pressure = 20.0;						// pressure angle, degrees
		double dedendum = 1.25;						// depth under the pitch circle, in modules
		double shift = 0.0;							// the pitch diameter is m * (teeth + shift)
		double tip = 0.0;							// the tip diameter is the pitch diameter + m * (2 + tip)
		int spokes = 5;								// lightening windows; 0 = a full disc
		double hub = 0.18;							// radius of the bore, as a part of the tip radius
		double speed = 10.0;						// turns per minute when it is not meshed; negative = the other way
		std::string channel;						// speed read in this channel, in place of `speed`
		std::string mesh;							// output of the gear it meshes with; empty = it turns by itself
		std::string output;							// its angle in degrees is written here
		uint32_t color = 0x9AA4B5FFu;
		uint32_t edge = 0x4A5263FFu;
		uint32_t hole = 0x23262EFFu;				// colour of the windows and of the bore

		// Module of the gear for a tip diameter of `diameter` (the frame)
		double module_for(double diameter) const { return diameter / std::max(teeth + shift + 2.0 + tip, 1e-3); }
		// Radius of the pitch circle for a tip diameter of `diameter`
		double pitch_radius(double diameter) const { return module_for(diameter) * (teeth + shift) * 0.5; }
		// Outline of one turn around (0, 0) for a tip radius of 1, the first tooth on the angle 0; false when the
		// dimensions give no gear. `root`: the root radius
		bool outline(std::vector<float>& xy, float& root) const;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// A link to the world outside, without code: each row joins a topic of an MQTT broker to a channel, one way or the
	// other. The name and the password of the broker are kept in the preferences of the computer, never in the presentation
	class ConnectionWidget : public Widget
	{
	public:
		struct Row
		{
			std::string topic;						// wildcards + and # when it is read
			std::string channel;
			std::string field;						// a JSON message: the path of the value in it ("temperature", "state")
			bool send = false;						// false: the topic writes the channel; true: the channel is sent to the topic
			bool words = false;						// sent as ON / OFF instead of 1 / 0
			bool retain = false;					// sent: the broker keeps the last value for those who come later
			std::string unit;						// of the channel, shown beside its value
			bool scaled = false;					// the range of the device is converted into the range of the channel
			double device[2] = { 0.0, 100.0 }, range[2] = { 0.0, 1.0 };
			// Safe value: given to the channel of a received row when the device falls silent, sent to the device of a
			// sending row when the connection closes
			bool has_safe = false;
			double safe = 0.0;
			// A value received, held within the range of the channel; and a value of the channel as the device takes it
			double to_channel(double v) const { return convert(v, device, range); }
			double to_device(double v) const { return convert(v, range, device); }
		private:
			double convert(double v, const double (&from)[2], const double (&to)[2]) const
			{
				if (!scaled || from[0] == from[1])
					return v;
				const double at = (v - from[0]) / (from[1] - from[0]);
				return to[0] + (at < 0.0 ? 0.0 : at > 1.0 ? 1.0 : at) * (to[1] - to[0]);
			}
		};
		WidgetType type() const override { return WidgetType::Connection; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ConnectionWidget>(*this); }

		// Mqtt: a broker of the network. Gamepad: a joystick or a gamepad plugged into this computer, read only; the topic of a
		// row is then the name of an input (left_x, a, axis2, button5...). Midi: the ports of this computer named midi_in and
		// midi_out; the topic of a row is a message (cc7, note60, bend, program, with /2 for a single MIDI channel). See
		// ui/app_connections. Serial: a serial port of this computer read line by line (name=value, name:value, CSV,
		// JSON); the topic of a row is a name of the line, or the place of a figure in it (0, 1...)
		// Modbus: the points of a device of the network (hr100, ir5, co3, di2), see net/poller. Http: a JSON page of host:port
		// at `path`, read every `period`; the topic of a received row is a path in it, that of a sent row a path asked for
		// with {value} in it. Udp: datagrams of lines read like those of a serial port, sent to host:port; Osc: the topic of a
		// row is an address (/1/fader1), with :2 for its second argument. Both listen on the port `listen`.
		// Websocket: the text messages of ws://host:port/path; a received row is a name or a JSON path of a message, a sent
		// row a name (sent as {"name": value}) or a whole message with {value} or {on} in it
		enum class Protocol { Mqtt, Gamepad, Midi, Serial, Modbus, Http, Udp, Osc, Websocket, ModbusRtu, SerialBinary, Hid, Ble };
		Protocol protocol = Protocol::Mqtt;
		int device = 0;								// Gamepad: the place of the device, 0 for the first one plugged in
		std::string midi_in_bus, midi_out_bus;
		std::string midi_in, midi_out;				// Midi: the names of the ports, empty for none
		std::string serial_port;					// Serial: COM3, /dev/ttyUSB0...
		int baud = 115200;
		// SerialBinary (see net/binary): frames of frame_length bytes which start with frame_header (hexadecimal); the topic
		// of a received row is a field (2:u16), that of a sent row a message (AA 01 {u8})
		std::string frame_header = "AA 55";
		int frame_length = 8;
		int frame_check = 0;						// 0 none, 1 sum, 2 xor, 3 CRC-16
		// Hid: the device as vendor:product; the rows as SerialBinary, on the reports
		std::string hid_device;
		// Ble: the address of a paired device; a received row is a characteristic (2a19, 2a37/1:u8), a sent row a
		// characteristic and the bytes written to it (ff01 01 {u8}); read every `period` when it does not notify
		std::string ble_device;
		bool even_parity = false;					// ModbusRtu; its points are those of Modbus
		int unit = 1;								// Modbus: the unit identifier
		std::string path = "/";					// Http: the page read
		double period = 1.0;						// Modbus, Http: seconds between two readings
		std::string host = "localhost";
		int port = 1883;
		bool secure = false;						// Mqtt, Http: over TLS
		int qos = 0;								// Mqtt: quality of service, 0 or 1
		int listen = 8000;							// Udp, Osc: the port of this computer that receives, 0 for none
		std::string client_id;						// empty: one is made up
		// A recording played in place of the device, in assets/: lines of "seconds,channel,value"; empty: the device
		std::string replay;
		std::vector<Row> rows;
		bool read_only = false;						// nothing is sent to the device
		double silence = 0.0;						// seconds without a message after which the device is silent; 0: never
		bool shown = false;							// drawn during the talk; always in the creation mode
		std::string label;

		// The broker, as the preferences name its credentials: host:port
		std::string broker() const { return host + ":" + std::to_string(port); }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// The live picture of a camera (see media/camera.h), which fills its frame. The picture is never saved
	// A question the audience answers from their phones during the talk (net::VoteServer): the answers as bars, and the QR
	// code of the page of the vote
	class PollWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Poll; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<PollWidget>(*this); }

		std::string question;
		std::vector<std::string> options;
		std::vector<int> counts;					// answers received for each option, saved with the presentation
		bool show_qr = true;						// the code of the page beside the bars
		bool hide_results = false;					// only the number of answers until the slide is left
		uint32_t color = 0xFFFFFFFF;				// of the texts
		uint32_t accent = 0x5AA0FFFF;				// of the bars
		std::string id;								// given once: the phones know the question by it

		int total() const { int n = 0; for (int c : counts) n += c; return n; }

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	class CameraWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Camera; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<CameraWidget>(*this); }

		std::string device;							// name of the camera; empty = the one of the preferences
		bool mirror = true;
		bool circle = false;						// a disc in the middle of the frame, else the whole frame
		float radius = 24.0f;						// rounded corners, slide units
		float zoom = 1.0f;							// 1 = the whole picture, cropped to the proportions of the frame
		float border = 0.0f;						// width, slide units
		uint32_t border_color = 0xFFFFFFFF;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// The content of a CSV file of the assets folder, as a table or a chart
	class DataWidget : public Widget
	{
	public:
		enum class View { Table, Line, Area, Bars, Scatter, Pie, HBars, Donut, Combo, Histogram, Box, Radar, Heatmap, Bubble, Waterfall, Funnel, Treemap };
		static constexpr int views = 17;
		// One column of numbers makes the whole drawing
		static bool single(View v)
		{
			return v == View::Pie || v == View::Donut || v == View::Histogram || v == View::Waterfall || v == View::Funnel || v == View::Treemap;
		}
		// Drawn against graduations, which may have a title and a range of their own
		static bool has_axes(View v)
		{
			return v != View::Table && v != View::Pie && v != View::Donut && v != View::Radar && v != View::Heatmap && v != View::Funnel && v != View::Treemap;
		}
		static const char* view_name(View v);
		WidgetType type() const override { return WidgetType::Data; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<DataWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		// The data themselves, as CSV: typed, pasted, or changed by hand since the file was read; empty = the ones of the file
		std::string text;
		data::Format format;						// how they are read
		bool follow = false;						// read again each time the file changes
		std::string computed;						// columns added by formulas, one "name = formula" per line
		std::string filter;							// the rows shown; empty = all (data::derive)
		// Name and unit of the columns as shown; the ones of the file beyond the end of the list
		struct Names { std::string name, unit; };
		std::vector<Names> columns;

		View view = View::Table;
		int x = -1;									// column of the abscissas or of the categories; -1 = the number of the row
		struct Series
		{
			int column = 0;
			uint32_t color = 0;						// 0xRRGGBBAA; alpha 0 = the next one of the palette
		};
		std::vector<Series> y;						// the curves; the first one only for a pie; the columns shown of a table, none = all
		std::string title, x_title, y_title;		// the titles of the axes are made from the columns when empty
		float size = 30.0f;							// of the text, slide units
		uint32_t color = 0xFFFFFFFF;				// of the text
		uint32_t background = 0;					// 0xRRGGBBAA; alpha 0 = transparent
		bool grid = true, legend = true;
		bool markers = false;						// a dot on each point of a curve
		bool values = false;						// the numbers on the bars
		bool stacked = false;						// the bars of a row one on the other
		bool own_range = false;						// ordinates from y_min to y_max instead of the range of the data
		float y_min = 0.0f, y_max = 100.0f;

		// Name and unit of a column of the table read from the file
		Names names(const data::Table& table, int column) const;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}

#endif
