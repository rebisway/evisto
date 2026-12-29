// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the panels of the texts, images, shapes and scripts ask of the application

#pragma once
#include "editor/panels/panel_host.h"
#include "imgui.h"
#include "model/widgets/content.h"
#include <string>
#include <vector>

namespace model
{
	class ScriptWidget;
}

namespace ui
{
	// What these panels ask of the application besides the other panels
	class ContentHost : public PanelHost
	{
	public:
		virtual bool picture_of(const model::ImageWidget& image, ImTextureID& id, ImVec2& size) = 0;	// the whole file, in pixels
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
}
