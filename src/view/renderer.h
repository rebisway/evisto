// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Draws the wheel: title at the centre, slides and their widgets, through the camera. Text is laid out in world units
// (its line breaks do not depend on the zoom) and drawn at the size it has on screen.

#pragma once
#include <array>
#include <deque>
#ifndef _RENDERER_H
#define _RENDERER_H

#include "imgui.h"
#include "drawing/drawing.h"
#include "model/presentation.h"
#include "view/camera.h"
#include "view/fonts.h"
#include "view/highlight.h"
#include "view/textures.h"
#include "view/layout.h"
#include "data/table.h"

struct Transform;

namespace model
{
	class TextWidget;
	class ImageWidget;
	class CodeWidget;
	class ShapeWidget;
	class MediaWidget;
	class SpeakerWidget;
	class AudioWidget;
	class DrawingWidget;
	class QrWidget;
	class PollWidget;
	class GenerativeWidget;
	class PhysicsWidget;
	class ClockWidget;
	class CameraWidget;
	class InstrumentWidget;
	class ControlWidget;
	class TruthTableWidget;
	class BlockWidget;
	class GearWidget;
	class ConnectionWidget;
	class DataWidget;
}
#include <chrono>
#include <map>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>

struct ImGuiMdDocument;

namespace view
{
	struct Fonts
	{
		ImFont* text = nullptr;
		ImFont* mono = nullptr;
		FontCache* cache = nullptr;					// fonts chosen by the text widgets
	};

	// What the application knows of a media widget: the texture of its current frame (0: none yet, or a sound), the
	// state of the playback; progress < 0 while the duration is unknown
	struct MediaView
	{
		uint64_t texture = 0;
		int width = 0, height = 0;
		bool playing = false;
		bool failed = false;						// the file cannot be played
		float progress = -1.0f;
	};

	// What the application knows of a camera widget: its last picture (0: none), else what to write in its place
	struct CameraView
	{
		uint64_t texture = 0;
		int width = 0, height = 0;
		std::string message;
		bool flipped = false;						// the rows of the texture are from the bottom
	};

	// A view drawn off screen and blurred, see Renderer::blur
	struct BlurredPicture { ImTextureID texture = 0; ImVec2 uv0, uv1; };

	// One line of text at `px` pixels from `pos`, sharp at any size, clipped to `frame` (screen)
	void draw_text(ImDrawList* dl, ImFont* font, float px, const ImVec2& pos, ImU32 col, const char* b, const char* e, const ImVec4& frame);

