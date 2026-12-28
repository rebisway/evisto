// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The window of a new presentation: a model (blank or delivered), then its layout, the shape of its slides and its
// colours, each choice shown as a picture, and the result drawn whole before it is made.

#include "app/app.h"
#include "common/i18n.h"
#include "common/json.h"
#include "imgui_app_platform.h"
#include "imgui_internal.h"
#include "imgui_widgets.h"
#include "model/theme.h"
#include "script/pyscript.h"
#include <algorithm>
#include <cfloat>

namespace ui
{
	namespace platform = imgui_app::platform;
	namespace w = imgui_widgets;

	const std::vector<std::string>& template_folders();	// app.cpp
	std::string template_label(const std::string& folder);	// app.cpp

	namespace
	{
		constexpr int layout_count = model::layout_kinds;
		const char* layout_keys[layout_count] = { "LAYOUT_WHEEL", "LAYOUT_SNAKE", "LAYOUT_LINE", "LAYOUT_GRID", "LAYOUT_FREE", "LAYOUT_STAR", "LAYOUT_SPIRAL", "LAYOUT_TREE", "LAYOUT_NESTED" };
		const char* shape_keys[] = { "SHAPE_DISC", "SHAPE_SQUARE", "SHAPE_NONE" };

		std::string upper(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::toupper(c); });
			return s;
		}

		ImU32 rgb(uint32_t c) { return IM_COL32(c >> 16 & 0xFF, c >> 8 & 0xFF, c & 0xFF, 255); }
	}

	// The presentation a choice gives: the model read again, then the layout, the shape and the theme chosen
	void App::build_new_choice(model::Presentation& p, int model, int layout, int shape, int theme) const
	{
		p = model::Presentation();
		if (model >= 0 && model < (int)_new_models.size())
			p.read(_new_models[model]);
		else
		{
			// blank: a title slide and a few empty ones, so that the layout shows
			p.title = TR("NEW_TITLE");
			for (int i = 0; i < 6; i++)
				p.slides.emplace_back();
		}
		if (layout >= 0)
			p.layout = (model::LayoutKind)layout;
		if (shape >= 0)
			p.slide_shape = (model::SlideShape)shape;
		if (theme >= 0 && theme < (int)model::themes().size())
			model::apply_theme(p, model::themes()[theme]);
	}

	// A presentation drawn whole in a box, as the overview shows it
	void App::draw_overview(const model::Presentation& p, const view::Layout& layout, const ImVec2& a, const ImVec2& b)
	{
		view::Camera cam;
		cam.set_viewport(a, ImVec2(b.x - a.x, b.y - a.y));
		cam.set(cam.fit(layout.bounds_min, layout.bounds_max, 0.05f));
		const uint32_t behind = _prefs.background;
		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->PushClipRect(a, b, true);
		dl->AddRectFilled(a, b, IM_COL32(behind >> 24 & 0xFF, behind >> 16 & 0xFF, behind >> 8 & 0xFF, 255));
		auto media = std::move(_renderer.media_view);
		auto camera = std::move(_renderer.camera_view);
		_renderer.media_view = nullptr, _renderer.camera_view = nullptr;
		const view::Renderer::FocusState focus = _renderer.focus_state();
		_renderer.show_focus(-1, -1, false);
		_renderer.draw(dl, cam, layout, p, _textures, behind, false);
		_renderer.restore_focus(focus);
		_renderer.media_view = std::move(media), _renderer.camera_view = std::move(camera);
		dl->PopClipRect();
	}

	void App::new_window()
	{
		if (_open_new)
		{
			_open_new = false;
			// the delivered models, read once per opening
			_new_models.clear(), _new_names.clear();
			for (const std::string& folder : template_folders())
			{
				std::string text;
				json::Value root;
				if (platform::read_text(platform::combine(folder, model::Presentation::file_name), text) && json::parse(translated(text), root) && root.type == json::Value::Object)
					_new_models.push_back(std::move(root)), _new_names.push_back(template_label(folder));
			}
			_new_choice = _new_start;
			// the square model is proposed first, unless the dialog was asked for something else
			const std::vector<std::string>& folders = template_folders();
			if (_new_start == decltype(_new_start){ -1, -1, -1, -1 })
				for (size_t i = 0, n = 0; i < folders.size() && n < _new_models.size(); i++)
					if (template_label(folders[i]) == _new_names[n])
					{
						if (folders[i].ends_with("square"))
							_new_choice[0] = (int)n;
						n++;
					}
			_new_start = { -1, -1, -1, -1 };
			_new_preview_key.clear();
			ImGui::OpenPopup("###new_presentation");
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float em = ImGui::GetFontSize();
		const ImGuiStyle& style = ImGui::GetStyle();
		ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(vp->WorkSize.x * 0.92f, em * 70.0f), std::min(vp->WorkSize.y * 0.9f, em * 46.0f)), ImGuiCond_Always);
		bool open = true;
		const std::string title = std::string(TR("DLG_NEW_PRESENTATION")) + "###new_presentation";
		if (!ImGui::BeginPopupModal(title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoResize))
			return;

		auto& [model, layout, shape, theme] = _new_choice;
		bool create = false;
		// a row of pictures; `draw` fills the box of item i; returns true on a double click
		auto tiles = [&](const char* id, int count, int& chosen, bool can_unset, float side, const std::function<void(int, ImVec2, ImVec2)>& draw, const std::function<std::string(int)>& name) {
			ImGui::PushID(id);
			bool twice = false;
			const float avail = ImGui::GetContentRegionAvail().x;
			const int across = std::max(1, (int)((avail + style.ItemSpacing.x) / (side + style.ItemSpacing.x)));
			for (int i = can_unset ? -1 : 0; i < count; i++)
			{
				const int place = i + (can_unset ? 1 : 0);
				if (place % across)
					ImGui::SameLine();
				ImGui::PushID(i);
				ImGui::BeginGroup();
				if (ImGui::InvisibleButton("##tile", ImVec2(side, side * 0.7f)))
					chosen = i;
				if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
					twice = true;
				const bool hovered = ImGui::IsItemHovered(), on = chosen == i;
				const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
				if (ImGui::IsRectVisible(a, b))
					draw(i, a, b);
				ImGui::GetWindowDrawList()->AddRect(a, b, ImGui::GetColorU32(on || hovered ? ImGuiCol_CheckMark : ImGuiCol_Border), em * 0.3f, 0, on ? 3.0f : hovered ? 2.0f : 1.0f);
				const std::string label = name(i);
				const ImVec2 at = ImGui::GetCursorScreenPos();
				ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), at, ImVec2(b.x, at.y + ImGui::GetTextLineHeight()), b.x, label.c_str(), nullptr, nullptr);
				ImGui::Dummy(ImVec2(side, ImGui::GetTextLineHeight()));
				ImGui::EndGroup();
				ImGui::PopID();
			}
			ImGui::PopID();
			return twice;
		};

		// the tile that keeps what the model has: an equal sign, centred
		auto as_model = [&](ImVec2 a, ImVec2 b) {
			const char* sign = "=";
			const float px = (b.y - a.y) * 0.4f;
			const ImVec2 size = ImGui::GetFont()->CalcTextSizeA(px, FLT_MAX, 0.0f, sign);
			ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), px, ImVec2((a.x + b.x - size.x) * 0.5f, (a.y + b.y - size.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_TextDisabled), sign);
		};

		// left: the choices; right: the result
		const float preview_w = ImGui::GetContentRegionAvail().x * 0.38f;
		ImGui::BeginChild("##choices", ImVec2(ImGui::GetContentRegionAvail().x - preview_w - style.ItemSpacing.x, -ImGui::GetFrameHeightWithSpacing()));
		const float side = em * 7.5f;

		ImGui::SeparatorText(TR("NEW_MODEL"));
		// the models: their own look, without the choices below
		create |= tiles("models", (int)_new_models.size(), model, true, side, [&](int i, ImVec2 a, ImVec2 b) {
			auto& cached = _new_model_previews[i];
			if (!cached.first)
			{
				cached.first = std::make_unique<model::Presentation>();
				build_new_choice(*cached.first, i, -1, -1, -1);
				cached.second = view::Layout::compute(*cached.first);
			}
			draw_overview(*cached.first, cached.second, a, b);
		}, [&](int i) { return i < 0 ? std::string(TR("MODEL_BLANK")) : _new_names[i]; });

		ImGui::SeparatorText(TR("PROP_LAYOUT"));
		tiles("layouts", layout_count, layout, true, side * 0.8f, [&](int i, ImVec2 a, ImVec2 b) {
			auto& cached = _new_layout_previews[i];
			if (!cached.first)
			{
				// seven plain slides in this layout; the current one keeps the layout of the model
				cached.first = std::make_unique<model::Presentation>();
				cached.first->title = " ";
				cached.first->layout = i < 0 ? model::LayoutKind::Wheel : (model::LayoutKind)i;
				for (int k = 0; k < 7; k++)
				{
					cached.first->slides.emplace_back();
					cached.first->slides.back().level = 1 + (k > 0 && k % 3 == 0);
				}
				cached.first->slide_numbers = false;
				cached.second = view::Layout::compute(*cached.first);
			}
			if (i < 0)
			{
				as_model(a, b);
				return;
			}
			draw_overview(*cached.first, cached.second, a, b);
		}, [&](int i) { return std::string(TR(i < 0 ? "NEW_AS_MODEL" : layout_keys[i])); });

		ImGui::SeparatorText(TR("PROP_SLIDE_SHAPE"));
		tiles("shapes", 3, shape, true, side * 0.8f, [&](int i, ImVec2 a, ImVec2 b) {
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
			const float r = (b.y - a.y) * 0.36f;
			const ImU32 slide = rgb(0x2A2E38), line = rgb(0x6A7080);
			if (i < 0)
				as_model(a, b);
			else if (i == 0)
				dl->AddCircleFilled(c, r, slide, 48), dl->AddCircle(c, r, line, 48, 2.0f);
			else if (i == 1)
				dl->AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), slide), dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), line, 0.0f, 0, 2.0f);
			if (i >= 0)
			{
				// what a slide holds: a title and two lines
				dl->AddRectFilled(ImVec2(c.x - r * 0.5f, c.y - r * 0.45f), ImVec2(c.x + r * 0.5f, c.y - r * 0.25f), rgb(0xEBEBF0), 2.0f);
				dl->AddRectFilled(ImVec2(c.x - r * 0.6f, c.y - r * 0.05f), ImVec2(c.x + r * 0.6f, c.y + r * 0.05f), rgb(0x9098A8), 2.0f);
				dl->AddRectFilled(ImVec2(c.x - r * 0.6f, c.y + r * 0.2f), ImVec2(c.x + r * 0.3f, c.y + r * 0.3f), rgb(0x9098A8), 2.0f);
			}
		}, [&](int i) { return std::string(TR(i < 0 ? "NEW_AS_MODEL" : shape_keys[i])); });

		ImGui::SeparatorText(TR("PROP_THEME"));
		const auto& themes = model::themes();
		tiles("themes", (int)themes.size(), theme, true, side * 0.8f, [&](int i, ImVec2 a, ImVec2 b) {
			ImDrawList* dl = ImGui::GetWindowDrawList();
			if (i < 0)
			{
				as_model(a, b);
				return;
			}
			// the slide colour as the ground, its title, and the accents in a row
			const model::Theme& t = themes[i];
			const float pad = (b.y - a.y) * 0.1f;
			dl->AddRectFilled(ImVec2(a.x + pad, a.y + pad), ImVec2(b.x - pad, b.y - pad), rgb(t.slide), em * 0.3f);
			dl->AddRectFilled(ImVec2(a.x + pad * 2.0f, a.y + pad * 2.0f), ImVec2(a.x + (b.x - a.x) * 0.6f, a.y + pad * 2.8f), rgb(t.title), 2.0f);
			dl->AddRectFilled(ImVec2(a.x + pad * 2.0f, a.y + pad * 3.6f), ImVec2(a.x + (b.x - a.x) * 0.75f, a.y + pad * 4.1f), rgb(t.text), 2.0f);
			const float cell = (b.x - a.x - pad * 4.0f) / 5.0f;
			for (int k = 0; k < 5; k++)
				dl->AddRectFilled(ImVec2(a.x + pad * 2.0f + cell * k + 2.0f, b.y - pad * 3.4f), ImVec2(a.x + pad * 2.0f + cell * (k + 1) - 2.0f, b.y - pad * 2.0f), rgb(t.accents[k]), 2.0f);
		}, [&](int i) { return i < 0 ? std::string(TR("NEW_AS_MODEL")) : std::string(TR(("THEME_" + upper(themes[i].name)).c_str())); });
		ImGui::EndChild();

		// the result, rebuilt when a choice changes
		ImGui::SameLine();
		ImGui::BeginChild("##result", ImVec2(preview_w, -ImGui::GetFrameHeightWithSpacing()));
		const std::string key = std::to_string(model) + "/" + std::to_string(layout) + "/" + std::to_string(shape) + "/" + std::to_string(theme);
		if (key != _new_preview_key)
		{
			_new_preview_key = key;
			_new_preview = std::make_unique<model::Presentation>();
			build_new_choice(*_new_preview, model, layout, shape, theme);
			_new_preview_layout = view::Layout::compute(*_new_preview);
		}
		ImGui::SeparatorText(TR("NEW_RESULT"));
		const ImVec2 a = ImGui::GetCursorScreenPos(), room = ImGui::GetContentRegionAvail();
		const float h = std::min(room.y, room.x * 1.1f);
		ImGui::Dummy(ImVec2(room.x, h));
		draw_overview(*_new_preview, _new_preview_layout, a, ImVec2(a.x + room.x, a.y + h));
		ImGui::EndChild();

		create |= ImGui::Button(TR("BTN_CREATE"));
		ImGui::SameLine();
		const bool leave = ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || !open;
		if (create || leave)
		{
			ImGui::CloseCurrentPopup();
			_new_model_previews.clear(), _new_layout_previews.clear();
		}
		ImGui::EndPopup();
		if (create)
		{
			// a new document, without a folder: a blank one starts with a single empty slide
			new_presentation();
			build_new_choice(_presentation, model, layout, shape, theme);
			if (model < 0)
				_presentation.slides.clear(), _presentation.title.clear();
			else
				pyscript::set_data(_presentation.script_data);
			if (_presentation.styles.empty())
				default_styles();
			_presentation.meta.created = model::Meta::today(), _presentation.meta.modified.clear();
			reset_history();
		}
	}
}
