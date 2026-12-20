// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The application: menu, files of the presentation, preferences, and the commands of the test scripts

#pragma once
#ifndef _APP_H
#define _APP_H

#include "imgui_app_render.h"
#include "analysis/checker.h"
#include "imgui_app.h"
#include "media/camera.h"
#include "media/microphone.h"
#include "media/player.h"
#include "common/text_diff.h"
#include "common/update_check.h"
#include "model/presentation.h"
#include "model/recording.h"
#include "model/fields.h"
#include "model/plugin_info.h"
#include "net/mqtt_client.h"
#include "net/midi.h"
#include "net/serial.h"
#include "net/poller.h"
#include "net/vote_server.h"
#include "remote/channel.h"
#include "media/sound.h"
#include "ui/preferences.h"
#include "script/pyscript.h"
#include "ui/prose_field.h"
#include "ui/window_zoom.h"
#include "view/camera.h"
#include "view/renderer.h"
#include "view/textures.h"
#include "view/layout.h"
#include "view/polygon.h"
#include <array>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

struct ImGuiWindow;

namespace ui
{
	// Puts the main window where it was the last time, if a monitor still shows its title bar
	void restore_window(GLFWwindow* window, const Preferences::Placement& placement);

	// The folders of `root` that hold a presentation, sorted by name
	std::vector<std::string> folders_in(const std::string& root);
	// The ones delivered in `name` ("samples", "templates") beside the executable, else up the tree (run from a build folder)
	std::vector<std::string> delivered_folders(const std::string& name);
	// The text of a delivered presentation in the language of the interface
	std::string translated(const std::string& text);
	// The files of the assets used by the JSON of a widget or a slide (app_history.cpp): whether there are any, and their copy from the
	// presentation of `source` into `target`, with their new names
	bool uses_files(const json::Value& value);
	void bring_files(json::Value& value, const std::string& source, model::Presentation& target);
	// Whether a widget, or one of a list "widgets", is a connection to the outside
	bool has_connection(const json::Value& v);
	// True for the JSON of a script, or of a slide that holds one
	bool has_script(const json::Value& value);

	class App : public imgui_app::Application
	{
	public:
		// Box in slide units, x then y
		struct Box { float lo[2], hi[2]; };
		// What changed between two states: a sentence, and the texts that differ
		struct TextChange { std::string name; std::vector<text_diff::Piece> pieces; };
		struct Change { std::string label; std::vector<TextChange> texts; };
		// `folder`: presentation to open at the start, may be empty
		App(imgui_app::Window& window, Preferences& prefs, const std::string& prefs_path, const std::string& folder);
		~App();

		void frame() override;
		// Script commands: new | open FOLDER | save [FOLDER] | title TEXT | add_slide [TITLE] | add_widget SLIDE TYPE
		// | prefs | lang CODE | dump | overview | view CX CY SCALE | zoom FACTOR | next | prev | goto SLIDE [WIDGET]
		// | edit (creation mode on/off) | select SLIDE [WIDGET] | widget (properties window) | undo | redo
		// | selectmany SLIDE WIDGET... | hold ctrl|shift|left|right|none (kept down for the next commands) | edittext
		// | combine 0..3 (see view::Boolean) | grow DISTANCE | connect (the selection) | route 0..2 | heads START END | connector (tool)
		// | align 0..7 | order 0..3 (of the selection, see Align and Order)
		// | editgrab (the next drags act as Ctrl+Shift drags) | presenter (presenter screen on/off)
		// | theme light|dark | logwindow (log window on/off) | about | activate SLIDE WIDGET (Alt+click on a widget) | presentershot FILE (image of the presenter screen at its next frame)
		// | layout wheel|snake|line|grid|free | shape disc|square|none | columns N
		// | angle SLIDE WIDGET DEGREES | highlight DIM SHADOW FRAME [GLOW [ZOOM BLUR]] (fractions, but the width of the frame)
		// | transition fly|fade|page|flip|zoom [SECONDS [X1 Y1 X2 Y2]] (of the presentation) | exportpdf FILE [slides] (a page per step, or per slide) | exportpng FOLDER [slides] [WIDTH]
		// | addshape SLIDE rectangle|ellipse|line|arrow|double_arrow X Y W H [ANGLE] | pen (pen on/off)
		// | scriptcode SLIDE WIDGET FILE (code of a script widget, read from a file) | scripts allow|deny|trust|dialog
		// | scriptrecord SLIDE WIDGET (records the next frame of a script) | scriptstep N
		// | splash SECONDS|play (stopped at this time, or played) | welcome show|done | historywindow | copy | cut | paste | template NAME
		// | style new|apply|size|rename|delete SLIDE WIDGET [VALUE] (style of a text widget)
		bool command(const std::vector<std::string>& args) override;

	private:
		// What waits for the answer to "save the changes?"
		enum class Pending { None, New, Choose, Template, Open, Import, Follow, Back, Quit };	// Choose: the window of a new presentation

		void shortcuts();
		void menu_bar();
		void canvas();
		void canvas_input();
		// Light or dark interface (and the default background of the wheel with it)
		void set_theme(int theme);
		void apply_theme();
		// Animated move to the whole wheel
		void overview(bool animated);
		// Changes the layout; the free layout keeps the places the slides have in the current one
		void set_layout(model::LayoutKind kind);
		// The camera as a slide sees it, upright and at its normal size: the one to use with the frames of its widgets
		view::Camera slide_camera(int slide) const { return _layout.seen_from(slide, _camera); }
		bool join_rows(model::Slide& slide);			// the links to other slides, in a form
		bool slide_place_rows(model::Slide& slide);		// level, angle and scale, in a form
		// Click on the wheel: frames the slide under the point, or the widget under it when the slide is large on screen
		void click(const ImVec2& screen);
		// Animated move to a slide (widget -1: the whole slide) or one of its widgets; it becomes the current position
		void go_to(int slide, int widget, int dir = 0, bool whole = false);	// `dir`: 1 forward, -1 back, 0 = from the order of the slides; `whole`: see _whole
		view::View framing(int slide, int widget) const;	// the view showing a slide (widget -1) or one of its widgets, upright
		// One step along the presentation: each slide whole, then its widgets in order, then the next slide. `dir` is +1 or -1.
		void step(int dir, bool whole = false);
		// Centre of the part of the window that shows the slides
		ImVec2 view_center() const;
		// Fixed point of a zoom with the keys: the mouse when it is over the slides, else the centre of the view
		ImVec2 zoom_point() const;
		// During the presentation mode, the pointer goes away when the mouse rests
		void hide_pointer();
		// Closer (1, up arrow): from the overview to the current slide, then to its last seen widget, or its first one; back (-1, down arrow)
		void jump_slide(int dir);					// the next or previous slide, whole, skipping the widgets left on this one
		void change_level(int dir);
		// The position one step away from the current one; false at the ends
		bool neighbour(int dir, int& slide, int& widget) const;
		void status_bar();
		void properties_window();
		void unsaved_popup();