	class Renderer
	{
	public:
		// A shape filling the rectangle a b of the screen; `scale` = pixels per slide unit
		static void draw_shape(ImDrawList* dl, const model::ShapeWidget& s, const ImVec2& a, const ImVec2& b, float scale);
		explicit Renderer(const Fonts& fonts) : _fonts(fonts) {}
		// Gives the state of a media widget; without it, media widgets are drawn as their card
		std::function<MediaView(const model::MediaWidget&)> media_view;
		std::function<CameraView(const model::CameraWidget&)> camera_view;
		std::function<bool()> shaders_allowed;		// false: the shader of Evisto replaces the ones of the presentation
		// Replaces the {{names}} of a text by the values of the scripts; false when there is none
		std::function<bool(const std::string& text, std::string& out)> fill_text;
		// Address of the page of the votes, for the QR code of a poll; empty while there is no network
		std::function<std::string()> vote_address;
		std::string votes_format = "%d";			// "%d votes", in the language of the interface
		// Value of a channel of the instruments (a number, or a boolean as 0 and 1); false when it has none
		std::function<bool(const std::string& name, double& value)> channel_value;
		std::function<bool(const std::string& bus, std::vector<float>& samples)> audio_samples;	// analyzers, scopes, spectrograms, VU meters
		std::function<bool(const std::string& name, std::vector<double>& items)> channel_vector;	// array channels
		std::function<std::string(const model::ConnectionWidget&)> file_text;	// connections to a file: its content
		std::map<const model::InstrumentWidget*, double> _analyzer_clip;	// ImGui time of their last clipping
		// The columns of a spectrogram, oldest first: the level of each band, 0 to 255
		struct History { double time = 0.0; std::deque<std::array<uint8_t, 48>> columns; };
		std::map<const model::InstrumentWidget*, History> _spectrograms;
		// Records what the trends, the XY oscilloscopes and the alarm logs show over time; once a frame, drawn or not
		void sample_instruments(const model::Presentation& presentation, const std::function<bool(const model::Widget&)>& active);
		// The value a block of calculation has just computed; the blocks are drawn only with `show_blocks` or when marked shown
		std::function<double(const model::BlockWidget&)> block_value;
		bool show_blocks = false;
		// The widgets alone, without the slides and what joins them (application mode)
		bool bare = false;
		std::map<const void*, double>* timings = nullptr;	// when set, the time to draw each slide and widget, smoothed, in ms
		// The angle of a gear now, in radians
		std::function<double(const model::GearWidget&)> gear_angle;
		// Where the physics of its slide has moved a widget; false: it is where its frame says
		std::function<bool(const model::Widget&, model::Rect& frame, float& angle)> widget_place;
		// Places of the copies of a body in a simulated world, and why the world of a widget is not whole
		std::function<std::span<const Transform>(const std::string& world, const std::string& body)> body_places;
		std::function<std::string(const model::PhysicsWidget&)> physics_error;
		// -1 not allowed, 0 stopped, 1 connecting, 2 connected, 3 failed
		std::function<int(const model::ConnectionWidget&)> connection_state;
		// The value a control takes under the mouse at `mouse`, the control being drawn between the screen points `a` and
		// `b`; `current` is returned where the mouse means nothing for it (a switch, a button)
		static double control_value_at(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse, double current);
		// Joystick: the centre and the half side of the square its stick moves over
		static void joystick_square(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2& centre, float& half);
		// Keypad: the key under the mouse, 0 to 9 for the figures, 10 for C, 11 for OK; -1 for none
		static int keypad_key(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse);
		// Piano: the note under the mouse, -1 for none
		static int piano_key(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse);
		// Mixer: the strip under the mouse (its options, then the master), and the value at the height of the mouse
		static int mixer_strip(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse);
		static double mixer_value_at(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse);
		// What of a strip is under the mouse: 0 the fader, 1 mute, 2 solo, 3 the pan (-100 to 100)
		static int mixer_part(const model::ControlWidget& w, ImVec2 a, ImVec2 b, int strip, ImVec2 mouse);
		static double mixer_pan_at(const model::ControlWidget& w, ImVec2 a, ImVec2 b, int strip, ImVec2 mouse);
		// Keypad: the figures being typed, empty when none
		std::function<std::string(const model::ControlWidget&)> control_entry;
		// The value a control shows: the one of its channel, else its own
		double control_value(const model::ControlWidget& w) const;
		// Draws `scene` (a draw list, and the pixels per pixel of the view in it) as a blurred picture of a view of `size` pixels;
		// false when it cannot. Without it, the highlight does not blur.
		using Picture = BlurredPicture;
		using Scene = std::function<void(ImDrawList*, float)>;
		std::function<bool(const ImVec2& size, float radius, const Scene& scene, Picture& out)> blur;
		// An image file named "gen:<name>": the picture of the generative widget of this name; false for another file
		std::function<bool(const std::string& file, Texture& out)> generated;
		// The texture of an image of the presentation, file or generated picture
		Texture image_texture(const model::Presentation& p, Textures& textures, const std::string& file);
		// A generative widget drawn alone in a screen rectangle
		void draw_generated(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& g, const model::Presentation& p, Textures& textures);
		// How many times larger than its frame a widget is shown now, by its highlight
		float highlight_zoom(const model::Presentation& p, int slide, int widget) const;
		// Content of a SVG or DXF file (absolute path), read once; null when it cannot be
		const drawing::Drawing* drawing(const std::string& path);
		// A drawing file in a screen rectangle, for the pictures of a library; tint as DrawingWidget::tint
		void preview_drawing(ImDrawList* dl, const std::string& path, const ImVec2& a, const ImVec2& b, uint32_t tint = 0);
		// Dark rectangles of a QR code in modules, kept for the next frames
		struct QrShape
		{
			int size = 0;							// 0: the text is empty or too long
			struct Run { uint8_t x, y, w, h; };
			std::vector<Run> runs;
			int used = 0;							// frame of its last use
		};
		const QrShape& qr_shape(const std::string& text, int level);
		// The table of a data widget, from its own text or from its file; null when it cannot be read
		const data::Table* table_of(const model::DataWidget& w, const model::Presentation& p);
		// The widget alone in a picture of its size times `scale`, over its own colours and `margin` pixels from the corner (export)
		void data_picture(ImDrawList* dl, const model::DataWidget& w, const model::Presentation& p, float scale, float margin);
		// the table as read, before the computed columns and the filter
		const data::Table* source_table(const model::DataWidget& w, const model::Presentation& p);
		void clear_drawings() { _drawings.clear(); _tables.clear(); }
		// Content of a CSV file (absolute path), read once for each format; null when it cannot be
		const data::Table* table(const std::string& path, const data::Format& format);
		~Renderer();
		Renderer(const Renderer&) = delete;
		Renderer& operator=(const Renderer&) = delete;

