// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Drawing widgets: import of a SVG or DXF file, and its separation into shapes and texts of their own

#include "app/app.h"
#include "editor/shape_edit.h"
#include "view/renderer.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "drawing/drawing.h"
#include "view/path.h"
#include "imgui_app_platform.h"
#include "model/widgets/content.h"
#include "model/widgets/drawing.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <iterator>

namespace platform = imgui_app::platform;

namespace ui
{
	static constexpr size_t max_pieces = 400;			// beyond, the slide could no longer be edited comfortably

	bool App::import_drawing(model::DrawingWidget& widget, std::string source)
	{
		// the file is copied into the folder of the presentation, which must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return false;
		}
		if (source.empty())
		{
			const std::string filter = std::string(TR("FILTER_DRAWING")) + '\0' + "*.svg;*.dxf" + '\0' + '\0';
			source = platform::open_file_dialog(filter.c_str());
			if (source.empty())
				return false;
		}
		// read before the copy: a file that cannot be drawn is not kept
		drawing::Drawing content;
		std::string error;
		if (!drawing::load(source, content, error))
		{
			Logger::error("Drawing " + source + ": " + error);
			status(i18n::fmt(TR("MSG_DRAWING_FAILED"), platform::file_name(source).c_str(), error.c_str()), true);
			return false;
		}
		const std::string relative = _presentation.import_asset(source, error);
		if (relative.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), source.c_str()), true);
			return false;
		}
		widget.file = relative;
		// black on a dark slide would not be seen
		widget.tint = content.is_black() ? 0xFFFFFFFF : 0;
		// the frame takes the proportions of the drawing, around the same centre
		const float d = _presentation.slide_diameter * 0.5f, ratio = (float)(content.height / content.width);
		model::Rect& f = widget.frame;
		const float cx = f.x + f.w * 0.5f, cy = f.y + f.h * 0.5f, least = d * 0.02f;
		f.w = ratio > 1.0f ? std::max(d / ratio, least) : d, f.h = ratio > 1.0f ? d : std::max(d * ratio, least);
		f.x = cx - f.w * 0.5f, f.y = cy - f.h * 0.5f;
		return true;
	}

	bool App::is_svg(const std::string& text)
	{
		// its element comes first, or after a declaration, a document type and comments
		const size_t start = text.find_first_not_of(" \t\r\n\xEF\xBB\xBF"), svg = text.find("<svg");
		return start != std::string::npos && svg != std::string::npos && (svg == start || text.compare(start, 2, "<?") == 0 || text.compare(start, 2, "<!") == 0);
	}

	// SVG code from the clipboard, saved as a file then added as a drawing
	void App::paste_svg(const std::string& code)
	{
		const std::string file = platform::combine(new_work_folder(), "drawing.svg");
		if (!platform::write_text(file, code))
		{
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), file.c_str()), true);
			return;
		}
		add_widget(model::WidgetType::Drawing, model::ShapeWidget::Kind::Rectangle, file);
	}

	void App::split_drawing()
	{
		model::Widget* selected = selected_widget();
		if (!selected || selected->type() != model::WidgetType::Drawing)
			return;
		const auto& w = static_cast<const model::DrawingWidget&>(*selected);
		const drawing::Drawing* d = w.file.empty() ? nullptr : _renderer->drawing(_presentation.path_of(w.file));
		if (!d)
			return;

		const double k = std::min(w.frame.w / d->width, w.frame.h / d->height);
		const ImVec2 center(w.frame.x + w.frame.w * 0.5f, w.frame.y + w.frame.h * 0.5f);
		auto local = [&](const drawing::Vec& p) { return ImVec2((float)((p.x - d->width * 0.5) * k), (float)((p.y - d->height * 0.5) * k)); };
		auto tinted = [&](uint32_t c) { return (w.tint & 0xFF) ? (w.tint & 0xFFFFFF00) | ((c & 0xFF) * (w.tint & 0xFF) / 255) : c; };

		std::vector<std::unique_ptr<model::Widget>> pieces;
		auto add_shape = [&](const std::vector<drawing::Vec>& points, bool closed, uint32_t fill, uint32_t stroke, float width, bool dashed) {
			std::vector<ImVec2> path;
			for (const drawing::Vec& p : points)
				path.push_back(local(p));
			path = view::simplified(path, 0.2f);
			if (path.size() < 2)
				return;
			auto shape = std::make_unique<model::ShapeWidget>();
			shape->kind = model::ShapeWidget::Kind::Freehand;
			shape->closed = closed;
			shape->fill = fill, shape->stroke = stroke, shape->stroke_width = width;
			shape->dash = dashed ? model::ShapeWidget::Dash::Dashed : model::ShapeWidget::Dash::Solid;
			shape->angle = w.angle;
			fit_points(*shape, center, path);
			pieces.push_back(std::move(shape));
		};
		if (w.background & 0xFF)
		{
			auto back = std::make_unique<model::ShapeWidget>();
			const float bw = (float)(d->width * k), bh = (float)(d->height * k);
			back->frame = { center.x - bw * 0.5f, center.y - bh * 0.5f, bw, bh };
			back->fill = w.background, back->stroke = 0, back->stroke_width = 0.0f, back->radius = 0.0f;
			back->angle = w.angle;
			pieces.push_back(std::move(back));
		}
		for (const drawing::Item& item : d->items)
		{
			if (pieces.size() > max_pieces)
				break;
			if (item.is_label)
			{
				const drawing::Label& l = item.label;
				auto text = std::make_unique<model::TextWidget>();
				for (char c : l.text)
				{
					if (c == '*' || c == '_' || c == '#' || c == '`' || c == '[' || c == '\\')
						text->markdown += '\\';						// no Markdown in a drawing
					text->markdown += c;
				}
				text->size = std::max((float)(l.size * k), 1.0f);
				text->color = tinted(l.color);
				text->angle = std::remainder(w.angle + (float)l.angle, 360.0f);
				const float width = _window.font("text")->CalcTextSizeA(text->size, FLT_MAX, 0.0f, l.text.c_str()).x * 1.03f, height = text->size * 1.3f;
				// centre of the text, from its place on the base line
				const ImVec2 at = view::turned(local(l.position), w.angle);
				const ImVec2 shift = view::turned(ImVec2(width * 0.5f * (1 - l.anchor), height * 0.5f - text->size * 0.95f), text->angle);
				text->frame = { center.x + at.x + shift.x - width * 0.5f, center.y + at.y + shift.y - height * 0.5f, width, height };
				pieces.push_back(std::move(text));
				continue;
			}
			const drawing::Path& p = item.path;
			const uint32_t fill = tinted(p.fill.color), stroke = tinted(p.stroke);
			const float width = p.width > 0.0 ? (float)(p.width * k) : w.line_width;
			const bool filled = p.fill.kind != drawing::Paint::Kind::None && (fill & 0xFF), stroked = (stroke & 0xFF) != 0;
			if (p.contours.size() == 1 && (p.contours[0].closed || !filled))
			{
				add_shape(p.contours[0].points, p.contours[0].closed, filled ? fill : 0, stroked ? stroke : 0, stroked ? width : 0.0f, p.dashed);
				continue;
			}
			if (filled)
				for (const drawing::Outline& o : drawing::outlines(p))
					add_shape(o.points, true, fill, fill, o.bridged ? 1.0f : 0.0f, false);	// the stroke closes the bridges to the holes
			if (stroked)
				for (const drawing::Contour& c : p.contours)
					add_shape(c.points, c.closed, 0, stroke, width, p.dashed);
		}
		if (pieces.size() > max_pieces)
		{
			status(i18n::fmt(TR("MSG_SPLIT_TOO_MANY"), (int)max_pieces), true);
			return;
		}
		if (pieces.empty())
			return;
		// not steps of the talk: the arrows would go through each of them
		for (auto& piece : pieces)
			piece->focusable = false;
		const int count = (int)pieces.size();
		auto& widgets = _presentation.slides[_slide].widgets;
		widgets.erase(widgets.begin() + _widget);
		widgets.insert(widgets.begin() + _widget, std::make_move_iterator(pieces.begin()), std::make_move_iterator(pieces.end()));
		_widget = -1;
		touch();
		status(i18n::fmt(TR("MSG_SPLIT_DONE"), count));
	}
}