		// ---- Links and tooltips of the widgets (app_links.cpp) ----
		// The widget under a screen point, when its slide is large enough on screen to aim at widgets
		const model::Widget* widget_under(const ImVec2& screen, int* slide, int* widget) const;
		// Follows the link of a widget (a file or a command asks first); false when it has none
		bool activate(int slide, int widget);
		void run_link(const model::Widget& w);
		// Another presentation reached from this one, then the way back, at the step that was left
		struct Caller { std::string path; int slide, widget; };
		std::vector<Caller> _callers;				// the last one is the one to come back to
		bool _following_talk = false;				// its opening is to be played
		bool _following = false;					// the presentation being opened is the next of the chain, or the previous one
		int _arrive_slide = -1, _arrive_widget = -1;	// shown at once when the presentation opens
		int _then_slide = -1, _then_widget = -1;		// reached by a flight once the opening is played
		void fly_then();
		std::string linked_path(const std::string& target, int& slide) const;
		// chain: 0 = a link, the way back is kept; 1 = the presentation after this one, -1 = the one before, which opens at
		// its last slide unless the target names one
		void follow(const std::string& target, int chain = 0);	// asks first about the unsaved changes
		void follow_now(const std::string& target);
		int _link_chain = 0;
		bool chain_on(int dir);					// opens the presentation after the last step or before the first one, if any
		void come_back();
		void link_order();						// does what follow() or come_back() asked during the last frame
		Pending _link_order = Pending::None;
		std::string _link_target;
		void come_back_now();
		void add_presentation_button();			// a shape with a text, linked to the presentation chosen
		void add_presentation_thumbnail(std::string file = std::string());		// its thumbnail as an image, linked to it
		std::string import_thumbnail(const std::string& file);	// copied into the assets; empty if it has none
		bool write_thumbnail(const std::string& folder);
		int update_thumbnails();				// of the linked presentations, in the assets; the number replaced
		std::string presentation_target(const std::string& file) const;	// its name alone when it is beside this one
		bool opens_row(std::string& target);		// choice of the presentation and of its slide, in a form
		// Tooltip of the widget under the mouse, confirmation box
		void links_ui();
		// Reader of linked Markdown files and editor with preview for text widgets
		void open_document(const std::string& path);
		void open_markdown_editor();
		void document_window();

		// ---- Bar of icons and log (app_tools.cpp) ----
		void toolbar();
		// The log file, read again when it changes; filter, errors only, clear
		void log_window();
		void log_contents(bool docked);
		// Height taken at the bottom of the window by the docked log; 0 when it is free or hidden
		float log_dock_height() const;

		// ---- Icon and About box (app_about.cpp) ----
		static void set_icon(GLFWwindow* window);
		void about_window();

		// ---- Presenter screen (app_presenter.cpp) ----
		// Opens or closes the second window as the preferences ask, and draws it
		void presenter();
		void toggle_presenter();
		void start_presenting(bool from_start);			// full screen, from the whole talk or from the current step
		void cover_screen();
		bool _covers_screen = false;				// the window has the size of the monitor
		void stop_presenting();							// back to the window, in creation mode
		void start_rehearsal();							// a talk from the start, timed slide by slide
		void rehearse_tick();
		void finish_rehearsal();						// keeps the times with the slides and shows them
		void rehearsal_window();
		void presenter_pace();
		// review comments (app_comments)
		bool comments_shown() const;
		ImVec2 comment_screen(int slide, const model::Comment& c) const;
		ImVec2 comment_point(int slide, const ImVec2& screen) const;
		void add_comment();
		void draw_comments(ImDrawList* dl) const;
		bool comments_input();
		void open_comment(int slide, int k);
		void close_comment();
		void comment_window();
		void comments_window();
		void information_window();
		// live votes of the audience (app_poll)
		static std::string new_poll_id();
		void vote_update();
		void poll_properties(model::PollWidget& p);
		// instruments (app_instrument)
		bool channel_value(const std::string& name, double& out) const;
		void instrument_properties(model::InstrumentWidget& m);
		void control_properties(model::ControlWidget& c);
		bool channel_rows(std::string& channel, bool writes, const char* label = "PROP_CHANNEL");
		// A channel name not used yet by a control of the presentation: switch1, switch2...
		std::string new_channel_name(const std::string& stem) const;
		// wires between controls and instruments (app_wires)
		ImVec2 port_position(int widget, bool output, int slot = 0) const;
		int port_at(ImVec2 screen, bool output, int* slot = nullptr) const;
		bool wires_shown() const;
		bool wires_input();
		void draw_wires(ImDrawList* dl);
		// blocks of calculation (app_blocks)
		void update_blocks();
		double block_output(const model::BlockWidget& b) const;
		void block_properties(model::BlockWidget& b);
		void update_gears();
		double gear_angle(const model::GearWidget& g) const;
		void gear_properties(model::GearWidget& g);
		void update_connections();
		// -1 not allowed, then net::MqttClient::State: 0 stopped, 1 connecting, 2 connected, 3 failed
		int connection_state(const model::ConnectionWidget& c) const;
		void connection_properties(model::ConnectionWidget& c);
		void gamepad_properties(model::ConnectionWidget& c);
		void midi_properties(model::ConnectionWidget& c);
		void serial_properties(model::ConnectionWidget& c);
		void poller_properties(model::ConnectionWidget& c);
		int _gamepad_learn = -1;
		std::string _midi_learn_from;				// the last MIDI message when learning started: the row waits for another					// the row filled by the next input moved
		// Puts a gear against the one it meshes with, at the same module and the distance of their pitch circles
		void place_gear(model::GearWidget& g);
		// The mouse on a control during the talk (`live`), in its window between the screen points lo and hi
		void use_control(const model::ControlWidget& c, ImVec2 lo, ImVec2 hi, bool live);
		// libraries of drawn objects (app_objects)
		struct ObjectEntry { std::string path, label; };
		struct ObjectCategory { std::string order, label, folder; bool own = false; std::vector<ObjectEntry> objects; };
		void load_objects();
		// Objects of the user, in <data>/objects/<category>/<name>.svg: a folder of SVG files becomes a category
		static std::string own_objects_root();
		int import_object_folder(const std::string& folder);	// number of files taken; 0 = none
		bool add_own_objects(const std::vector<std::string>& files, const std::string& category);
		bool rename_object_item(const std::string& path_or_folder, const std::string& name);
		bool delete_object_item(const std::string& path_or_folder);
		struct ObjectAsk { int kind = 0; std::string target, text; };	// 1 rename, 2 delete: the question being asked
		ObjectAsk _object_ask;
		void object_question();
		// Library of widgets (app_widgets.cpp): the widgets of Evisto and the .evw files of the user
		struct WidgetPreview { std::string file; std::vector<std::string> items; bool script = false; };
		static std::string own_widgets_root();
		void widgets_window();
		void load_own_widgets();
		bool keep_widget_file(const std::string& file);
		void read_widget_preview(const std::string& file);
		void add_builtin_widget(int id);
		bool _show_widgets = false, _widgets_loaded = false;
		std::vector<std::string> _own_widgets, _delivered_widgets;	// widget files: the user's, and the ones delivered
		WidgetPreview _widgets_preview;
		WindowZoom _widgets_zoom;
		float _widgets_side = 0.0f, _widgets_list = 0.0f;	// widths of the first two panes in pixels, 0 = not set yet; the third takes the rest
		int _widgets_origin = 0, _widgets_category = -1;	// 0 all, 1 delivered (with a category), 2 the user's
		std::string _widgets_find, _widgets_pick, _widgets_delete;	// pick: "b<id>" or "f<file>"
		bool add_object(const std::string& path);
		void objects_window();
		static std::string duration_text(double seconds);	// m:ss, or h:mm:ss
		void refit(const ImVec2& previous_size);		// frames the current step again after the window changed for the presentation
		int window_monitor() const;						// index of the monitor holding the centre of the main window
		// Contents of the second window: timer, current and next positions, notes
		void presenter_ui();
		void presenter_keys();
		// The wheel in a rectangle of the second window, framed on a slide (widget -1) or a widget
		void presenter_view(const char* label, const ImVec2& pos, const ImVec2& size, int slide, int widget, bool highlight);

