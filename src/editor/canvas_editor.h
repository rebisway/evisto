// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode on the view: the widgets and the slides moved, resized and turned with the mouse, the tools which draw shapes,
// connectors and links between slides, and the points of the free shapes

#pragma once
#include "editor/edit_part.h"
#include "editor/editor_types.h"
#include "imgui.h"
#include "model/widgets/content.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace model { struct Slide; }
namespace view { enum class Boolean; }

namespace ui
{
	class Wires;

	class CanvasEditor : private EditPart
	{
	public:
		using EditPart::Context;
		// Tools which draw a free shape on a slide: a drag of the pen, or a click for each point
		enum class Tool { None, Pen, Polygon, Curve, Connector, Join };
		// What only the canvas asks of the application
		struct Actions
		{
			std::function<void()> delete_selection;
			std::function<void()> overview;			// the whole talk in sight
			std::function<void(const std::string&)> name_step;	// of the history, for the change under way
			std::function<bool()> other_input;		// of what is drawn above the widgets; true when it took the mouse
		};
		static constexpr float min_widget_size = 10.0f;	// slide units

		CanvasEditor(const Context& context, Wires& wires, Actions actions);
		// Left drag in creation mode (Ctrl+Shift+left drag elsewhere): moves the widget under the mouse, or resizes the
		// selected one by its edges. Returns true when it took the mouse this frame
		bool input();
		void draw(ImDrawList* dl);					// the selection, its handles, the guides, the tools and the wires
		bool grabbing() const { return _grab != 0; }
		void release() { _grab = _pending_grab = 0; }	// the widgets have been replaced
		void toggle_script_grab() { _script_grab = !_script_grab; }	// tests: every drag acts as a Ctrl+Shift drag

		Tool tool() const { return _tool; }
		void set_tool(Tool tool);
		uint32_t pen_color = 0xFFC84AFF;
		float pen_width = 10.0f;					// slide units

		// Edition of the points of the selected free shape, in place of its frame
		model::ShapeWidget* edited_points();		// null when none
		void edit_points(bool on);
		void toggle_points() { edit_points(!_edit_points); }
		void convert_to_points(model::ShapeWidget& shape);

		// ---- Operations on shapes, connectors (canvas_shapes.cpp) ----
		std::vector<int> selected_shapes() const;	// the closed ones of the selection
		// The selected shapes become one, in place of the lowest
		void combine_selection(view::Boolean operation);
		void grow_shape(model::ShapeWidget& shape, float by);	// shrinks when negative
		float grow_by = 20.0f;
		void connect_selection();					// each selected widget to the next one

		// ---- Links between slides (canvas_joins.cpp) ----
		void start_join();							// the tool waits for a click on the other slide
		void join_slides(int from, int to);
		bool select_join(const ImVec2& screen);		// click on the line of a link: shows its properties
		bool join_rows(model::Slide& slide);		// the links of a slide, in a form

	private:
		// What follows the mouse: bits of the edges, all four = a move
		enum Grab
		{
			Left = 1, Right = 2, Top = 4, Bottom = 8, Move = 15,
			SlideMove = 16,							// free layout: a drag on a slide outside its widgets
			Rotate = 32,							// the knob above the selection
			PointGrab = 64,							// a point of the edited shape
			Marquee = 128,							// Shift+drag from an empty place: a box that selects the widgets inside
			EndGrab = 256,							// an end of a connector
			SlideResize = 512
		};
		// Moves with their guides (canvas_snap.cpp)
		std::vector<EditorBox> snap_targets() const;
		// Shift which puts the nearest of some edges on a line of the other widgets or of the slide; 0 when none is close
		float snap(int axis, const float* edges, int count) const;
		void add_guides(int axis, const float* edges, int count, const EditorBox& moved);
		void draw_guides(ImDrawList* dl) const;
		void begin_widget_grab();
		void move_grabbed(float dx, float dy);
		void end_marquee();
		// The guide of the slide under the mouse is dragged; let go outside the slide, it goes
		bool guide_input();
		ImVec2 knob_position(const model::Widget& widget) const;	// screen
		// Several widgets resized and turned together (canvas_group.cpp)
		// Box around the selected widgets that are not locked; false when there is nothing to resize
		bool group_box(EditorBox& box) const;
		// Its corners on screen, from the top left one, clockwise, and its rotation knob
		bool group_corners(ImVec2 out[4], ImVec2& knob) const;
		int group_handle(const ImVec2& screen) const;	// edges or Rotate, 0 = none
		void begin_group_grab();
		void drag_group(const ImVec2& mouse);
		void draw_group(ImDrawList* dl, unsigned int color) const;
		// Tools and points (canvas_path.cpp)
		bool tool_input();							// true when a tool took the mouse
		bool pen_input();
		bool path_input();
		bool closes_path(const ImVec2& screen) const;	// a click there would close the path being drawn
		void finish_stroke(bool smooth, bool closed);	// a free shape widget on its slide
		void draw_stroke(ImDrawList* dl) const;
		// Where the points, and the places that would take a new one between two of them, are on the screen
		void point_handles(const model::ShapeWidget& shape, std::vector<ImVec2>& points, std::vector<ImVec2>& middles) const;
		bool points_input();
		void draw_points(ImDrawList* dl);
		// Connectors
		int widget_id(int slide, int widget);		// number naming a widget, given when it has none
		model::ShapeWidget::End end_at(int slide, const ImVec2& world);
		bool connector_input();						// a press starts a connector
		void drag_end();
		int end_handle(const model::ShapeWidget& connector, const ImVec2& screen) const;	// 0, 1, or -1
		void draw_connector(ImDrawList* dl, const model::ShapeWidget& connector) const;
		void draw_targets(ImDrawList* dl) const;	// where the widget under the mouse can be attached
		bool join_input();
		void draw_join_tool(ImDrawList* dl) const;

		Wires& _wires;
		Actions _actions;
		Tool _tool = Tool::None;
		int _grab = 0;
		// button pressed on a widget, which is grabbed once the mouse moves past the drag threshold
		int _pending_grab = 0, _pending_slide = -1, _pending_widget = -1;
		// at the time of the press
		float _grab_slide_scale = 1.0f;
		ImVec2 _grab_slide{ 0.0f, 0.0f };			// centre of the slide
		ImVec2 _grab_mouse{ 0.0f, 0.0f };
		model::Rect _grab_frame;
		float _grab_angle = 0.0f;					// degrees
		bool _script_grab = false;
		int _guide_axis = -1, _guide_index = -1;	// of the guide held; -1: none
		std::vector<ImVec2> _stroke;				// world points of the stroke being drawn
		int _stroke_slide = -1;
		bool _edit_points = false;
		int _points_slide = -1, _points_widget = -1;	// the shape edited: another selection ends the edition
		int _point = -1;							// selected point
		ImVec2 _point_offset{ 0.0f, 0.0f };			// from the mouse to the grabbed point, in the axes of the shape
		int _connector_end = 0;						// end that follows the mouse
		bool _connector_new = false;
		int _join_from = -1;
		int _join = -1, _join_slide = -1;			// the link unfolded in the properties, and its slide
	};
}
