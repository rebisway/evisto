// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the text, image, shape and script widgets

#pragma once
#include "editor/panels/panel_host.h"
#include "editor/prose_field.h"
#include <vector>

namespace ui
{
	// What these panels ask of the application besides the other panels
	class ContentHost : public PanelHost
	{
	public:
		virtual std::string import_image() = 0;				// copied into the presentation, or empty
		virtual void style_rows(model::TextWidget& text) = 0;
		virtual int pdf_pages(const std::string& file) = 0;
		virtual bool set_pdf_page(model::ImageWidget& image, int page) = 0;
		// Editing of the shapes
		virtual bool pick_shape(model::ShapeWidget::Kind& picked) = 0;
		virtual bool convertible(const model::ShapeWidget& shape) = 0;
		virtual void convert_to_points(model::ShapeWidget& shape) = 0;
		virtual model::ShapeWidget* edited_points() = 0;
		virtual void edit_points(bool on) = 0;
		virtual std::vector<ImVec2> points_of(const model::ShapeWidget& shape) = 0;
		virtual void refit(model::ShapeWidget& shape, const ImVec2& center, const std::vector<ImVec2>& points) = 0;
		virtual void grow_shape(model::ShapeWidget& shape, float by) = 0;
		virtual float& grow_by() = 0;
		// Scripts
		virtual void open_script_editor() = 0;
		virtual void script_test(model::ScriptWidget& script, bool with_code = true) = 0;
	};

	std::string shape_key(model::ShapeWidget::Kind kind);	// of its name in the language files

	class ContentPanel
	{
	public:
		ContentPanel(ContentHost& host, ProseField& markdown, ProseField& code, analysis::Checker& checker)
			: _host(host), _markdown(markdown), _code(code), _checker(checker) {}
		void text(model::TextWidget& t);
		void image(model::ImageWidget& img);
		void shape(model::ShapeWidget& s);
		void script(model::ScriptWidget& sc);

	private:
		ContentHost& _host;
		ProseField& _markdown;
		ProseField& _code;
		analysis::Checker& _checker;
	};
}