		// ---- Creation mode (app_editor.cpp) ----
		// Left panel: slides, then the widgets of the selected slide
		void editor_panel();
		// Properties of the selected widget, by type
		void widget_window();							// properties of the selected widget, else of the slide or of the presentation: docked on the right, or free
		void slide_properties(model::Slide& slide);
		void presentation_properties();					// in its window, and in the panel when nothing is selected
		std::string properties_title();
		void toggle_properties();						// shown in creation mode only, which it starts
		void widget_header(bool docked);				// its button to dock or free it
		void widget_properties(model::Widget& widget);
		float widget_dock_width() const;				// 0 when it is not docked or not shown
		// Rows of the style of a text: choice, new from the text, rename, delete
		void style_rows(model::TextWidget& text);
		char _style_name[128] = {};					// name typed in the rename box
		// Left drag on the wheel in creation mode (Ctrl+Shift+left drag elsewhere): moves the widget under the mouse, or resizes the
		// selected one by its edges.
		// Returns true when it took the mouse this frame.
		bool edit_input();
		// Outline and handles of the selected widget
		void draw_selection(ImDrawList* dl);
		// Pictures of the kinds of shapes; true when one is picked
		static bool shape_grid(model::ShapeWidget::Kind& picked);

		// ---- Selection, guides, menu and text on the view (app_select.cpp) ----
		// Widgets selected on the current slide, in their order: _widget, the ones added to it, and their groups whole
		std::vector<int> selection() const;
		bool is_selected(int slide, int widget) const;
		// Selects widgets of a slide; the last one is the one of the properties (empty: the slide itself)
		void select(int slide, const std::vector<int>& widgets);
		void toggle_selected(int slide, int widget);
		void select_all();
		void delete_selection();
		void duplicate_selection();
		// Puts widgets on the current slide, over the selection, and selects them
		void insert_widgets(std::vector<std::unique_ptr<model::Widget>> added);
		void group_selection(bool on);
		enum class Order { Front, Forward, Backward, Back };
		void order_selection(Order order);
		enum class Align { Left, Center, Right, Top, Middle, Bottom, SpreadH, SpreadV };
		void align_selection(Align align);
		// They select the slide they leave in place; the view does not move
		void add_slide();
		void duplicate_slide();
		// Library of slides (app_library.cpp)
		struct SlideModel
		{
			std::string name;
			bool own = false;						// made by the user, else delivered
			model::Presentation look;				// its slide, with the look of this presentation
			view::Layout layout;
		};
		std::vector<std::unique_ptr<SlideModel>> _library;	// while its window is open
		bool _open_library = false, _open_save_model = false;
		std::string _model_name;					// typed in the window that saves a model
		// Picture of the widget picked in the library of widgets: a slide of its own, and the working folder of its files
		std::unique_ptr<SlideModel> _widgets_model;
		std::string _widgets_model_key, _widgets_work;
		void clear_widgets_picture();
		void sample_widgets_picture(int id);
		std::unique_ptr<SlideModel> widgets_picture(int id);
		std::map<int, std::unique_ptr<SlideModel>> _widgets_icons;	// the small pictures of the list, by entry
		void load_library();
		void adopt(SlideModel& m) const;
		void add_from_model(const SlideModel& m);
		bool save_model(const std::string& name);	// the current slide
		void delete_model(const SlideModel& m);
		void ask_save_model();
		void library_window();
		// The window of a new presentation (app_new): a model, a layout, a shape of slide and a theme, as pictures
		void new_window();
		void build_new_choice(model::Presentation& p, int model, int layout, int shape, int theme) const;
		void draw_overview(const model::Presentation& p, const view::Layout& layout, const ImVec2& a, const ImVec2& b);
		bool _open_new = false;
		std::vector<json::Value> _new_models;			// the delivered models, read when the window opens
		std::vector<std::string> _new_names;
		std::array<int, 4> _new_choice{ -1, -1, -1, -1 };
		std::array<int, 4> _new_start{ -1, -1, -1, -1 };	// the choices the window opens with (test command)	// model, layout, shape, theme; -1: blank, or as the model has it
		std::map<int, std::pair<std::unique_ptr<model::Presentation>, view::Layout>> _new_model_previews, _new_layout_previews;
		std::unique_ptr<model::Presentation> _new_preview;
		view::Layout _new_preview_layout;
		std::string _new_preview_key;
		void choose_model();
		void name_model();
		// tight: framed on its widgets rather than on the whole slide, for the small pictures of a list
		void draw_model(const SlideModel* m, const ImVec2& a, const ImVec2& b, bool tight = false);
		void library_command(const std::vector<std::string>& args);
		void delete_slide();
		void move_slide(int from, int to);
		void move_widget(int from, int to);
		// Slides of the panel: thumbnails and titles, put in order by a drag
		void slide_list();
		// Drag of a row of a list: the row it starts from and the one it is dropped on, when it is
		bool reorder_row(const char* type, int index, int& from, int& to);
		std::vector<int> _more;						// selected with _widget, as long as it and the slide are these:
		int _more_slide = -1, _more_widget = -1;
		// Widgets that follow the mouse, and their frames at the press
		std::vector<int> _grab_list;
		std::vector<model::Rect> _grab_frames;
		std::vector<std::array<model::Point, 2>> _grab_ends;	// of the connectors among them
		void begin_widget_grab();
		void move_grabbed(float dx, float dy);
		static Box box_of(const model::Widget& w);	// slide units, its angle included
		static Box box_of(const std::vector<std::unique_ptr<model::Widget>>& widgets, const std::vector<int>& indices);
		// ---- Several widgets resized and turned together (app_group.cpp) ----
		// Box around the selected widgets that are not locked; false when there is nothing to resize
		bool group_box(Box& box) const;
		// Its corners on screen, from the top left one, clockwise, and its rotation knob
		bool group_corners(ImVec2 out[4], ImVec2& knob) const;
		int group_handle(const ImVec2& screen) const;	// edges or Rotate, 0 = none
		void begin_group_grab();
		void drag_group(const ImVec2& mouse);
		void draw_group(ImDrawList* dl, unsigned int color) const;
		bool _grab_group = false;					// the grab is the one of the box
		Box _grab_box{};							// at the press
		float _grab_turn = 0.0f;					// degrees since the press
		std::vector<float> _grab_angles;			// of the widgets of _grab_list at the press,
		std::vector<std::vector<float>> _grab_lengths;	// and their lengths (see model::Widget::lengths)
		// Line shown while a moved edge is on it: axis 0 = vertical, at x = `at`
		struct Guide { int axis; float at, from, to; };
		std::vector<Guide> _guides;
		std::vector<Box> snap_targets() const;
		// Shift which puts the nearest of some edges on a line of the other widgets or of the slide; 0 when none is close
		float snap(int axis, const float* edges, int count) const;
		void add_guides(int axis, const float* edges, int count, const Box& moved);
		void draw_guides(ImDrawList* dl) const;
		void end_marquee();
		void context_click(const ImVec2& screen);
		void context_menu();
		void arrange_items();						// group, order, alignment
		bool _open_context = false;
		ImVec2 _context_world{ 0.0f, 0.0f };
		// Text of a widget that can be edited in place, null when it has none
		static std::string* inline_text(model::Widget& w, float* size = nullptr);
		bool edit_inline();
		void inline_editor();
		ProseField _inline_field;
		bool _in_place = false;
		int _inline_focus = 0;						// frames left to give it the focus
		int _inline_frame = -1;						// frame of the request: the field comes in the next one, the Enter key is not typed in it
		int _inline_slide = -1, _inline_widget = -1;
		// Screen position of the rotation knob of a widget of the selected slide
		ImVec2 knob_position(const model::Widget& widget) const;
		model::Widget* selected_widget();
		static std::string widget_label(const model::Widget& widget);	// its type and the start of its content
		// New widget of a type on the selected slide, centred; images ask for a file
		// `shape`: the kind of a new shape widget
		void add_widget(model::WidgetType type, model::ShapeWidget::Kind shape = model::ShapeWidget::Kind::Rectangle,
			const std::string& file = "");
		// Tools of the creation mode which draw a free shape on a slide: a drag of the pen, or a click for each point
		enum class Tool { None, Pen, Polygon, Curve, Connector, Join };
		Tool _tool = Tool::None;
		uint32_t _pen_color = 0xFFC84AFF;
		float _pen_width = 10.0f;					// slide units
		std::vector<ImVec2> _stroke;				// world points of the stroke being drawn
		int _stroke_slide = -1;
		void set_tool(Tool tool);
		// Handle the tool; true when it took the mouse
		bool tool_input();
		bool pen_input();
		bool path_input();
		// A click there would close the path being drawn
		bool closes_path(const ImVec2& screen) const;
		// Ends the stroke: a free shape widget on its slide
		void finish_stroke(bool smooth, bool closed);
		void draw_stroke(ImDrawList* dl) const;
		// Annotations of a talk (app_annotate.cpp): pen, highlighter and eraser on the plane of the slides; not saved
		enum class Ink { Off, Pen, Highlighter, Eraser };
		struct Stroke
		{
			std::vector<ImVec2> points;				// world
			uint32_t color = 0xFF3B30FF;
			float width = 4.0f;						// world units
			bool highlighter = false;
		};
		Ink _ink = Ink::Off;
		uint32_t _ink_color = 0xFF3B30FF;
		float _ink_width = 4.0f;					// pixels of the pen at the time of the stroke
		std::vector<Stroke> _strokes;
		Stroke _live;								// the stroke being drawn
		bool _inking = false;						// the button is down on a stroke
		ImVec2 _ink_last{ 0.0f, 0.0f };				// mouse at the last frame of the eraser
		int _ink_escape_frame = -1;					// frame in which Escape put the tool away
		bool can_annotate() const;
		// Recording and playback of the annotations (app_annotate.cpp)
		void record_ink(int op, int b = 0, const ImVec2& at = {}, float size = 0.0f, const std::string& color = {});
		void play_ink(const model::RecordedEvent& e);
		void set_ink(Ink ink);
		bool annotate_input();
		void annotate_ui();
		void draw_annotations(ImDrawList* dl, const view::Camera& cam) const;
		void keep_annotations();
		void clear_annotations();
		// Edition of the points of the selected free shape, in place of its frame
		bool _edit_points = false;
		int _points_slide = -1, _points_widget = -1;	// the shape edited: another selection ends the edition
		int _point = -1;								// selected point
		ImVec2 _point_offset{ 0.0f, 0.0f };				// from the mouse to the grabbed point, in the axes of the shape
		static constexpr int PointGrab = 64;			// value of _grab while a point follows the mouse
		// The shape whose points are edited, null when none
		model::ShapeWidget* edited_points();
		void edit_points(bool on);
		// Where the points, and the places that would take a new one between two of them, are on the screen
		void point_handles(const model::ShapeWidget& shape, std::vector<ImVec2>& points, std::vector<ImVec2>& middles) const;
		// Handles the points; true when it took the mouse
		bool points_input();
		void draw_points(ImDrawList* dl);
		// Points of a free shape in slide units, in its axes and from its centre
		static std::vector<ImVec2> local_points(const model::ShapeWidget& shape);
		// Shapes made of few points: the polygons and the ellipse
		static bool can_convert(const model::ShapeWidget& shape);
		// Makes it a free shape of the same look, whose points are then edited
		void convert_to_points(model::ShapeWidget& shape);
		// Gives a free shape its points, in its axes and from `center` (slide), and the frame that holds them
		static void fit_points(model::ShapeWidget& shape, const ImVec2& center, const std::vector<ImVec2>& points);

