// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Place of the slides in the world, in world units (y goes down), computed from the layout of the presentation: a wheel
// centred on (0, 0) with slide 1 at the top and the next ones clockwise, an S path, a line, a grid, or the positions given
// by the author. Also the link drawn between consecutive slides and the place of the title.

#pragma once
#ifndef _LAYOUT_H
#define _LAYOUT_H

#include "imgui.h"
#include "model/presentation.h"
#include "view/camera.h"
#include <vector>

namespace view
{
	// Piece of the link between two slides: a segment from a to b, or an arc of centre c and radius r from angle a0 to a1
	// (radians, screen orientation: clockwise when y goes down)
	struct LinkPiece
	{
		bool arc = false;
		ImVec2 a{ 0.0f, 0.0f }, b{ 0.0f, 0.0f };
		ImVec2 c{ 0.0f, 0.0f };
		float r = 0.0f, a0 = 0.0f, a1 = 0.0f;
	};

	// A link chosen by the user: links[index] of the slide `from`
	struct Join
	{
		int from = 0, to = 0, index = 0;
		float bend = 0.0f;
	};

	struct Layout
	{
		model::LayoutKind kind = model::LayoutKind::Wheel;
		model::SlideShape shape = model::SlideShape::Disc;
		float radius = 0.0f;						// wheel: from the centre of the wheel to the centre of a slide
		float diameter = 0.0f;						// of a slide
		// Width and height of each slide; a freely placed one may differ from the diameter
		std::vector<ImVec2> sizes;
		ImVec2 size(int i) const { return i >= 0 && i < (int)sizes.size() ? sizes[i] : ImVec2(diameter, diameter); }
		// A slide of its own size is a rectangle where the others are discs
		model::SlideShape shape_of(int i) const
		{
			const ImVec2 s = size(i);
			return shape == model::SlideShape::Disc && (s.x != diameter || s.y != diameter) ? model::SlideShape::Square : shape;
		}
		std::vector<ImVec2> centers;				// centre of each slide
		// Angle (radians, clockwise) and scale of each slide. Everything else here (slide_min, widget_min, widget_corners...) is
		// given in the world as the slide sees it: upright, at its normal size, around the same centre. seen_from() is the
		// camera to draw it with, to_slide() brings a point of the world into it.
		std::vector<float> turns, scales;
		float largest = 1.0f;						// of the scales
		ImVec2 to_slide(int i, const ImVec2& world) const;
		Camera seen_from(int i, const Camera& cam) const;
		View real_view(int i, const View& view) const;	// back: the view of the world for a view found as the slide sees it
		// Side of the upright square that holds a slide, in diameters
		float room(int i) const;
		ImVec2 bounds_min{ 0.0f, 0.0f }, bounds_max{ 0.0f, 0.0f };	// slides and title
		// title: centre, width available and largest text size
		ImVec2 title_center{ 0.0f, 0.0f };
		float title_room = 0.0f, title_size = 0.0f;
		// link between consecutive slides, already cut at the edge of the slides when they hide it
		std::vector<LinkPiece> links;
		std::vector<Join> joins;
		// Line of a join in the world, from the edge of a slide to the edge of the other; empty when they overlap. With `apart`
		// it is cut where it passes over other slides, otherwise it is in one piece.
		std::vector<std::vector<ImVec2>> join_path(const Join& join, bool apart) const;
		int join_at(const ImVec2& world, float reach) const;	// index of the join that passes within `reach` of a point; -1 if none
		bool covers(int slide, const ImVec2& world, float margin = 0.0f) const;
		std::vector<char> hidden;					// by slide: not shown, so not under the mouse
		std::vector<float> shown;					// opening: size and opacity of each slide (0..1); empty = all whole
		bool crossing = false;						// opening: slides pass over each other
		float links_shown = 1.0f;					// opening: opacity of the links
		bool links_over_slides = false;				// discs: drawn after the slides, over the corners which mask the widgets

		static Layout compute(const model::Presentation& p);

		// Rectangle around a slide: the frame of reference of its widgets
		ImVec2 slide_min(int i) const { return ImVec2(centers[i].x - size(i).x * 0.5f, centers[i].y - size(i).y * 0.5f); }
		ImVec2 slide_max(int i) const { return ImVec2(centers[i].x + size(i).x * 0.5f, centers[i].y + size(i).y * 0.5f); }
		// World rectangle of a widget frame
		ImVec2 widget_min(int slide, const model::Rect& r) const { const ImVec2 o = slide_min(slide); return ImVec2(o.x + r.x, o.y + r.y); }
		ImVec2 widget_max(int slide, const model::Rect& r) const { const ImVec2 o = slide_min(slide); return ImVec2(o.x + r.x + r.w, o.y + r.y + r.h); }
		// Centre of a widget frame, and its corners turned by the angle of the widget (top left, top right, bottom right,
		// bottom left), in world units
		ImVec2 widget_center(int slide, const model::Rect& r) const { const ImVec2 o = slide_min(slide); return ImVec2(o.x + r.x + r.w * 0.5f, o.y + r.y + r.h * 0.5f); }
		void widget_corners(int slide, const model::Widget& w, ImVec2 out[4]) const { const auto place = w.place(); widget_corners(slide, place.frame, place.angle, out); }
		void widget_corners(int slide, const model::Rect& frame, float degrees, ImVec2 out[4]) const;
		// Slide holding a world point (its disc, or its square for the other shapes), the last one first; -1 if none
		int slide_at(const ImVec2& world) const;
		// Widget of a slide whose frame holds a world point, the last drawn (the top one) first; -1 if none
		int widget_at(const model::Presentation& p, int slide, const ImVec2& world, bool connectors = true) const;
	};
}

#endif
