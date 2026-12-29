// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/inline_editor.h"
#include "analysis/checker.h"
#include "app/camera_controller.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include "settings/preferences.h"
#include "view/fonts.h"
#include <algorithm>
#include <utility>

namespace ui
{
	static constexpr float min_edit_pixels = 10.0f;		// a text smaller than that on screen is framed before its edition

	InlineEditor::InlineEditor(const Context& context, std::function<void()> frame_widget)
		: EditPart(context), _frame_widget(std::move(frame_widget))
	{
	}

	std::string* InlineEditor::text_of(model::Widget& w, float* size)
	{
		switch (w.type())
		{
		case model::WidgetType::Text:
		{
			auto& t = static_cast<model::TextWidget&>(w);
			if (size)
				*size = t.size;
			return &t.markdown;
		}
		case model::WidgetType::Code:
		{
			auto& c = static_cast<model::CodeWidget&>(w);
			if (size)
				*size = c.size;
			return &c.code;
		}
		case model::WidgetType::Shape:
		{
			auto& s = static_cast<model::ShapeWidget&>(w);
			if (size)
				*size = s.text_size;
			return s.is_closed() ? &s.text : nullptr;
		}
		default:
			return nullptr;
		}
	}

	bool InlineEditor::open()
	{
		model::Widget* widget = selected_widget();
		float size = 0.0f;
		if (!widget || !text_of(*widget, &size))
			return false;
		if (size * slide_camera(_slide).scale() < min_edit_pixels)
			_frame_widget();
		_open = true;
		_focus = 2;
		_frame = ImGui::GetFrameCount();
		_open_slide = _slide, _open_widget = _widget;
		return true;
	}

	void InlineEditor::draw(ImFont* text_font, ImFont* mono_font, view::FontCache& fonts, analysis::Checker& checker)
	{
		if (!_open || _frame == ImGui::GetFrameCount())
			return;
		model::Widget* widget = selected_widget();
		float size = 0.0f;
		std::string* text = widget ? text_of(*widget, &size) : nullptr;
		if (!text || !_editing || _slide != _open_slide || _widget != _open_widget)
		{
			_open = false;
			return;
		}
		// over the widget, upright, inside the view and never too small to type in
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 c = cam.to_screen(_layout.widget_center(_slide, widget->frame)), vp = _camera.viewport_pos(), vs = _camera.viewport_size();
		const float scale = cam.scale(), px = std::clamp(size * scale, min_edit_pixels, 160.0f);
		const float ww = std::max(widget->frame.w * scale, px * 8.0f), wh = std::max(widget->frame.h * scale, px * 2.2f);
		const ImVec2 a(std::max(c.x - ww * 0.5f, vp.x), std::max(c.y - wh * 0.5f, vp.y));
		const ImVec2 b(std::min(c.x + ww * 0.5f, vp.x + vs.x), std::min(c.y + wh * 0.5f, vp.y + vs.y));
		if (b.x - a.x < 20.0f || b.y - a.y < 20.0f)
		{
			// out of the view; while the camera flies to the widget, it comes
			if (!_camera.animating())
				_open = false;
			return;
		}
		auto rgba = [](uint32_t v) { return IM_COL32(v >> 24 & 0xFF, v >> 16 & 0xFF, v >> 8 & 0xFF, 255); };
		ImFont* font = text_font;
		ImU32 back = rgba(_presentation.slide_shape == model::SlideShape::None ? _prefs.background : _presentation.slide_color);
		ImU32 fore = ImGui::GetColorU32(ImGuiCol_Text);
		const bool light = _prefs.light();
		if (widget->type() == model::WidgetType::Text)
		{
			const auto& t = static_cast<model::TextWidget&>(*widget);
			font = fonts.get(t.font, _presentation, font);
			fore = rgba(t.color);
		}
		else if (widget->type() == model::WidgetType::Shape)
			fore = rgba(static_cast<model::ShapeWidget&>(*widget).text_color);
		else
			font = mono_font, back = IM_COL32(20, 22, 28, 255), fore = IM_COL32(225, 228, 235, 255);
		if (light)													// the renderer swaps the greys: the colours of the fields are as readable
			back = IM_COL32(246, 247, 250, 255), fore = IM_COL32(35, 38, 46, 255);

		ImGui::SetNextWindowPos(a);
		ImGui::SetNextWindowSize(ImVec2(b.x - a.x, b.y - a.y));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, back);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, back);
		ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(90, 160, 255, 255));
		ImGui::Begin("##inline", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);
		_field.menu_size = ImGui::GetStyle().FontSizeBase;
		ImGui::PushFont(font, px);
		ImGui::PushStyleColor(ImGuiCol_Text, fore);
		if (_focus > 0)
			_focus--, ImGui::SetNextWindowFocus();
		const bool code = widget->type() == model::WidgetType::Code;
		_field.set_language(code ? static_cast<model::CodeWidget&>(*widget).language : "");
		if (_field.edit("##inline_text", *text, ImVec2(b.x - a.x, b.y - a.y), code ? nullptr : &checker, widget->type() == model::WidgetType::Text))
			touch();
		ImGui::PopStyleColor();
		ImGui::PopFont();
		ImGui::End();
		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar(3);

		// Escape or a click elsewhere ends the edition; the menu of a misspelled word belongs to it
		const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
		const bool outside = (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right))
			&& !ImGui::IsMouseHoveringRect(a, b, false);
		if (!popup && !_focus && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || outside))
		{
			_open = false;
			ImGui::SetWindowFocus(nullptr);
		}
	}
}