		// ---- Operations on shapes, connectors (app_shapes.cpp) ----
		std::vector<int> selected_shapes() const;		// the closed ones of the selection
		// The selected shapes become one, in place of the lowest
		void combine_selection(view::Boolean operation);
		void grow_shape(model::ShapeWidget& shape, float by);	// shrinks when negative
		// Makes it a free shape of these contours (slide units)
		static void set_contours(model::ShapeWidget& shape, const view::Contours& contours);
		float _grow_by = 20.0f;
		// Number naming a widget, given when it has none
		int widget_id(int slide, int widget);
		void connect_selection();						// each selected widget to the next one
		model::ShapeWidget::End end_at(int slide, const ImVec2& world);
		// Links between slides (app_joins.cpp): the tool waits for a click on the other slide
		void start_join();
		bool join_input();
		void join_slides(int from, int to);
		bool select_join(const ImVec2& screen);			// click on the line of a link: shows its properties
		void draw_join_tool(ImDrawList* dl) const;
		int _join_from = -1;
		int _wire_from = -1;
		int _wire_slot = 0;
		int _wires_slide = 0;						// during the talk, the slide whose wires are drawn
		int wires_slide() const { return _editing ? _slide : _wires_slide; }
		void draw_slide_wires(ImDrawList* dl);
		std::map<const void*, int> _mixer_strip;				// the strip of each mixer held by the mouse
		std::map<const void*, std::string> _keypad_entry;	// the figures typed on each keypad, not yet written						// which output of that widget
		// what a block keeps from one frame to the next (app_blocks)
		struct BlockState
		{
			double out = 0.0, since = 0.0, integral = 0.0, error = 0.0, step = 0.0, held = 0.0;
			double speed = 0.0;							// pendulum, spring: the derivative of `out`
			bool last_high = false, started = false, running = false;	// running: a stopwatch started by a press
		};
		std::map<const void*, BlockState> _block_state;
		struct GearState { double angle = 0.0; int frame = -1; };
		std::map<const void*, GearState> _gear_state;
		// the MQTT clients of the connection widgets (app_connections)
		struct ConnectionRun
		{
			std::unique_ptr<net::MqttClient> client;
			std::string signature;					// what the client was started with
			std::map<int, double> sent;				// last value sent by each row
			std::string last_topic, last_payload;
			std::unique_ptr<net::midi::Input> midi_in;	// Midi: the ports open, and their names
			std::unique_ptr<net::midi::Output> midi_out;
			std::string midi_in_name, midi_out_name;
			std::unique_ptr<net::SerialPort> serial;		// Serial: the port open, and what it was opened with
			std::string serial_signature;
			double serial_retry = 0.0;					// when to try again a port that failed
			std::unique_ptr<net::Poller> poller;		// Modbus, Http: the device asked at a steady pace
		};
		std::map<const void*, ConnectionRun> _connections;
		std::map<std::string, double> _connection_values;	// channel: last value received
		bool _connections_allowed = false;			// asked again each time a presentation is opened						// control whose wire follows the mouse (app_wires)
		int _join = -1, _join_slide = -1;				// the link unfolded in the properties, and its slide
		bool connector_input();							// the tool: a press starts a connector
		void drag_end();
		int end_handle(const model::ShapeWidget& connector, const ImVec2& screen) const;	// 0, 1, or -1
		void draw_connector(ImDrawList* dl, const model::ShapeWidget& connector) const;
		void draw_targets(ImDrawList* dl) const;		// where the widget under the mouse can be attached
		static void shift_widget(model::Widget& w, float dx, float dy);
		void route_connectors();						// after any change of the widgets they follow (app.cpp)
		int _connector_end = 0;							// end that follows the mouse
		bool _connector_new = false;

