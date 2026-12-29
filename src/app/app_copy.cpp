// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Copies for the other programs: a slide or a widget as a picture, and what a widget holds (text, code, table, answers of a
// form) as text.

#include "app/app.h"
#include "imgui_app_render.h"
#include "model/recording.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "app/recording_manager.h"
#include "app/export_manager.h"
#include "app/presentation_player.h"
#include "app/runtime/channel_manager.h"
#include "data/table.h"
#include "common/clipboard.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_internal.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#include "model/widgets/content.h"
#include "model/widgets/form.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cmath>

namespace platform = imgui_app::platform;

namespace ui
{
	// What the window of a live widget and its inner windows drew in this frame
	static void collect(const ImGuiWindow* window, std::vector<ImDrawList*>& lists)
	{
		lists.push_back(window->DrawList);
		for (const ImGuiWindow* child : window->DC.ChildWindows)
			if (child->Active && !child->Hidden)
				collect(child, lists);
	}

	void App::draw_live(ImDrawList* dl, const ImGuiWindow* window, const ImVec2& to, float k, const ImVec2& size)
	{
		const ImVec2 from = window->Pos;
		auto moved = [&](float x, float y) { return ImVec2(to.x + (x - from.x) * k, to.y + (y - from.y) * k); };
		std::vector<ImDrawList*> lists;
		collect(window, lists);
		for (const ImDrawList* list : lists)
			for (const ImDrawCmd& cmd : list->CmdBuffer)
			{
				if (cmd.UserCallback || cmd.ElemCount == 0)
					continue;
				const ImVec2 lo = moved(cmd.ClipRect.x, cmd.ClipRect.y), hi = moved(cmd.ClipRect.z, cmd.ClipRect.w);
				dl->PushClipRect(ImVec2(std::max(lo.x, 0.0f), std::max(lo.y, 0.0f)), ImVec2(std::min(hi.x, size.x), std::min(hi.y, size.y)));
				dl->PushTexture(cmd.TexRef);
				dl->PrimReserve((int)cmd.ElemCount, (int)cmd.ElemCount);
				for (unsigned int i = 0; i < cmd.ElemCount; i++)
				{
					const ImDrawVert& v = list->VtxBuffer[cmd.VtxOffset + list->IdxBuffer[cmd.IdxOffset + i]];
					dl->PrimVtx(moved(v.pos.x, v.pos.y), v.uv, v.col);
				}
				dl->PopTexture();
				dl->PopClipRect();
			}
	}

