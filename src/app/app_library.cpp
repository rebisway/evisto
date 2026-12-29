// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Library of slides: the window that adds a slide from a model. A model is a folder holding a presentation of one slide and its files:
// the delivered ones are in templates/slides, those of the user in the folder "slides" of the data.

#include "app/app.h"
#include "app/slide_model.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "app/script_manager.h"
#include "model/fields.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_internal.h"
#include "imgui_widgets.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/drawing.h"
#include "model/widgets/form.h"
#include "model/widgets/clock.h"
#include "model/widgets/control.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <filesystem>
#include <cfloat>

namespace ui
{
	namespace platform = imgui_app::platform;
	namespace w = imgui_widgets;

	static std::string own_root()
	{
		return platform::combine(portable::data_folder(), "slides");
	}

	// Sizes of a widget made for another diameter of slide
	static void scale_widget(model::Widget& widget, float k)
	{
		using namespace model;
		Rect& f = widget.frame;
		f = { f.x * k, f.y * k, f.w * k, f.h * k };
		switch (widget.type())
		{
		case WidgetType::Text: static_cast<TextWidget&>(widget).size *= k; break;
		case WidgetType::Code: static_cast<CodeWidget&>(widget).size *= k; break;
		case WidgetType::Script: static_cast<ScriptWidget&>(widget).size *= k; break;
		case WidgetType::Form: static_cast<FormWidget&>(widget).size *= k; break;
		case WidgetType::Data: static_cast<DataWidget&>(widget).size *= k; break;
		case WidgetType::Drawing: static_cast<DrawingWidget&>(widget).line_width *= k; break;
		case WidgetType::Camera: static_cast<CameraWidget&>(widget).radius *= k, static_cast<CameraWidget&>(widget).border *= k; break;
		case WidgetType::Shape:
		{
			auto& s = static_cast<ShapeWidget&>(widget);
			s.stroke_width *= k, s.radius *= k, s.text_size *= k;
			for (ShapeWidget::End& e : s.ends)
				e.at = { e.at.x * k, e.at.y * k };
			break;
		}
		default: break;
		}
	}

	static bool is_light(uint32_t rgba)
	{
		return (rgba & 0xFF) > 127 && (rgba >> 24 & 0xFF) * 0.3f + (rgba >> 16 & 0xFF) * 0.59f + (rgba >> 8 & 0xFF) * 0.11f > 140.0f;
	}

	// The light texts of a delivered model become dark on light slides; a coloured one stays
	static void contrast(model::Widget& widget)
	{
		using namespace model;
		uint32_t* color = nullptr;
		if (widget.type() == WidgetType::Text && static_cast<TextWidget&>(widget).style.empty())
			color = &static_cast<TextWidget&>(widget).color;
		else if (widget.type() == WidgetType::Shape)
			color = &static_cast<ShapeWidget&>(widget).text_color;
		else if (widget.type() == WidgetType::Data)
			color = &static_cast<DataWidget&>(widget).color;
		if (!color)
			return;
		const int r = *color >> 24 & 0xFF, g = *color >> 16 & 0xFF, b = *color >> 8 & 0xFF;
		if (std::max({ r, g, b }) - std::min({ r, g, b }) < 40)
			*color = 0x23262EFF;
	}

	// Gives the slide of a model the look of the presentation, so that its picture shows what will be added
	void App::adopt(SlideModel& m) const
	{
		model::Presentation& p = m.look;
		const float k = _presentation.slide_diameter / std::max(p.slide_diameter, 1.0f);
		p.layout = model::LayoutKind::Grid;
		p.slide_diameter = _presentation.slide_diameter;
		p.slide_shape = _presentation.slide_shape;
		p.slide_color = _presentation.slide_color;
		p.slide_border = _presentation.slide_border, p.slide_border_color = _presentation.slide_border_color;
		p.slide_numbers = false;
		p.title.clear();
		// alone in the picture, as it will be added
		model::Slide& slide = p.slides[0];
		slide.placed = slide.free_placement = slide.center = slide.locked = false;
		slide.visible = true;
		slide.angle = 0.0f, slide.scale = 1.0f, slide.level = 1;
		p.styles = _presentation.styles;
		p.widget_styles = _presentation.widget_styles;
		p.apply_styles();									// the texts without a style of that name keep their look
		for (auto& widget : slide.widgets)
		{
			if (k != 1.0f)
				scale_widget(*widget, k);
			if (!m.own && is_light(p.slide_color))
				contrast(*widget);
		}
		p.apply_styles();									// a style is not scaled
		m.layout = view::Layout::compute(p);
	}