		// Asks for an image file and copies it into the assets; empty if cancelled or failed
		std::string import_image();
		std::string _next_image;					// taken by import_image() instead of asking for a file
		// Undo history: snapshots of the presentation as JSON. A change is recorded once no field is being edited, so a drag
		// or a typed text makes one step.
		void reset_history();
		void commit();
		void undo();
		void redo();
		void restore(const std::string& state);

		// Runs `action` now, or after the user answered the unsaved changes popup
		void request(Pending action, const std::string& folder = "");
		// Import of a PowerPoint or Impress file (app_import.cpp)
		void ask_import();
		// Widgets as plugin files, .evw (app_plugin.cpp)
		// the selected widgets, with a manifest and a thumbnail (a PNG file) when given; asks for the file when none is given
		bool export_plugin(const std::string& path = "", const model::PluginInfo* info = nullptr, const std::string& thumbnail = "");
		struct PluginMeta { model::PluginInfo info; std::string thumbnail; };	// thumbnail: extracted PNG, empty = none
		const PluginMeta& plugin_meta(const std::string& file);
		void show_plugin_guide(const model::PluginInfo& info);	// in the reader, in the language of the interface
		// window that names the selected widgets, in each language, before they are written to a file
		void open_plugin_export();
		void plugin_export_window();
		void capture_plugin_thumbnail();
		void plugin_capture_step();					// at the time of the export of the pages, before the windows of the slides
		void choose_plugin_thumbnail();
		struct PluginDraft
		{
			bool open = false;
			model::PluginInfo info;
			std::string language;					// of the texts being written
			std::string thumbnail, folder;			// PNG file, in a working folder
			int capture_until = -1;					// frame up to which the thumbnail is taken again; -1 = kept as it is
		};
		PluginDraft _plugin_draft;
		std::map<std::string, PluginMeta> _plugin_meta;	// by widget file; cleared when the library is read again
		std::string _plugin_cache;					// working folder of the extracted manifests and thumbnails
		int _plugin_serial = 0;
		bool import_plugin(const std::string& path = "");
		// A page of a PDF in an image widget (app_pdf.cpp)
		bool add_pdf(const std::string& path = "", int page = 1);
		bool set_pdf_page(model::ImageWidget& image, int page);
		int pdf_pages(const std::string& relative);					// 0 when it cannot be read
		std::string pdf_page_file(const std::string& pdf, int page);
		std::map<std::string, int> _pdf_pages;
		bool import_office(const std::string& path);
		void run_pending();
		void new_presentation();
		void reset_channels();
		// A new presentation filled from a folder of "templates", its {{KEY}} tokens translated
		void new_from_template(const std::string& folder);
		// Title, body and note, named in the language of the interface
		void default_styles();
		// Opens a folder, its presentation.json, or a file .evo
		bool open(const std::string& path);
		// Saves where the presentation is, else asks for a file
		bool save();
		bool save_as();
		bool save_as_folder();
		bool save_to(const std::string& path);			// a file when the name ends with .evo, else a folder
		static std::string ask_presentation();		// path chosen by the user; empty when cancelled
		void ask_open();
		void ask_open_folder();
		static bool can_open(const std::string& path);
		// What the user sees as the presentation: its file, or its folder; empty while it was never saved
		const std::string& document() const;
		std::string _archive;						// path of the file; empty when the presentation is a folder
		// New empty folder for the content of a file
		static std::string new_work_folder();
		// Deletes the folders of the processes that have ended, and the ones of this process if `own`
		static void remove_work_folders(bool own);

		void touch();								// the presentation changed
		void status(const std::string& text, bool error = false);
		void update_title();
		void save_preferences();

		imgui_app::Window& _window;
		Preferences& _prefs;
		std::string _prefs_path;
		model::Presentation _presentation;
		bool _modified = false;

		view::Camera _camera;
		view::Layout _layout;
		view::Textures _textures;
		view::Renderer _renderer;
		bool _fit_pending = true;					// show the whole wheel once the viewport is known
		bool _pressed = false;						// left button went down on the wheel
		bool _dragged = false;						// ... and moved beyond the drag threshold: not a click
		bool _panning = false;						// right button went down on the wheel: the view follows the mouse
		int _slide = -1, _widget = -1;				// current position: -1 slide = none yet, -1 widget = the whole slide
		int _level_slide = -1, _level_widget = -1;	// widget left by going back, see change_level
		bool _whole = false;						// the current widget was reached with its whole slide in view, and is not highlighted
		bool _overview_shown = false;				// whole talk shown (Home): the position is kept, without its highlight

