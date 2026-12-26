// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "import/importer.h"
#include "common/portable.h"
#include "common/logger.h"
#include "model/widgets/content.h"
#include "model/widgets/drawing.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace import
{
	uint32_t parse_color(const std::string& hex, uint32_t fallback)
	{
		std::string h = hex;
		if (!h.empty() && h[0] == '#')
			h.erase(0, 1);
		if (h.size() != 6 || h.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
			return fallback;
		return (uint32_t)std::stoul(h, nullptr, 16) << 8 | 0xFF;
	}

	std::string extension(const std::string& file)
	{
		const size_t dot = file.find_last_of('.');
		if (dot == std::string::npos || file.find_first_of("/\\", dot) != std::string::npos)
			return "";
		std::string e = file.substr(dot);
		std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return e;
	}

	std::string read_file(const std::string& file)
	{
		std::ifstream in(portable::utf8_path(file), std::ios::binary);
		std::stringstream ss;
		ss << in.rdbuf();
		return ss.str();
	}

	Builder::Builder(model::Presentation& presentation, double page_width, double page_height)
		: _p(presentation)
	{
		// the page is fitted in the square of a slide, centred
		const double side = _p.slide_diameter;
		_k = side / std::max(std::max(page_width, page_height), 1e-9);
		_x = (side - page_width * _k) * 0.5;
		_y = (side - page_height * _k) * 0.5;
		_page_w = (float)(page_width * _k), _page_h = (float)(page_height * _k);
		_p.slide_shape = model::SlideShape::Square;
	}

	model::Rect Builder::rect(double x, double y, double w, double h) const
	{
		return { (float)(_x + x * _k), (float)(_y + y * _k), (float)(w * _k), (float)(h * _k) };
	}

	model::Slide& Builder::add_slide(uint32_t background)
	{
		_p.slides.emplace_back();
		model::Slide& s = _p.slides.back();
		auto page = std::make_unique<model::ShapeWidget>();
		page->frame = { (float)_x, (float)_y, _page_w, _page_h };
		page->fill = background;
		page->stroke_width = 0.0f;
		page->focusable = false;
		page->locked = true;
		s.widgets.push_back(std::move(page));
		return s;
	}

	void Builder::text(const model::Rect& frame, float angle, const std::string& markdown, float size, uint32_t color, model::TextWidget::Align align, const std::string& link)
	{
		auto t = std::make_unique<model::TextWidget>();
		t->frame = frame, t->angle = angle;
		t->markdown = markdown;
		t->size = std::max(size, 4.0f);
		t->color = color;
		t->align = align;
		t->focusable = false;
		if (link.find("://") != std::string::npos)
			t->link = model::LinkKind::Url, t->target = link;
		slide().widgets.push_back(std::move(t));
	}

	model::ShapeWidget& Builder::shape(model::ShapeWidget::Kind kind, const model::Rect& frame, float angle, uint32_t fill, uint32_t stroke, float stroke_width)
	{
		auto s = std::make_unique<model::ShapeWidget>();
		model::ShapeWidget& ref = *s;
		s->set_kind(kind);
		s->frame = frame, s->angle = angle;
		s->fill = fill, s->stroke = stroke, s->stroke_width = stroke_width;
		s->focusable = false;
		slide().widgets.push_back(std::move(s));
		return ref;
	}

	bool Builder::image(const std::string& file, const model::Rect& frame, float angle, const model::Rect& crop)
	{
		const std::string ext = extension(file);
		const bool svg = ext == ".svg";
		if (!svg && ext != ".png" && ext != ".jpg" && ext != ".jpeg" && ext != ".gif" && ext != ".bmp" && ext != ".tga")
			return false;
		std::string error;
		const std::string relative = _p.import_asset(file, error);
		if (relative.empty())
			return Logger::warning(error), false;
		if (svg)
		{
			auto d = std::make_unique<model::DrawingWidget>();
			d->file = relative, d->frame = frame, d->angle = angle, d->focusable = false;
			slide().widgets.push_back(std::move(d));
			return true;
		}
		auto i = std::make_unique<model::ImageWidget>();
		i->file = relative, i->frame = frame, i->angle = angle, i->crop = crop, i->focusable = false;
		slide().widgets.push_back(std::move(i));
		return true;
	}
}
