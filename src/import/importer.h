// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Import of the presentations of office suites (PowerPoint .pptx, LibreOffice Impress .odp). Each slide becomes a square
// slide holding the page of the source, as texts, images and shapes, with its notes. Everything the importer does not
// know is left out.

#pragma once
#ifndef _IMPORTER_H
#define _IMPORTER_H

#include "model/presentation.h"
#include "model/widgets/content.h"
#include <string>

namespace import
{
	// `out` must have its folder set: the images are copied into its assets. `scratch` is an empty folder for the files
	// taken out of the archive. On success the presentation is complete but not written.
	bool import_pptx(const std::string& file, const std::string& scratch, model::Presentation& out, std::string& error);
	bool import_odp(const std::string& file, const std::string& scratch, model::Presentation& out, std::string& error);

	// Puts what a reader found into slides: the page of the source (any unit) is fitted in the square of a slide
	class Builder
	{
	public:
		Builder(model::Presentation& presentation, double page_width, double page_height);

		// Starts a slide holding the page, painted with `background` (0xRRGGBBAA)
		model::Slide& add_slide(uint32_t background);
		model::Slide& slide() { return _p.slides.back(); }
		// Source units to slide units
		float length(double v) const { return (float)(v * _k); }
		model::Rect rect(double x, double y, double w, double h) const;

		void text(const model::Rect& frame, float angle, const std::string& markdown, float size, uint32_t color, model::TextWidget::Align align, const std::string& link);
		model::ShapeWidget& shape(model::ShapeWidget::Kind kind, const model::Rect& frame, float angle, uint32_t fill, uint32_t stroke, float stroke_width);
		// Copies the image into the assets; false when the format is not one Evisto reads
		bool image(const std::string& file, const model::Rect& frame, float angle, const model::Rect& crop);

	private:
		model::Presentation& _p;
		double _k = 1.0, _x = 0.0, _y = 0.0;
		float _page_w = 0.0f, _page_h = 0.0f;
	};

	// The shape for a preset geometry of Office Open XML ("roundRect", "star5"...); sides: of a polygon or a star; round: share of the
	// short side taken by the rounded corners
	model::ShapeWidget::Kind preset_shape(const std::string& preset, int& sides, float& round);
	// "RRGGBB" to 0xRRGGBBFF; `fallback` when the text is not a colour
	uint32_t parse_color(const std::string& hex, uint32_t fallback);
	// Lowercase extension with its dot
	std::string extension(const std::string& file);
	std::string read_file(const std::string& file);
}

#endif