		bool _editing = false;						// creation mode: panel of the slides and widget window
		bool _presenting = false;					// presentation mode: the slides alone, full screen
		double _pointer_time = 0.0;					// last use of the mouse, see hide_pointer
		bool _pointer_hidden = false;
		bool _stop_presenting = false;				// asked from the presenter screen, done in the next frame of the main window
		void follow_window();						// notes where the window is, except while it covers the screen
		void save_window() const;					// in the preferences, when the window is left
		bool _keep_window = false;
		Preferences::Placement _placement;
		bool _window_maximized = false;				// the window as it was before the presentation
		int _window_x = 0, _window_y = 0, _window_w = 0, _window_h = 0;
		double _refit_until = -1.0;
		float _panel_width = 340.0f;
		bool _show_widget = false;
		bool _was_editing = false, _back_from_talk = false;	// creation mode opens the properties, except when the talk ends
		float _dock_width = 0.0f;					// of the docked properties in the last frame
		view::FontCache _font_cache;
		// grab of a widget (plain drag in creation mode, Ctrl+Shift drag elsewhere): bits of the edges that follow the mouse,
		// all four = a move
		enum Edge { Left = 1, Right = 2, Top = 4, Bottom = 8, Move = 15 };
		int _grab = 0;
		// A fade or a page running between two views (the camera is already on the new one)
		struct TransitionState
		{
			model::Transition kind = model::Transition::Fly;	// Fly: none running
			view::View from;
			double start = -1.0, duration = 0.0;	// start < 0: begins at the next frame
			bool forward = true;					// page: the old view leaves to the left; back: the new one comes from the left
			std::unique_ptr<imgui_app::render::Target> picture;	// flip, zoom: a whole view as a texture
			int width = 0, height = 0;				// of the picture
		} _transition;
		// Blurred pictures of the highlight; one per use in a frame: the draw lists keep their textures until its end
		struct Blur
		{
			std::unique_ptr<imgui_app::render::Target> a, b;
			int width = 0, height = 0, used = 0;	// `used`: frame
		};
		std::vector<Blur> _blurs;
		bool blurred(const ImVec2& size, float radius, const view::Renderer::Scene& scene, view::Renderer::Picture& out);
		// The rows of a highlight, inside a form; true when something has changed
		static bool highlight_rows(model::Highlight& h);
		// Pace of the moves of the view during the talk
		Curve talk_curve() const { return _editing ? Curve() : _presentation.transition_curve; }
		// Draws what `fill` puts in a draw list of width x height into `target`
		void draw_offscreen(imgui_app::render::Target& target, int width, int height, const std::function<void(ImDrawList*)>& fill);
		// Draws the transition running, or the view alone; returns false when none runs
		bool draw_transition(ImDrawList* dl);
		// The effect that opens the presentation, played on the view of the whole talk. Any move of the view ends it: the
		// slides then reach their places while the view goes.
		struct OpeningState
		{
			model::Opening kind = model::Opening::None;	// None: none running
			double start = -1.0, duration = 0.0;	// start < 0: begins at the next frame
			float from = 0.0f;						// progress at `start`
			bool holds_view = true;					// false once the view was moved
			view::View last;						// the one it gave: another one is a move
		} _opening;
		void begin_opening();
		bool opening_left() const;					// the view is no longer the one it gave
		void end_opening();							// hurries the slides to their places
		double opening_clock() const;				// of the playback when there is one: a pause holds the effect
		float opening_progress() const;
		void opening_layout();						// the slides of this frame
		void opening_view();						// and the view, after the moves of the user
		void rest_layout();							// puts the slides back to their places
		// creation mode: button pressed on a widget, which is grabbed once the mouse moves past the drag threshold
		int _pending_grab = 0, _pending_slide = -1, _pending_widget = -1;
		// free layout, creation mode: a drag on a slide outside its widgets moves the slide
		static constexpr int SlideMove = 16;
		// the knob above the selected widget turns it
		static constexpr int Rotate = 32;
		// Shift+drag from an empty place: a box that selects the widgets inside
		static constexpr int Marquee = 128;
		static constexpr int EndGrab = 256;			// an end of a connector follows the mouse
		ImVec2 _grab_slide{ 0.0f, 0.0f };			// centre of the slide when its grab began
		ImVec2 _grab_mouse{ 0.0f, 0.0f };
		model::Rect _grab_frame;
		float _grab_angle = 0.0f;					// degrees, angle of the widget when its grab began
		bool _script_grab = false;
		// Steps of undo: a state of the presentation, named by the change which led to it
		struct Step
		{
			std::string state, label, time;
		};
		static constexpr size_t max_undo = 200;
		std::vector<Step> _undo, _redo;
		std::string _state;							// the presentation as recorded last
		std::string _state_label, _state_time;
		std::string _next_label;					// name of the next step, instead of the one found by comparing
		// Changes from one JSON state to another, one line each
		std::vector<Change> differences(const std::string& before, const std::string& after) const;
		void show_changes(const std::vector<Change>& changes) const;
		// Changes tab: the step whose details are shown, and what it was compared for
		int _step_shown = 0, _step_compared = -1, _step_present = -1, _step_count = 0;
		std::string _step_time;
		std::vector<Change> _step_changes;
		std::string change_label(const std::string& before, const std::string& after) const;
		std::string undo_label() const;
		std::string redo_label() const;
		// Versions on disk, in the data folder: history/<hash of the folder of the presentation>/<date>_<kind>.json
		std::string versions_folder() const;
		void add_version(const char* kind);
		void version_tick();
		void restore_version(const std::string& file);
		double _version_due = 0.0;
		// Window of the history: steps and versions
		void history_window();
		// First start: language of the interface, Python found or not, reopening of the last presentation
		void welcome_window();
		void history_steps();
		void history_versions();
		bool _show_history = false;
		bool _scroll_steps = true;
		std::vector<std::string> _versions;			// files, newest first
		std::string _versions_folder;
		bool _versions_dirty = true;
		int _version_selected = -1;
		std::vector<Change> _version_changes;
		// Clipboard of slides and widgets, through the one of the system (other instances included)
		void copy_selection(bool cut);
		// For the other programs: a picture of the widget or of the slide, the text held by a widget (app_copy.cpp)
		struct LiveControls { int slide, widget; ImGuiWindow* window; };
		std::vector<LiveControls> _live_controls;	// the forms and the scripts drawn in this frame
		bool _copy_picture = false;					// asked for: done at the end of the frame, once everything is drawn
		std::string _test_picture;					// tests: the file written instead of the clipboard
		// What a live window drew in this frame, from its top left corner to `to`, `k` times as large, cut at `size`
		static void draw_live(ImDrawList* dl, const ImGuiWindow* window, const ImVec2& to, float k, const ImVec2& size);
		bool render_copy(int slide, int widget, std::vector<uint8_t>& rgba, int& width, int& height);
		void copy_picture();
		void copy_items();							// of the menus
		static bool has_content(const model::Widget& w);
		std::string content_of(const model::Widget& w);
		bool copy_content(const model::Widget& w);
		double _form_copied = -10.0;				// time of the last copy asked by a form, and its field
		const void* _form_copy_field = nullptr;
		void paste();
		bool clipboard_has_content() const;
		bool _changed = false;						// changed since the last record
		imgui_app::SecondWindow _presenter;
		double _talk_start = 0.0;					// glfwGetTime() when the timer of the presenter screen started
		bool _presenter_failed = false;				// the second window could not be created: not retried
		analysis::Checker _checker;
		ProseField _markdown_field, _notes_field, _slide_notes_field, _code_field, _script_field;
		// Notches counted for one while Shift is held (1 otherwise): the wheel and the +/- keys zoom faster, then back to normal
		float zoom_boost() const { return ImGui::GetIO().KeyShift ? (float)_prefs.zoom_boost : 1.0f; }
		bool text_editing() const;					// typing in a field: the shortcuts of the wheel and of the history are off