	void App::load_library()
	{
		_library.clear();
		for (const bool own : { false, true })
		{
			const size_t first = _library.size();
			for (const std::string& folder : own ? folders_in(own_root()) : delivered_folders("templates/slides"))
			{
				std::string text;
				json::Value root;
				if (!platform::read_text(platform::combine(folder, model::Presentation::file_name), text)
					|| !json::parse(own ? text : translated(text), root) || root.get("slides").items.empty())
				{
					Logger::error("invalid model of slide " + folder);
					continue;
				}
				auto m = std::make_unique<SlideModel>();
				m->own = own;
				m->look.read(root);
				m->look.use_folder(folder);
				m->name = m->look.title;
				m->look.slides.resize(1);
				adopt(*m);
				_library.push_back(std::move(m));
			}
			if (own)
				std::sort(_library.begin() + first, _library.end(), [](const auto& a, const auto& b) { return a->name < b->name; });
		}
	}

	// The slide goes after the current one
	void App::add_from_model(const SlideModel& m)
	{
		json::Value value = m.look.slides[0].to_json();
		if (m.own)
		{
			if (_presentation.folder().empty() && uses_files(value))
			{
				status(TR("MSG_PASTE_SAVE_FIRST"), true);
				return;
			}
			bring_files(value, m.look.folder(), _presentation);
			// its scripts wait for a review, like the ones of a presentation opened
			if (has_script(value))
			{
				_script_manager->scripts_allowed = _script_manager->scripts_trusted = false;
				_script_manager->open_scripts_dialog = true;
			}
		}
		const int level = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _presentation.slides[_slide].level : 1;
		add_slide();
		_presentation.slides[_slide] = model::Slide::from_json(value);
		_presentation.slides[_slide].level = level;
		_presentation.apply_styles();
	}