		// `background` (0xRRGGBBAA) is the colour behind the wheel: it masks what widgets put outside the disc of their slide
		// `highlight` false: without the highlight of the focused widget (previews of the presenter screen)
		// The background image of the presentation in the screen rectangle [a, b], fixed: it does not follow the camera
		void draw_background(ImDrawList* dl, const model::Presentation& p, Textures& textures, const ImVec2& a, const ImVec2& b);
		void draw_slide(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, int index, Textures& textures,
			ImU32 background);
		void draw(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, Textures& textures, uint32_t background,
			bool highlight = true);
		// Light theme: dark grey slides become light, light grey texts and titles become dark; coloured ones stay
		void set_light(bool light) { _light = light; }
		// The widget which has the focus is drawn above the other widgets of its slide (-1: none)
		// The focused widget, drawn last of its slide; with `highlight`, the highlight of the presentation fades in on it.
		// Call once per frame of the main view.
		void set_focus(int slide, int widget, bool highlight);
		// The focus and its highlight as they stand, to draw another view (export) and come back
		struct FocusState { int slide, widget, hl_slide, hl_widget; float hl_amount; };
		FocusState focus_state() const { return { _focus_slide, _focus_widget, _hl_slide, _hl_widget, _hl_amount }; }
		void restore_focus(const FocusState& s) { _focus_slide = s.slide, _focus_widget = s.widget, _hl_slide = s.hl_slide, _hl_widget = s.hl_widget, _hl_amount = s.hl_amount; }
		// Focus at once, with its highlight whole (no fade)
		void show_focus(int slide, int widget, bool highlight)
		{
			_focus_slide = slide, _focus_widget = widget;
			_hl_slide = slide, _hl_widget = widget, _hl_amount = highlight && widget >= 0 ? 1.0f : 0.0f;
		}

	private:
		// A colour of the presentation as drawn: in the light theme a grey as light (or dark) as `dark_default` becomes `light_default`
		ImU32 themed(uint32_t rgba, uint32_t dark_default, uint32_t light_default) const;