		Pending _pending = Pending::None;
		std::string _pending_folder;
		bool _show_unsaved = false;
		bool _show_preferences = false;
		bool _show_properties = false;
		bool _show_information = false;
		bool _open_about = false;
		// Media widgets (app_media.cpp): a player per widget, the one of the active step playing during the talk
		struct MediaEntry
		{
			std::string file;						// the player is replaced when the widget gets another file
			std::unique_ptr<media::Player> player;	// null when the file cannot be played
			std::string error;
			bool reported = false;					// error written to the log
			double used = 0.0;						// last time drawn or asked for
		};
		std::map<const model::MediaWidget*, MediaEntry> _media;
		const model::MediaWidget* _media_focus = nullptr;
		// Player of a widget; opened when `open`, else only one already there
		media::Player* media_player(const model::MediaWidget& m, bool open);
		view::MediaView media_view(const model::MediaWidget& m);
		void media_frame();
		void media_clear();
		// Plays or pauses a media widget; false for another widget
		bool media_toggle(const model::Widget& widget);
		void media_properties(model::MediaWidget& m);
		// Cameras (app_camera.cpp). One is open only while its widget is on the current slide and it was started, by its button, or by
		// itself during the talk with the preference. The talk and the creation mode each have their own state
		struct CameraEntry
		{
			std::unique_ptr<media::Camera> camera;
			ImTextureID texture = 0;				// its last picture
			int width = 0, height = 0;
			double used = 0.0;						// last time its widget was on the current slide
			std::string error;						// key of the language files
		};
		std::map<std::string, CameraEntry> _cameras;	// by name
		std::vector<uint8_t> _camera_pixels;
		std::vector<std::string> _camera_names;
		bool _camera_on = false;					// during the talk
		bool _camera_preview = false;				// in creation mode
		std::string camera_name(const model::CameraWidget& w) const { return w.device.empty() ? _prefs.camera : w.device; }
		view::CameraView camera_view(const model::CameraWidget& w);
		void camera_frame();						// opens, reads and closes the cameras
		void camera_clear();
		void camera_buttons();						// on and off, on the widgets themselves
		double _camera_mouse = 0.0;					// last move of the mouse
		// A click on a camera which is off starts it during the talk; false when the click has to do something else
		bool camera_click(int slide, int widget);
		void camera_properties(model::CameraWidget& w);
		// Asks for a video or sound file and copies it into the assets; empty if cancelled or failed
		std::string import_media();
		// Copies a SVG or DXF file (asked for when `source` is empty) into the assets and gives it to the widget, whose frame
		// takes its proportions; false if cancelled or failed
		bool import_drawing(model::DrawingWidget& widget, std::string source = "");
		// ---- Recorder (app_record.cpp) ----
		model::Recording _recording;				// of the presentation, saved beside it; not part of the undo history
		bool _recording_now = false;
		double _record_start = 0.0;
		double _recorded_mouse = -1.0, _recorded_view = -1.0;	// time of their last event
		bool _mouse_waits = false;					// moved since
		ImVec2 _mouse_at{ 0.0f, 0.0f };				// of the user, even when the playback moves another one
		bool _mouse_known = false;
		std::vector<int> _recorded_keys;			// down, with their press recorded
		view::View _last_view;						// the one recorded last
		bool _view_set = false;						// changed by a step, recorded as such
		ImGuiID _input_hook = 0, _drawn_hook = 0;
		void hook_inputs();
		void unhook_inputs();
		void filter_inputs();
		void add_event(model::RecordedEvent e);
		void start_recording();						// presents from the start
		void finish_recording();
		void record_step(int slide, int widget, bool whole = false);	// slide -1: the whole talk
		void record_view();
		void record_inputs();
		// The playback: the recorded events take the place of the mouse and of the keys, which drive it
		enum class PlayOrder { None, Toggle, Next, Previous, Stop };
		PlayOrder _play_order = PlayOrder::None;	// asked by the user, done at the next frame
		bool _playing = false, _play_paused = false;
		bool _play_call = false;					// the playback itself moves the view: nothing else does meanwhile
		double _play_time = 0.0, _play_clock = 0.0;	// in the recording, and the clock when it was computed
		double _play_moved = 0.0;					// last move of the mouse of the user
		size_t _play_next = 0;						// first event to come
		std::vector<ImU32> _play_ids;				// events put in the queue: ImGui may leave some there for the next frame
		ImU32 _record_id = 0;						// last event of the queue recorded
		std::vector<size_t> _play_moves;			// events due in this frame
		std::vector<int> _held_buttons, _held_keys;	// pressed by the playback
		bool _kept_scripts_used = false;
		void start_playback();
		void rewind_playback();
		void stop_playback();
		void pause_playback(bool paused);
		void release_inputs();
		void play_inputs();
		void play_event(const model::RecordedEvent& e, bool at_once);
		void playback();
		void seek_playback(double time);
		void play_step(int dir);
		int recorded_slide(int slide) const;		// where a slide of the recording is now
		void recorder_overlay();
		void recorder_window();
		bool _show_recorder = false;
		bool _rehearsing = false, _show_rehearsal = false;
		net::VoteServer _vote_server;
		int _vote_port = 0;							// the preference the server was started with
		bool _vote_failed = false;					// the port could not be opened: not tried again until the next start
		std::vector<ObjectCategory> _objects;		// loaded when the window first opens
		bool _show_objects = false;
		int _object_category = 0;
		std::string _object_filter;
		int _comment_slide = -1, _comment = -1;		// the comment open; -1 = none
		std::string _comment_draft;
		bool _comment_drag = false, _comment_window_placed = false, _editing_author = false, _show_comments_list = false;
		std::vector<double> _rehearse_times;		// seconds per slide of the rehearsal under way
		int _rehearse_slide = -1;					// slide shown at the last frame
		double _rehearse_since = 0.0, _rehearse_start = 0.0, _rehearse_total = 0.0;
		double _slide_shown_since = 0.0;			// glfwGetTime() when the current slide of the talk was reached
		// The narration: the microphone recorded with the talk, or while it plays again
		media::Microphone _microphone;
		std::vector<media::MicrophoneInfo> _microphones;
		bool _microphones_known = false;
		bool _recorder_seen = false;				// its window was drawn at the last frame
		std::string _voice_path;					// of the file being recorded
		bool _dubbing = false;						// the talk plays for the one who speaks
		std::unique_ptr<media::Player> _voice;
		bool _voice_failed = false;
		double _voice_moved = 0.0;					// when the player was last sent to another place
		void start_voice();
		void finish_voice();
		void start_dubbing();
		void play_voice();
		void microphone_choice();
		// ---- Export of the recording as a video (app_movie.cpp) ----
		struct Movie;
		std::shared_ptr<Movie> _movie;				// while a video is being written
		bool _open_movie = false;
		struct Bench;
		std::shared_ptr<Bench> _bench;				// while the speed of the drawing is measured
		void start_benchmark(int frames);
		void benchmark_frame();
		double play_now() const;					// clock of the playback: real time, or that of the video
		void export_movie(const std::string& path = "");	// asks for the file when none is given
		void movie_margins(float& left, float& top, float& right, float& bottom) const;	// fractions of the picture left free
		void finish_movie(bool cancelled);
		void cancel_movie();
		bool movie_ended();
		void movie_frame();
		void movie_overlay();
		void movie_picture();
		void movie_window();