	// The slide, or one of its widgets, alone and upright. The controls of the forms and of the scripts, which are live windows,
	// are the ones on the screen: the picture then has the size they have there, for their text to stay sharp
	bool App::render_copy(int slide, int widget, std::vector<uint8_t>& rgba, int& width, int& height)
	{
		const model::Slide& s = _presentation.slides[slide];
		const float diameter = _layout.diameter;
		const model::Rect area = widget >= 0 ? s.widgets[widget]->place().frame : model::Rect{ 0.0f, 0.0f, _layout.size(slide).x, _layout.size(slide).y };
		const float angle = widget >= 0 ? s.widgets[widget]->place().angle : 0.0f;

		std::vector<const LiveControls*> live;
		float density = (float)_prefs.png_width / diameter;
		for (const LiveControls& c : _live_controls)
			if (c.slide == slide && (widget < 0 || c.widget == widget))
			{
				live.push_back(&c);
				density = std::min(density, c.window->Size.x / s.widgets[c.widget]->frame.w);
			}
		const float longest = 7680.0f;
		density = std::min(density, longest / std::max(area.w, area.h));
		width = std::max((int)std::lround(area.w * density), 1), height = std::max((int)std::lround(area.h * density), 1);

		view::Camera cam;
		cam.set_viewport(ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
		const view::View seen{ _layout.widget_center(slide, area), density, -angle * 3.14159265f / 180.0f };
		cam.set(_layout.real_view(slide, seen));
		// the other slides, the title and the links stay out of it
		view::Layout alone = _layout;
		alone.shown.assign(alone.centers.size(), 0.0f);
		alone.shown[slide] = 1.0f;
		alone.links.clear();
		alone.joins.clear();
		alone.title_size = alone.title_room = 0.0f;

		const std::unique_ptr<imgui_app::render::Target> target = imgui_app::render::create_target(width, height);
		if (!target || !target->valid())
			return false;
		draw_offscreen(*target, width, height, [&](ImDrawList* dl) {
			const ImVec2 size((float)width, (float)height);
			dl->AddRectFilled(ImVec2(0.0f, 0.0f), size, ImGui::ColorConvertFloat4ToU32(ImVec4((_prefs.background >> 24) / 255.0f,
				(_prefs.background >> 16 & 0xFF) / 255.0f, (_prefs.background >> 8 & 0xFF) / 255.0f, 1.0f)));
			_renderer->draw_background(dl, _presentation, _textures, ImVec2(0.0f, 0.0f), size);
			const view::Renderer::FocusState focus = _renderer->focus_state();
			_renderer->show_focus(-1, -1, false);
			_renderer->draw(dl, cam, alone, _presentation, _textures, _prefs.background, false);
			_renderer->restore_focus(focus);

			const view::Camera flat = _layout.seen_from(slide, cam);
			for (const LiveControls* c : live)
			{
				// from the window on the screen to the place of the widget in the picture
				const model::Widget& w = *s.widgets[c->widget];
				const ImVec2 at = flat.to_screen(_layout.widget_center(slide, w.frame));
				const float k = w.frame.w * density / c->window->Size.x;
				const ImVec2 to(at.x - w.frame.w * density * 0.5f, at.y - w.frame.h * density * 0.5f);
				draw_live(dl, c->window, to, k, size);
			}
		});
		if (!target->read(rgba))
			return false;
		for (size_t i = 3; i < rgba.size(); i += 4)
			rgba[i] = 255;
		return true;
	}

	// The selected widget, the one in focus during the talk, or the slide
	void App::copy_picture()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _slide >= (int)_layout.centers.size())
			return;
		const int widget = _widget >= 0 && _widget < (int)_presentation.slides[_slide].widgets.size() && selection().size() < 2 ? _widget : -1;
		std::vector<uint8_t> rgba;
		int width = 0, height = 0;
		bool ok = render_copy(_slide, widget, rgba, width, height);
		std::string png;
		if (ok)
		{
			stbi_write_png_to_func([](void* out, void* data, int size) { static_cast<std::string*>(out)->append((const char*)data, size); },
				&png, width, height, 4, rgba.data(), width * 4);
			ok = _test_picture.empty() ? clipboard::set_picture(rgba, width, height, png) : platform::write_text(_test_picture, png);
		}
		if (ok)
			status(i18n::fmt(TR(widget >= 0 ? "MSG_WIDGET_PICTURE" : "MSG_SLIDE_PICTURE"), width, height));
		else
			status(TR("MSG_COPY_FAILED"), true);
	}

	bool App::has_content(const model::Widget& w)
	{
		switch (w.type())
		{
		case model::WidgetType::Text:
		case model::WidgetType::Code:
		case model::WidgetType::Data:
		case model::WidgetType::Form:
		case model::WidgetType::Qr: return true;
		default: return false;
		}
	}

	static std::string cell(std::string text)
	{
		for (char& c : text)
			if (c == '\t' || c == '\n' || c == '\r')
				c = ' ';
		return text;
	}

	// The tables and the answers have tabs between their columns: they paste into the cells of a spreadsheet
	std::string App::content_of(const model::Widget& w)
	{
		std::string out;
		auto filled = [&](const std::string& text) { return _channels->fields().fill(text, out) ? out : text; };
		switch (w.type())
		{
		case model::WidgetType::Text: return filled(static_cast<const model::TextWidget&>(w).markdown);
		case model::WidgetType::Code: return static_cast<const model::CodeWidget&>(w).code;
		case model::WidgetType::Qr: return filled(static_cast<const model::QrWidget&>(w).text);
		case model::WidgetType::Form:
			for (const model::FormWidget::Field& f : static_cast<const model::FormWidget&>(w).fields)
			{
				using Kind = model::FormWidget::Field::Kind;
				if (f.kind == Kind::Button || f.kind == Kind::Copy)
					continue;
				const json::Value* stored = _channels->fields().value(f.name);
				const json::Value v = stored ? *stored : f.initial();
				const std::string text = v.type == json::Value::String ? v.string : v.type == json::Value::Bool ? TR(v.boolean ? "ANSWER_YES" : "ANSWER_NO")
					: json::dump(v, false);
				out += cell(f.label.empty() ? f.name : f.label) + "\t" + cell(text) + "\n";
			}
			return out;
		case model::WidgetType::Data:
		{
			const model::DataWidget& d = static_cast<const model::DataWidget&>(w);
			const data::Table* table = _renderer->table_of(d, _presentation);
			if (!table)
				return out;
			for (size_t c = 0; c < table->columns.size(); c++)
			{
				const bool own = c < d.columns.size();
				out += (c ? "\t" : "") + cell(data::Table::label(own ? d.columns[c].name : table->columns[c].name, own ? d.columns[c].unit : table->columns[c].unit));
			}
			out += "\n";
			for (const auto& row : table->rows)
			{
				for (size_t c = 0; c < row.size(); c++)
					out += (c ? "\t" : "") + cell(row[c]);
				out += "\n";
			}
			return out;
		}
		default: return out;
		}
	}

	void App::copy_items()
	{
		const model::Widget* w = selection().size() < 2 ? selected_widget() : nullptr;
		if (ImGui::MenuItem(TR("MENU_COPY_PICTURE"), "Ctrl+Shift+C", false, _slide >= 0 && _slide < (int)_presentation.slides.size()))
			_copy_picture = true;
		if (w && has_content(*w))
		{
			const model::WidgetType type = w->type();
			if (ImGui::MenuItem(TR(type == model::WidgetType::Form ? "MENU_COPY_ANSWERS" : type == model::WidgetType::Data ? "MENU_COPY_TABLE" : "MENU_COPY_TEXT"),
				_editing ? nullptr : "Ctrl+C"))
				copy_content(*w);
		}
	}

	bool App::copy_content(const model::Widget& w)
	{
		if (_recording_manager->playback.playing || _export_manager->movie)
			return false;										// a recorded click must not touch the clipboard of the moment
		const std::string text = content_of(w);
		if (text.empty())
			return false;
		ImGui::SetClipboardText(text.c_str());
		status(TR("MSG_CONTENT_COPIED"));
		return true;
	}
}