		void draw_title(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p);
		// Circle linking the slides through their centres, drawn between them
		void draw_links(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p);
		void draw_joins(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p);
		// The title, the slides and the links
		void draw_scene(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, Textures& textures, uint32_t background);
		// Widget `n` of a slide where the layout puts it, turned if it is
		void draw_placed(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, int index, int n, Textures& textures);
		void draw_resting(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, int index, int n, Textures& textures);
		struct Place { model::Rect frame; float angle; };
		Place place_of(const model::Widget& w) const;
		// Fades, moves and scales the vertices drawn since `first`, around the centre of the widget on the screen
		static void appear(ImDrawList* dl, int first, const ImVec2& center, const ImVec2& size, model::Appear kind, float progress);
		// Veil, card, shadow and frame of the highlighted widget, and the widget over them
		void draw_highlight(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, Textures& textures);
		// Its part that goes with the widget; what is drawn will be turned by `angle`, `k`: how far the highlight has faded in
		void draw_raised(ImDrawList* dl, const Camera& cam, float angle, const Layout& layout, const model::Presentation& p, Textures& textures, float k);
		void draw_shape(ImDrawList* dl, const Camera& cam, const model::ShapeWidget& s, const ImVec2& lo, const ImVec2& hi);
		// One widget in its frame [lo, hi] (world units), upright
		void draw_widget(ImDrawList* dl, const Camera& cam, const model::Widget& w, const ImVec2& lo, const ImVec2& hi,
			const model::Presentation& p, Textures& textures);
		// Lines of text in a world rectangle; `size` is the font size in world units
		void draw_lines(ImDrawList* dl, const Camera& cam, ImFont* font, float size, const ImVec2& world_min, const ImVec2& world_max,
			ImU32 col, const char* text, bool wrap, int align);
		// Markdown of a text widget (imgui-md laid out in world units), clipped to its frame
		void draw_markdown(ImDrawList* dl, const Camera& cam, const model::TextWidget& t, const ImVec2& world_min, const ImVec2& world_max,
			const model::Presentation& p, Textures& textures);
		// Code with syntax colours, one line per source line, clipped to the frame
		void draw_code(ImDrawList* dl, const Camera& cam, const model::CodeWidget& c, const ImVec2& world_min, const ImVec2& world_max);
		void draw_drawing(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::DrawingWidget& w,
			const model::Presentation& p);
		void draw_drawing_in(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::DrawingWidget& w,
			const drawing::Drawing* d);
		void draw_data_widget(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::DataWidget& w,
			const model::Presentation& p);
		void draw_qr(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::QrWidget& w);
		void draw_connection(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::ConnectionWidget& w);
		void draw_gear(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::GearWidget& w);
		void draw_truth_table(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::TruthTableWidget& table);
		void draw_block(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::BlockWidget& w);
		void draw_block_symbol(ImDrawList* dl, const model::BlockWidget& w, ImVec2 c, float r, ImU32 color);
		void draw_control(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::ControlWidget& w);
		void draw_instrument(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::InstrumentWidget& w);
		void instrument_text(ImDrawList* dl, const std::string& text, ImVec2 at, float px, float room, ImU32 color, float align_x, float align_y);
		void draw_poll(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::PollWidget& w);
		// A QR code in a screen square, on white with its margin
		void draw_qr_square(ImDrawList* dl, const std::string& text, const ImVec2& o, float side, ImU32 ink, ImU32 paper);
		void draw_generative_widget(ImDrawList* dl, const ImVec2& lo, const ImVec2& hi, const model::GenerativeWidget& g, ImTextureID image);
		void draw_clock(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::ClockWidget& w);
		void draw_camera(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::CameraWidget& w);
		void draw_audio(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::AudioWidget& audio);
		void draw_speaker(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::SpeakerWidget& speaker);
		void draw_media(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::MediaWidget& m);
		void draw_image(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::ImageWidget& img,
			const model::Presentation& p, Textures& textures);

		Fonts _fonts;
		bool _light = false;
		std::map<const void*, std::vector<float>> _instrument_trend;	// the values of a trend, one each tenth of a second
		std::map<const void*, double> _instrument_trend_time;
		std::map<const void*, std::vector<ImVec2>> _instrument_xy;
		struct Alarm { std::string time; int level = 0; double value = 0.0; bool acknowledged = false; };
		struct AlarmLog { std::vector<Alarm> entries; int level = 0; bool ack = false; };
		std::map<const void*, AlarmLog> _instrument_alarms;	// the entries of an alarm log, newest last
		std::map<const void*, float> _instrument_phase;		// the run of a pipe, the angle of a pump		// the trail of an XY oscilloscope, as fractions of its scales
		std::map<const void*, double> _instrument_eased;	// value drawn by each instrument, which moves towards its own
		int _focus_slide = -1, _focus_widget = -1;
		static constexpr float highlight_fade = 0.35f;	// seconds
		int _hl_slide = -1, _hl_widget = -1;			// the highlighted widget
		float _hl_amount = 0.0f;						// 0..1, how far its highlight has faded in
		ImU32 _background = 0;
		bool _highlighting = true;						// the frame being drawn shows the highlight
		// parsed markdown of the text widgets drawn lately, by widget
		struct Markdown
		{
			struct Part
			{
				std::string formula;				// a display formula, or
				ImGuiMdDocument* doc = nullptr;		// the text between formulas
			};
			std::string text;
			std::vector<Part> parts;
			std::pair<std::string, ImVec2> fitted;	// text and frame the scale of a translation was measured for
			float fit = 1.0f;
			int tick = 0;							// draw call that used it last
		};
		std::unordered_map<const model::Widget*, Markdown> _markdown;
		int _tick = 0;								// counts the calls of draw(): entries unused for long are dropped
		// colours of the code widgets, by widget
		struct Code
		{
			std::string code, language, expanded;	// source, language, source without tabs
			std::vector<highlight::Span> spans;		// in `expanded`
			int tick = 0;							// draw call that used it last
		};
		std::unordered_map<const model::Widget*, Code> _code;
		std::unordered_map<std::string, std::unique_ptr<drawing::Drawing>> _drawings;	// by path
		std::unordered_map<std::string, QrShape> _qr;	// by level and text
		std::unordered_map<std::string, std::unique_ptr<data::Table>> _tables;			// by path and format
	};
}

#endif