		// Remote control (app_remote.cpp): requests of an assistant or of another program, one at a frame
		remote::Server _remote;
		double _remote_retry = 0.0;
		struct RemoteShot
		{
			bool wanted = false, asked = false;		// waits for the view to stop, then for the end of a frame
			int frames = 4;							// drawn before, so that what has just changed is seen
			double limit = 0.0;
			bool page = false;						// a step drawn off screen instead of the window, after `settle` frames
			int slide = -1, widget = -1, settle = 0;
			std::vector<uint8_t> pixels;
			int width = 0, height = 0;
		} _shot;
		std::string _shared_start;					// ui.shared as given from outside before any script runs, as JSON
		std::set<std::string> _unreviewed;			// codes of the scripts written from outside, until the user allows them
		void remote_frame();
		void remote_answer(const std::string& text, bool error, const std::string& image = "");
		bool remote_shot();
		void remote_capture();
		void remote_apply(const json::Value& root);
		std::string remote_tool(const std::string& tool, const json::Value& arguments);
		std::string remote_file(const json::Value& arguments);
		std::string remote_data(const json::Value& values, bool saved);
		std::vector<std::string> script_codes() const;
		void hold_unreviewed_scripts();
		size_t _step_edited = 0;
		double _step_seconds = -1.0;				// new duration of that step; negative = none
		// Reads a CSV file and proposes tables and charts (app_data.cpp)
		struct DataImport
		{
			std::string source, text;				// path of the file, its content
			data::Table table;
			std::string error;
			model::DataWidget draft;				// the widget as it will be
			std::vector<model::DataWidget> proposals;
			bool edited = false;					// the window changes the selected widget
			bool busy = false;						// a list or a field was in use in the last frame: Escape only leaves that
			int last_header = 1;					// to put back the titles where they were
			bool typed = false;						// the cells were changed here: `text` no longer holds them
			bool stale = false;						// the kinds of the columns are to be found again
			bool own_decimal = false;				// chosen by the user, not detected
			int focus_row = -1, focus_column = 0;	// cell that takes the keyboard in the next frame
		};
		std::unique_ptr<DataImport> _import;		// null while the window is closed
		bool _edit_data = false;					// asked for: opened at the end of the frame
		void open_import(std::string source = "");	// asks for the file when `source` is empty
		void edit_data();
		void read_import(bool fresh);
		bool start_import(std::string text, const std::string& source);
		void new_table();							// the window on a small table to fill in
		void paste_table();							// the window on the cells of the clipboard
		static bool is_table(const std::string& text);
		void data_menu();							// where the data come from: items of a menu
		void import_cells();
		void cells_changed(bool now);
		void import_columns();
		void import_window();
		void accept_import();
		ImVec2 import_size() const;
		std::string import_data_file(const std::string& source);
		// Takes the file again from where it came, or another one chosen by the user with `ask`
		void reload_data(model::DataWidget& d, bool ask);
		void data_properties(model::DataWidget& d);
		// Files dropped on the window
		void accept_drops();
		void drop_file(const std::string& path);
		void handle_drops();
		// Code of a SVG drawing, copied from a text: it becomes a file of the assets and a new drawing on the slide
		static bool is_svg(const std::string& text);
		void paste_svg(const std::string& code);
		// Replaces the selected drawing by one shape or text for each of its parts
		void split_drawing();
		// Is there a newer version? Asked in the background, never during a test script (app_tools.cpp)
	public:
		void keep_window() { _keep_window = true; }		// its place is remembered for the next start
		void ask_for_updates();
		void show_splash();								// at the start (app_splash.cpp)
	private:
		void splash_screen();
		float _splash = -1.0f;						// seconds since its start, negative: none
		bool _splash_held = false;					// stopped at a time by a test script
		update::Check _update;
		bool _updates_allowed = false;				// false while a test script runs
		std::string _new_version;					// a newer release, until the window is closed
		void update_tick();
		void new_version_window();
		// Windows of the live scripts, over their widgets
		void script_windows();
		// The same ones for a camera and a focused widget; `page`: for a page drawn off screen, they take no input and stay hidden
		void live_windows(const view::Camera& camera, int slide, int widget, bool talk, bool page);
		int _page_frame = -1;						// frame in which they were drawn for a page: not on the screen then
		// what is shown now; `talk`: as the audience sees it, the widgets with an appearance built up to the step
		// (`slide`, `widget`), slide -1 = all of them; `animate`: a widget that comes into view now plays its appearance
		void update_hidden(bool talk) { update_hidden(talk, _slide, _widget, true); }
		void update_hidden(bool talk, int slide, int widget, bool animate);
		int _page_built = INT_MAX;
		// the appearances of the talk, kept while a page is rendered in another state
		std::vector<std::pair<bool, double>> keep_appearances() const;
		void restore_appearances(const std::vector<std::pair<bool, double>>& kept);					// rendered pages: widgets built up to this one of the page's slide
		// Creation mode: the slide, or one of its widgets, is locked (the widgets of a locked slide are)
		bool is_locked(int slide, int widget = -1) const;
		std::vector<int> free_selection() const;	// the selection without its locked widgets
		bool refuse_locked(int slide);				// says so when the slide is locked
		// An eye and a padlock at the right end of a row of a list; true when one was clicked
		bool row_flags(bool& visible, bool& locked);
		void lock_rows(bool& visible, bool& locked);	// the same in a form
		void update_fields();						// values of the scripts shown by the texts, widgets shown under a condition
		void refresh_fields();						// the values read again now
		// Form widgets (app_form.cpp): the fields drawn in the window of the widget, a value written to ui.data, the panel
		void draw_form(const model::FormWidget& form);
		void form_set(const std::string& name, json::Value value, bool user);
		void form_properties(model::FormWidget& form);
		int _form_field = 0;						// field being edited
		model::Fields _fields;
		double _fields_time = -1.0;
		void script_requests();						// moves of the view and data of the scripts
		// Takes ui.data into the presentation
		void keep_script_data(bool now);
		std::string _play_data;						// values of the widgets during a playback, until a script runs
		bool _scripts_used = false;					// a control was used: the data that changes is the work of the user
		bool _used_in_creation = false;				// ... in creation mode: what is typed there is saved, or asked about
		// What the widgets change outside creation mode (forms, controls, votes) never asks whether to save
		bool _talk_changed = false;
		void mark_used();							// the presentation was changed by one of its widgets
		struct TalkState
		{
			std::string data;						// ui.data
			std::map<std::string, std::vector<int>> votes;	// by poll
		};
		std::map<std::string, TalkState> _talk_states;	// by file: found again when a link leads back to it
		std::string talk_key() const;				// the file, whatever the way its path was written
		void keep_talk_state();						// before a link opens another presentation
		void restore_talk_state();
		void leave_talk_state();					// before the presentation is closed: the votes stay in its versions
		bool _script_hover = false;					// last frame: the mouse over a script window but none of its controls
		// Scripts run only once allowed: a presentation opened has them disabled until its scripts are reviewed
		bool _scripts_allowed = true;
		bool _open_scripts_dialog = false;
		bool _close_scripts_dialog = false;			// answered by a test script
		// The scripts are the user's or known by their hash: a save records the hash of their new version
		bool _scripts_trusted = true;
		bool _trust_scripts_choice = false;			// check box of the dialog
		// SHA-256 of the code of every script, in their order
		std::string scripts_hash() const;
		void trust_scripts();
		void scripts_dialog();
		int script_count() const;
		// Risks of a code, cached by code
		const std::vector<pyscript::Finding>& script_findings(const std::string& code);
		std::map<std::string, std::vector<pyscript::Finding>> _findings;
		void findings_list(const std::vector<pyscript::Finding>& findings);
		// Test section of the properties of a script: risks, pause, recording read step by step
		void script_test(model::ScriptWidget& script, bool with_code = true);	// with_code: the lines around the step
		// Window of the code of the selected script, with its errors and its test (app_script_editor.cpp)
		void script_editor();
		void insert_script_file(std::string source);	// copies a file beside the presentation and writes its name at the caret; empty = asks for it
		void open_script_editor();
		bool _show_script_editor = false;
		WindowZoom _script_zoom;
		int _script_editor_focus = 0;				// frames for which the code asks for the keyboard
		const void* _step_key = nullptr;			// the script whose recording is read
		int _step = 0;
		// PDF export running: one page drawn per frame
		struct Export;
		std::shared_ptr<Export> _export;			// shared: the type is complete in app_export.cpp only
		// Asks where to write when `path` is empty; `slides_only`: a page per slide instead of a page per step
		void export_pdf(const std::string& path, bool slides_only);
		// One PNG image per step or slide, and one of the whole layout, in `folder` (asked when empty), `width` pixels wide
		// (0 = the preference)
		void export_png(const std::string& folder, bool slides_only, int width = 0);
		void queue_steps(bool slides_only);
		void export_step();
		view::Camera page_camera(int slide, int widget, int width, int height) const;
		// Draws the controls of the scripts and of the forms of a page, for render_page(); false when it has none
		bool page_windows(int slide, int widget, int width, int height);
		static constexpr int page_settle = 3;		// frames
		bool _page_tight = false;					// page_camera frames the selection alone, without margin
		// One step drawn off screen as the audience sees it, `rgba` rows from the top; false when the graphics API cannot
		// Its live controls are drawn by this frame: they need a few frames before to settle (charts, layout)
		bool render_page(int slide, int widget, int width, int height, std::vector<uint8_t>& rgba);
		bool _show_log = false;
		std::vector<std::string> _log_lines;
		ImGuiTextFilter _log_filter;
		double _log_checked = 0.0;					// ImGui time the file was looked at last
		long long _log_stamp = -1;					// write time of the file when it was read
		bool _log_scroll = false, _log_errors_only = false;
		bool _links_trusted = false;				// files and commands of this presentation run without asking, until another is opened
		bool _trust_choice = false;					// check box of the confirmation
		bool _open_confirm = false;
		ImGuiMdDocument* _doc = nullptr;			// the document in the reader
		std::string _doc_path, _doc_text;
		bool _doc_open = false, _doc_focus = false, _doc_widget = false;
		ProseField _doc_field;
		WindowZoom _doc_zoom;
		int _confirm_slide = -1, _confirm_widget = -1;					// the About box opens at the next frame
		bool _quit_confirmed = false;				// the user answered the unsaved changes popup of a quit

		std::string _status;
		bool _status_error = false;
		double _status_time = 0.0;
		std::string _shown_title;					// title last given to the window
	};
}

#endif