	bool App::save_model(const std::string& name)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return false;
		std::string folder;
		for (int i = 1; folder.empty() || platform::exists(folder); i++)
			folder = platform::combine(own_root(), "slide-" + std::to_string(i));
		model::Presentation p;
		p.title = name;
		p.language = _presentation.language;
		p.slide_diameter = _presentation.slide_diameter;
		p.slide_shape = _presentation.slide_shape;
		p.slide_color = _presentation.slide_color;
		p.styles = _presentation.styles;
		p.widget_styles = _presentation.widget_styles;
		std::string error;
		bool ok = p.save(folder, error);					// first, for the files to have a place
		if (ok)
		{
			json::Value value = _presentation.slides[_slide].to_json();
			if (!_presentation.folder().empty())
				bring_files(value, _presentation.folder(), p);
			p.slides.push_back(model::Slide::from_json(value));
			p.slides[0].id = 0, p.slides[0].links.clear();
			ok = p.save(folder, error);
		}
		if (!ok)
			Logger::error(error);
		status(ok ? i18n::fmt(TR("MSG_MODEL_SAVED"), name.c_str()) : std::string(TR("MSG_MODEL_FAILED")), !ok);
		return ok;
	}

	void App::delete_model(const SlideModel& m)
	{
		// only a folder of the user
		const std::filesystem::path folder = portable::utf8_path(m.look.folder());
		std::error_code ec;
		if (!m.own || !std::filesystem::equivalent(folder.parent_path(), portable::utf8_path(own_root()), ec))
			return;
		std::filesystem::remove_all(folder, ec);
		if (ec)
			Logger::error("cannot delete " + m.look.folder() + ": " + ec.message());
	}

	void App::ask_save_model()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return;
		const std::string& title = _presentation.slides[_slide].title;
		_model_name = title.empty() ? TR("MODEL_DEFAULT_NAME") : title;
		_open_save_model = true;
	}

	void App::library_window()
	{
		if (_presenting || !_editing)
		{
			_open_library = _open_save_model = false;
			_library.clear();
			return;
		}
		if (_open_library)
		{
			_open_library = false;
			load_library();
			ImGui::OpenPopup("###library");
		}
		if (_open_save_model)
		{
			_open_save_model = false;
			ImGui::OpenPopup("###save_model");
		}
		choose_model();
		name_model();
	}

	void App::choose_model()
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float em = ImGui::GetFontSize();
		const ImGuiStyle& style = ImGui::GetStyle();
		bool open = true;
		ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("DLG_LIBRARY")) + "###library";
		if (!ImGui::BeginPopupModal(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
		{
			_library.clear();
			return;
		}
		static constexpr size_t across = 5;
		const float side = em * 8.5f, line = side + ImGui::GetTextLineHeight() + style.ItemSpacing.y * 2.0f;
		const size_t own = (size_t)std::count_if(_library.begin(), _library.end(), [](const auto& m) { return m->own; });
		const size_t lines = (_library.size() - own + across) / across + (own + across - 1) / across;
		const float titles = own ? ImGui::GetTextLineHeightWithSpacing() * 1.5f : 0.0f;
		ImGui::BeginChild("##models", ImVec2(side * across + style.ItemSpacing.x * (across - 1) + style.ScrollbarSize,
			std::min(line * (float)lines + titles, vp->WorkSize.y * 0.95f - em * 7.0f)));
		constexpr int none = -2, blank = -1;
		int chosen = none, removed = none;
		size_t column = 0;
		for (int i = blank; i < (int)_library.size(); i++)
		{
			const SlideModel* m = i == blank ? nullptr : _library[i].get();
			if (m && m->own && (i == 0 || !_library[i - 1]->own))
			{
				ImGui::SeparatorText(TR("LIBRARY_MINE"));
				column = 0;
			}
			if (column++ % across)
				ImGui::SameLine();
			ImGui::PushID(i);
			ImGui::BeginGroup();
			if (ImGui::InvisibleButton("##model", ImVec2(side, side)))
				chosen = i;
			const bool hovered = ImGui::IsItemHovered();
			const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			if (m && m->own)
			{
				ImGui::SetItemTooltip("%s", TR("MODEL_OWN_TIP"));
				if (ImGui::BeginPopupContextItem("##own"))
				{
					if (ImGui::BeginMenu(TR("BTN_DELETE")))
					{
						if (ImGui::MenuItem(TR("MODEL_DELETE_YES")))
							removed = i;
						ImGui::EndMenu();
					}
					ImGui::EndPopup();
				}
			}
			if (ImGui::IsRectVisible(a, b))
				draw_model(m, a, b);
			ImGui::GetWindowDrawList()->AddRect(a, b, ImGui::GetColorU32(hovered ? ImGuiCol_CheckMark : ImGuiCol_Border), em * 0.3f, 0, hovered ? 2.0f : 1.0f);
			const std::string label = m ? m->name : std::string(TR("MODEL_BLANK"));
			const ImVec2 at = ImGui::GetCursorScreenPos();
			ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), at, ImVec2(b.x, at.y + ImGui::GetTextLineHeight()), b.x, label.c_str(), nullptr, nullptr);
			ImGui::Dummy(ImVec2(side, ImGui::GetTextLineHeight()));
			ImGui::EndGroup();
			ImGui::PopID();
		}
		ImGui::EndChild();
		ImGui::BeginDisabled(_slide < 0 || _slide >= (int)_presentation.slides.size());
		const bool keep = ImGui::Button(TR("BTN_SAVE_MODEL"));
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", TR("BTN_SAVE_MODEL_TIP"));
		ImGui::SameLine();
		// Escape closes the menu of a model first, then the window
		const int level = ImGui::GetCurrentContext()->BeginPopupStack.Size;
		const bool menu = ImGui::GetCurrentContext()->OpenPopupStack.Size > level, escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (menu && escape)
			ImGui::ClosePopupToLevel(level, true);
		const bool leave = ImGui::Button(TR("BTN_CANCEL")) || (!menu && escape);
		if (chosen != none || keep || leave)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();

		if (removed != none)
		{
			delete_model(*_library[removed]);
			load_library();
		}
		else if (chosen != none)
		{
			chosen == blank ? add_slide() : add_from_model(*_library[chosen]);
			_layout = view::Layout::compute(_presentation);
			if (_slide >= 0)
				go_to(_slide, -1);
		}
		if (keep)
			ask_save_model();
	}

	void App::name_model()
	{
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("DLG_SAVE_MODEL")) + "###save_model";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			return;
		ImGui::PushTextWrapPos(em * 26.0f);
		ImGui::TextUnformatted(TR("MODEL_SAVE_HELP"));
		ImGui::PopTextWrapPos();
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(em * 26.0f);
		w::input("##model_name", _model_name);
		const bool named = _model_name.find_first_not_of(" \t") != std::string::npos;
		const bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
		ImGui::BeginDisabled(!named);
		const bool save = ImGui::Button(TR("BTN_SAVE")) || (named && enter);
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (save)
			save_model(_model_name);
		if (ImGui::Button(TR("BTN_CANCEL")) || save || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	// The controls of a form are live in a slide: in a picture, its labels and the place of its fields
	static void sketch_form(ImDrawList* dl, const model::FormWidget& form, const ImVec2& a, const ImVec2& b, float scale)
	{
		const float px = form.size * scale, row = px * 2.0f, pad = px * 0.6f;
		float y = a.y + pad;
		for (const model::FormWidget::Field& f : form.fields)
		{
			if (y + row > b.y)
				break;
			const std::string& label = f.label.empty() ? f.name : f.label;
			const float middle = (a.x + b.x) * 0.5f;
			const ImVec4 clip(a.x, a.y, b.x, b.y);
			const bool check = f.kind == model::FormWidget::Field::Kind::Check;
			const ImVec2 left(check ? a.x + pad : middle, y + px * 0.1f), right(check ? left.x + px * 1.3f : b.x - pad, left.y + px * 1.3f);
			dl->AddRectFilled(left, right, IM_COL32(90, 100, 120, 255), px * 0.2f);
			view::draw_text(dl, ImGui::GetFont(), px, ImVec2(check ? right.x + pad : a.x + pad, y + px * 0.2f), IM_COL32(235, 235, 240, 255), label.data(), label.data() + label.size(), clip);
			y += row;
		}
	}

	// Picture of a model; null = a slide with nothing on it
	void App::draw_model(const SlideModel* m, const ImVec2& a, const ImVec2& b, bool tight)
	{
		model::Presentation blank;
		view::Layout blank_layout;
		if (!m)
		{
			blank.slide_shape = _presentation.slide_shape;
			blank.slide_color = _presentation.slide_color;
			blank.slide_numbers = false;
			blank.slides.emplace_back();
			blank_layout = view::Layout::compute(blank);
		}
		const model::Presentation& p = m ? m->look : blank;
		const view::Layout& layout = m ? m->layout : blank_layout;
		view::Camera cam;
		cam.set_viewport(a, ImVec2(b.x - a.x, b.y - a.y));
		ImVec2 lo = layout.slide_min(0), hi = layout.slide_max(0);
		if (tight && m && !p.slides[0].widgets.empty())
		{
			const ImVec2 o = lo;
			lo = ImVec2(FLT_MAX, FLT_MAX), hi = ImVec2(-FLT_MAX, -FLT_MAX);
			for (const auto& widget : p.slides[0].widgets)
			{
				const model::Rect& f = widget->frame;
				lo = ImVec2(std::min(lo.x, o.x + f.x), std::min(lo.y, o.y + f.y));
				hi = ImVec2(std::max(hi.x, o.x + f.x + f.w), std::max(hi.y, o.y + f.y + f.h));
			}
		}
		cam.set(layout.real_view(0, cam.fit(lo, hi, tight ? 0.08f : 0.03f)));
		// the values of its own controls and instruments fill its texts, as on a slide
		model::Fields values;
		for (const auto& widget : p.slides[0].widgets)
			if (widget->type() == model::WidgetType::Control)
			{
				const auto& c = static_cast<const model::ControlWidget&>(*widget);
				if (!c.channel.empty())
					values.set_live(c.channel, c.value);
			}
		auto fill = std::move(_renderer->fill_text);
		_renderer->fill_text = [&values](const std::string& text, std::string& out) { return values.fill(text, out); };
		const uint32_t behind = _prefs.background;
		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->PushClipRect(a, b, true);
		dl->AddRectFilled(a, b, IM_COL32(behind >> 24 & 0xFF, behind >> 16 & 0xFF, behind >> 8 & 0xFF, 255));
		// no video and no camera here: they are drawn as their card
		auto media = std::move(_renderer->media_view);
		auto camera = std::move(_renderer->camera_view);
		_renderer->media_view = nullptr, _renderer->camera_view = nullptr;
		const view::Renderer::FocusState focus = _renderer->focus_state();
		_renderer->show_focus(-1, -1, false);
		_renderer->draw(dl, cam, layout, p, _textures, behind, false);
		_renderer->restore_focus(focus);
		for (const auto& widget : p.slides[0].widgets)
			if (widget->type() == model::WidgetType::Form)
			{
				const ImVec2 o = layout.slide_min(0);
				const model::Rect& f = widget->frame;
				sketch_form(dl, static_cast<const model::FormWidget&>(*widget), cam.to_screen(ImVec2(o.x + f.x, o.y + f.y)), cam.to_screen(ImVec2(o.x + f.x + f.w, o.y + f.y + f.h)), cam.scale());
			}
		_renderer->media_view = std::move(media), _renderer->camera_view = std::move(camera);
		_renderer->fill_text = std::move(fill);
		dl->PopClipRect();
	}

	// Test command: library | library add NAME | library save NAME | library delete NAME
	void App::library_command(const std::vector<std::string>& args)
	{
		if (args.size() < 3)
		{
			_open_library = true;
			return;
		}
		std::string name = args[2];
		for (size_t i = 3; i < args.size(); i++)
			name += " " + args[i];
		if (args[1] == "save")
		{
			save_model(name);
			return;
		}
		load_library();
		for (const auto& m : _library)
			if (m->name == name)
			{
				args[1] == "delete" ? delete_model(*m) : add_from_model(*m);
				break;
			}
		_library.clear();
	}
}
