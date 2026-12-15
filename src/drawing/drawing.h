// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Vector drawings read from SVG and DXF files: coloured paths, whose fills are cut into triangles once for all, and texts.
// Coordinates: the units of the file, y down, the top left corner of the drawing at 0 0.

#pragma once
#ifndef _DRAWING_H
#define _DRAWING_H

#include <cstdint>
#include <string>
#include <vector>

namespace drawing
{
	struct Vec { double x = 0.0, y = 0.0; };

	// x' = a x + c y + e, y' = b x + d y + f
	struct Matrix
	{
		double a = 1.0, b = 0.0, c = 0.0, d = 1.0, e = 0.0, f = 0.0;
		Vec apply(const Vec& p) const { return { a * p.x + c * p.y + e, b * p.x + d * p.y + f }; }
		Matrix operator*(const Matrix& m) const;	// m is applied first
		double determinant() const { return a * d - b * c; }
		Matrix inverse() const;						// identity when there is none
		double scale() const;						// mean scale of the lengths
	};

	struct Contour
	{
		std::vector<Vec> points;
		bool closed = false;
	};

	struct Stop { double offset = 0.0; uint32_t color = 0; };

	struct Paint
	{
		enum class Kind { None, Solid, Linear, Radial };
		Kind kind = Kind::None;
		uint32_t color = 0;							// 0xRRGGBBAA; mean colour of a gradient
		std::vector<Stop> stops;					// sorted, at least one for a gradient
		Matrix to_unit;								// point -> x along a linear gradient, or the unit circle of a radial one
		uint32_t at(const Vec& p) const;
		void set_mean();							// `color` from the stops
	};

	struct Vertex { float x, y; uint32_t color; };

	struct Path
	{
		std::vector<Contour> contours;
		bool even_odd = false;
		Paint fill;
		uint32_t stroke = 0;						// alpha 0 = none
		double width = 0.0;							// 0 = thin line, whose width is chosen by the widget
		bool dashed = false;
		std::vector<Vertex> triangles;				// of the fill, by three
		Vec lo, hi;									// bounds of the contours
	};

	struct Label
	{
		std::string text;
		Vec position;								// on the base line
		double size = 0.0;							// of the font
		double angle = 0.0;							// degrees, clockwise
		int anchor = 0;								// 0 = starts at the position, 1 = centred on it, 2 = ends at it
		uint32_t color = 0;
	};

	struct Item
	{
		bool is_label = false;
		Path path;
		Label label;
	};

	struct Drawing
	{
		std::vector<Item> items;					// drawn in this order
		double width = 0.0, height = 0.0;
		bool technical = false;						// DXF: its white lines stand for "the colour opposed to the background"

		// Every colour is black or nearly: the drawing would not be seen on a dark slide
		bool is_black() const;
	};

	// Reads a .svg or .dxf file; on failure `error` says why
	bool load(const std::string& path, Drawing& drawing, std::string& error);

	// The fill of a path as simple polygons; `bridged` = it goes to its holes and back along the same segment
	struct Outline
	{
		std::vector<Vec> points;
		bool bridged = false;
	};
	std::vector<Outline> outlines(const Path& path);

	// ---- For the readers ----

	static constexpr size_t max_items = 200000, max_points = 3000000;

	bool read_svg(const std::string& text, Drawing& drawing, std::string& error);
	bool read_dxf(const std::string& text, Drawing& drawing, std::string& error);
	// Appends a cubic Bezier curve, without its first point, within `tolerance`
	void add_curve(std::vector<Vec>& points, const Vec& p0, const Vec& p1, const Vec& p2, const Vec& p3, double tolerance);
	// Triangles of the fill of a path, with its colours; `overlap` hides the seams between them
	void fill_triangles(Path& path, double overlap);
	// Text as UTF-8: a text in Windows-1252 is converted
	std::string to_utf8(const std::string& text);
}

#endif
