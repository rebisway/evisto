// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Text, image, source code and shape

#pragma once
#include "model/widget.h"

namespace model
{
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
			// technical symbols: lines only, the terminals on the left and on the right
			Resistor, Capacitor, Inductor, Diode, Ground, Source, Switch, Valve, Pump, Tank,
			Arc, Sector, Ring, CurvedArrow, CircularArrow, ElbowArrow, UTurnArrow, TArrow, FourWayArrow, YArrow, ThreeWayArrow,
			Freehand,						// from here: drawn on the slide, not picked
			Connector
		};
		WidgetType type() const override { return WidgetType::Shape; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ShapeWidget>(*this); }
		static const char* kind_name(Kind k);
		// Has an inside to fill
		bool is_closed() const { return kind == Kind::Freehand ? closed : kind != Kind::Connector && kind != Kind::Line && kind != Kind::Arrow && kind != Kind::DoubleArrow && kind != Kind::Brace && kind != Kind::Arc && !(kind >= Kind::Resistor && kind <= Kind::Tank); }
		bool is_arc_arrow() const { return kind == Kind::CurvedArrow || kind == Kind::CircularArrow; }
		bool is_bend_arrow() const { return kind == Kind::ElbowArrow || kind == Kind::UTurnArrow; }
		bool is_branch_arrow() const { return kind == Kind::TArrow || kind == Kind::FourWayArrow || kind == Kind::YArrow || kind == Kind::ThreeWayArrow; }
		bool has_arrow_thickness() const { return is_arc_arrow() || is_bend_arrow() || is_branch_arrow(); }
		bool has_arc_angles() const { return kind == Kind::Arc || kind == Kind::Sector || kind == Kind::Ring || is_arc_arrow(); }
		float min_arc_sweep() const { return is_arc_arrow() ? 15.0f : 1.0f; }
		float max_arc_sweep() const { return is_arc_arrow() ? 350.0f : 360.0f; }
		static constexpr float min_arrow_thickness = 5.0f;
		float max_arrow_thickness() const { return is_arc_arrow() ? 60.0f : 35.0f; }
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
		float arc_start = 0.0f;						// degrees clockwise from the right
		float arc_sweep = 360.0f;					// degrees clockwise
		float ring_thickness = 30.0f;				// percent of the outer radii
		float arrow_thickness = 22.0f;			// percent of the outer radii (arc) or the shorter frame side (other arrows)
		float bend_radius = 40.0f;				// percent of the available inner bend radius
		float arrowhead_size = 50.0f;			// percent of the adjustable head size range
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

}
