// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Library of widgets: one window that lists the widgets Evisto brings and the widget files (.evw) of the user, kept in the
// folder "widgets" of the data. The user finds a widget by category or by name, reads what it does and adds it to the slide.

#include "ui/app.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/zip.h"
#include "media/pdf_render.h"
#include "ui/window_zoom.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <filesystem>

namespace ui
{
	namespace platform = imgui_app::platform;
	namespace w = imgui_widgets;
	namespace fs = std::filesystem;

	namespace
	{
		enum class Category { Content, Media, Interactive, Data };

		// A widget delivered with Evisto; `button` and `tip` are existing language keys, so the library and the old buttons say the same
		struct Entry
		{
			int id;
			Category category;
			const char* button;
			const char* tip;
		};

		const Entry entries[] = {
			{ 0, Category::Content, "BTN_ADD_TEXT", "WDG_TEXT_TIP" },
			{ 1, Category::Content, "BTN_ADD_IMAGE", "WDG_IMAGE_TIP" },
			{ 2, Category::Content, "BTN_ADD_CODE", "WDG_CODE_TIP" },
			{ 3, Category::Content, "BTN_ADD_SHAPE", "WDG_SHAPE_TIP" },
			{ 4, Category::Content, "BTN_ADD_PDF", "BTN_ADD_PDF_TIP" },
			{ 5, Category::Media, "BTN_ADD_MEDIA", "BTN_ADD_MEDIA_TIP" },
			{ 6, Category::Media, "BTN_ADD_DRAWING", "BTN_ADD_DRAWING_TIP" },
			{ 7, Category::Media, "BTN_ADD_OBJECT", "BTN_ADD_OBJECT_TIP" },
			{ 8, Category::Media, "BTN_ADD_CAMERA", "BTN_ADD_CAMERA_TIP" },
			{ 9, Category::Interactive, "BTN_ADD_SCRIPT", "BTN_ADD_SCRIPT_TIP" },
			{ 10, Category::Interactive, "BTN_ADD_FORM", "BTN_ADD_FORM_TIP" },
			{ 11, Category::Interactive, "BTN_ADD_POLL", "BTN_ADD_POLL_TIP" },
			{ 12, Category::Interactive, "BTN_ADD_CLOCK", "BTN_ADD_CLOCK_TIP" },
			{ 13, Category::Interactive, "BTN_ADD_PRESENTATION", "BTN_ADD_PRESENTATION_TIP" },
			{ 14, Category::Interactive, "BTN_ADD_THUMBNAIL", "BTN_ADD_THUMBNAIL_TIP" },
			{ 15, Category::Data, "BTN_ADD_DATA", "BTN_ADD_DATA_TIP" },
			{ 16, Category::Data, "BTN_ADD_QR", "BTN_ADD_QR_TIP" },
		};

		const char* category_key(Category c)
		{
			switch (c)
			{
			case Category::Content: return "WDG_CAT_CONTENT";
			case Category::Media: return "WDG_CAT_MEDIA";
			case Category::Interactive: return "WDG_CAT_INTERACTIVE";
			default: return "WDG_CAT_DATA";
			}
		}

		// The name of a button without its "+ " sign
		std::string plain(const char* key)
		{
			std::string s = i18n::tr(key);
			return s.rfind("+ ", 0) == 0 ? s.substr(2) : s;
		}

		std::string lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return s;
		}

		bool is_evw(const fs::path& path)
		{
			return lower(path.extension().string()) == ".evw";
		}

		std::string to_utf8(const fs::path& path)
		{
			const std::u8string s = path.generic_u8string();
			return std::string(s.begin(), s.end());
		}

		fs::path from_utf8(const std::string& path)
		{
			return fs::path(std::u8string(path.begin(), path.end()));
		}

		// A bar between two panes: a drag changes `width`, the width of the pane on its left (sign 1) or on its right (sign -1)
		void splitter(const char* id, float& width, float sign, float low, float high)
		{
			ImGui::InvisibleButton(id, ImVec2(5.0f, ImGui::GetContentRegionAvail().y));
			const bool active = ImGui::IsItemActive();
			if (ImGui::IsItemHovered() || active)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			if (active)
				width = std::clamp(width + sign * ImGui::GetIO().MouseDelta.x, low, std::max(low, high));
			const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const float x = (a.x + b.x) * 0.5f;
			ImGui::GetWindowDrawList()->AddLine(ImVec2(x, a.y), ImVec2(x, b.y),
				ImGui::GetColorU32(active ? ImGuiCol_SeparatorActive : ImGui::IsItemHovered() ? ImGuiCol_SeparatorHovered : ImGuiCol_Separator), 2.0f);
		}
	}

	void App::clear_widgets_picture()
	{
		_widgets_model.reset();
		_widgets_model_key.clear();
		if (!_widgets_work.empty())
		{
			std::error_code ignored;
			fs::remove_all(from_utf8(_widgets_work), ignored);
			_widgets_work.clear();
		}
	}

	// The picture of a delivered widget: a sample of it alone on a slide; nothing for the ones that need a file
	void App::sample_widgets_picture(int id)
	{
		using model::WidgetType;
		clear_widgets_picture();
		_widgets_model_key = "b" + std::to_string(id);
		const float d = _presentation.slide_diameter;
		std::unique_ptr<model::Widget> widget;
		model::Rect size{ 0.0f, 0.0f, d * 0.5f, d * 0.3f };
		switch (id)
		{
		case 0:
			widget = model::Widget::create(WidgetType::Text);
			static_cast<model::TextWidget&>(*widget).markdown = TR("NEW_TEXT");
			size = { 0.0f, 0.0f, d * 0.7f, d * 0.2f };
			break;
		case 2:
			widget = model::Widget::create(WidgetType::Code);
			static_cast<model::CodeWidget&>(*widget).code = "def hello():\n    print(\"Evisto\")";
			static_cast<model::CodeWidget&>(*widget).language = "python";
			size = { 0.0f, 0.0f, d * 0.7f, d * 0.3f };
			break;
		case 3:
			widget = model::Widget::create(WidgetType::Shape);
			static_cast<model::ShapeWidget&>(*widget).set_kind(model::ShapeWidget::Kind::Rectangle);
			static_cast<model::ShapeWidget&>(*widget).text = plain("BTN_ADD_SHAPE");
			break;
		case 8:
			widget = model::Widget::create(WidgetType::Camera);
			size = { 0.0f, 0.0f, d * 0.5f, d * 0.28f };
			break;
		case 10:
		{
			widget = model::Widget::create(WidgetType::Form);
			model::FormWidget::Field name, agree, level;
			name.kind = model::FormWidget::Field::Kind::Text, name.name = "name", name.label = TR("FORM_SAMPLE_NAME");
			level.kind = model::FormWidget::Field::Kind::Slider, level.name = "level", level.label = TR("FORM_SAMPLE_LEVEL"), level.max = 10.0, level.value = 5.0;
			agree.kind = model::FormWidget::Field::Kind::Check, agree.name = "agree", agree.label = TR("FORM_SAMPLE_AGREE");
			static_cast<model::FormWidget&>(*widget).fields = { name, level, agree };
			break;
		}
		case 11:
		{
			widget = model::Widget::create(WidgetType::Poll);
			auto& p = static_cast<model::PollWidget&>(*widget);
			p.question = TR("POLL_QUESTION");
			p.options = { TR("POLL_OPTION_A"), TR("POLL_OPTION_B"), TR("POLL_OPTION_C") };
			p.counts = { 6, 3, 1 };
			size = { 0.0f, 0.0f, d * 0.7f, d * 0.42f };
			break;
		}
		case 12:
			widget = model::Widget::create(WidgetType::Clock);
			static_cast<model::ClockWidget&>(*widget).kind = model::ClockWidget::Kind::Countdown;
			size = { 0.0f, 0.0f, d * 0.35f, d * 0.35f };
			break;
		case 16:
			widget = model::Widget::create(WidgetType::Qr);
			static_cast<model::QrWidget&>(*widget).text = "https://example.com";
			size = { 0.0f, 0.0f, d * 0.35f, d * 0.35f };
			break;
		default:
			return;
		}
		widget->frame = { (d - size.w) * 0.5f, (d - size.h) * 0.5f, size.w, size.h };
		auto m = std::make_unique<SlideModel>();
		m->look.slide_diameter = d;
		m->look.slides.emplace_back();
		m->look.slides[0].widgets.push_back(std::move(widget));
		adopt(*m);
		_widgets_model = std::move(m);
	}

	std::string App::own_widgets_root()
	{
		return platform::combine(portable::data_folder(), "widgets");
	}

	// The .evw files of the user, sorted by name
	void App::load_own_widgets()
	{
		_own_widgets.clear();
		std::error_code error;
		for (const auto& file : fs::directory_iterator(from_utf8(own_widgets_root()), error))
			if (file.is_regular_file(error) && is_evw(file.path()))
				_own_widgets.push_back(to_utf8(file.path()));
		std::sort(_own_widgets.begin(), _own_widgets.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
		_widgets_loaded = true;
	}

	// Copies a widget file into the library; a name already taken gets a number
	bool App::keep_widget_file(const std::string& file)
	{
		if (!platform::make_directories(own_widgets_root()))
			return false;
		const fs::path source = from_utf8(file);
		fs::path target = from_utf8(platform::combine(own_widgets_root(), source.filename().string()));
		for (int n = 2; fs::exists(target); n++)
			target = from_utf8(platform::combine(own_widgets_root(), source.stem().string() + "-" + std::to_string(n) + ".evw"));
		std::error_code error;
		fs::copy_file(source, target, error);
		if (error)
		{
			Logger::error("Widget library: " + error.message());
			return false;
		}
		load_own_widgets();
		return true;
	}

	// What a widget file holds, read without touching the presentation; its files stay in a working folder for the picture
	void App::read_widget_preview(const std::string& file)
	{
		clear_widgets_picture();
		_widgets_preview = WidgetPreview();
		_widgets_preview.file = file;
		_widgets_model_key = "f" + file;
		const std::string folder = new_work_folder();
		std::string error, text;
		json::Value root;
		if (zip::unpack(file, folder, "widgets.json", error) && platform::read_text(platform::combine(folder, "widgets.json"), text) && json::parse(text, root))
		{
			auto m = std::make_unique<SlideModel>();
			m->look.slide_diameter = _presentation.slide_diameter;
			m->look.use_folder(folder);
			m->look.slides.emplace_back();
			for (const json::Value& item : root.get("widgets").items)
				if (auto widget = model::Widget::from_json(item))
				{
					_widgets_preview.items.push_back(widget_label(*widget));
					m->look.slides[0].widgets.push_back(std::move(widget));
				}
			_widgets_preview.script = has_script(root);
			if (!m->look.slides[0].widgets.empty())
			{
				adopt(*m);
				_widgets_model = std::move(m);
				_widgets_work = folder;
				return;
			}
		}
		std::error_code ignored;
		fs::remove_all(from_utf8(folder), ignored);
	}

	// Adds a widget delivered with Evisto to the selected slide
	void App::add_builtin_widget(int id)
	{
		using model::WidgetType;
		switch (id)
		{
		case 0: add_widget(WidgetType::Text); break;
		case 1: add_widget(WidgetType::Image); break;
		case 2: add_widget(WidgetType::Code); break;
		case 4: add_pdf(); break;
		case 5: add_widget(WidgetType::Media); break;
		case 6: add_widget(WidgetType::Drawing); break;
		case 7: _show_objects = true; break;
		case 8: add_widget(WidgetType::Camera); break;
		case 9: add_widget(WidgetType::Script); break;
		case 10: add_widget(WidgetType::Form); break;
		case 11: add_widget(WidgetType::Poll); break;
		case 12: add_widget(WidgetType::Clock); break;
		case 13: add_presentation_button(); break;
		case 14: add_presentation_thumbnail(); break;
		case 16: add_widget(WidgetType::Qr); break;
		default: break;		// the shapes and the data ask a second question, in the window
		}
	}

	void App::widgets_window()
	{
		if (!_show_widgets || _presenting || !_editing)
		{
			clear_widgets_picture();
			_widgets_preview = WidgetPreview();
			return;
		}
		if (!_widgets_loaded)
			load_own_widgets();
		const float em = ImGui::GetFontSize();
		if (_widgets_side <= 0.0f)
			_widgets_side = em * 11.0f, _widgets_detail = em * 18.0f;
		ImGui::SetNextWindowSize(ImVec2(em * 52.0f, em * 30.0f), ImGuiCond_FirstUseEver);
		zoom_begin(_widgets_zoom);
		if (!ImGui::Begin((std::string(TR("DLG_WIDGETS")) + "###widgets").c_str(), &_show_widgets))
		{
			ImGui::End();
			return;
		}
		zoom_button(_widgets_zoom);
		const bool locked = _slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].locked;
		const std::string filter = lower(_widgets_find);

		// left: origin and category
		const float total = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
		ImGui::BeginChild("##wdg_side", ImVec2(_widgets_side, 0.0f), ImGuiChildFlags_Borders);
		ImGui::SetNextItemWidth(-FLT_MIN);
		w::input("##wdg_find", _widgets_find, TR("WDG_FIND"));
		if (ImGui::Selectable(TR("WDG_ALL"), _widgets_origin == 0 && _widgets_category < 0))
			_widgets_origin = 0, _widgets_category = -1;
		ImGui::SeparatorText(TR("WDG_BUILTIN"));
		for (int c = 0; c < 4; c++)
			if (ImGui::Selectable(TR(category_key((Category)c)), _widgets_origin == 1 && _widgets_category == c))
				_widgets_origin = 1, _widgets_category = c;
		ImGui::SeparatorText(TR("WDG_MINE"));
		if (ImGui::Selectable(TR("WDG_IMPORTED"), _widgets_origin == 2))
			_widgets_origin = 2, _widgets_category = -1;
		ImGui::EndChild();
		ImGui::SameLine();
		splitter("##wdg_split_side", _widgets_side, 1.0f, em * 6.0f, total * 0.3f);
		ImGui::SameLine();

		// centre: the cards
		ImGui::BeginChild("##wdg_list", ImVec2(-(_widgets_detail + 5.0f + 2.0f * gap), 0.0f), ImGuiChildFlags_Borders);
		int shown = 0;
		if (_widgets_origin != 2)
			for (const Entry& e : entries)
			{
				if (e.id == 4 && !media::pdf::available())
					continue;
				if (_widgets_origin == 1 && _widgets_category >= 0 && (int)e.category != _widgets_category)
					continue;
				const std::string name = plain(e.button);
				if (!filter.empty() && lower(name).find(filter) == std::string::npos && lower(i18n::tr(e.tip)).find(filter) == std::string::npos)
					continue;
				const std::string key = "b" + std::to_string(e.id);
				if (ImGui::Selectable((name + "##" + key).c_str(), _widgets_pick == key, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, em * 1.4f)))
				{
					_widgets_pick = key;
					if (ImGui::IsMouseDoubleClicked(0) && !locked && e.id != 3 && e.id != 15)
						add_builtin_widget(e.id), _show_widgets = false;
				}
				shown++;
			}
		if (_widgets_origin != 1)
			for (const std::string& file : _own_widgets)
			{
				const std::string name = to_utf8(from_utf8(file).stem());
				if (!filter.empty() && lower(name).find(filter) == std::string::npos)
					continue;
				const std::string key = "f" + file;
				if (ImGui::Selectable((name + "##" + key).c_str(), _widgets_pick == key, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, em * 1.4f)))
				{
					_widgets_pick = key;
					if (ImGui::IsMouseDoubleClicked(0) && !locked)
						import_plugin(file), _show_widgets = false;
				}
				if (ImGui::BeginPopupContextItem("##wdg_menu"))
				{
					if (ImGui::MenuItem(TR("BTN_DELETE")))
						_widgets_delete = file;
					ImGui::EndPopup();
				}
				shown++;
			}
		if (shown == 0)
			ImGui::TextDisabled("%s", TR("WDG_NONE"));
		ImGui::EndChild();
		ImGui::SameLine();
		splitter("##wdg_split_detail", _widgets_detail, -1.0f, em * 10.0f, total * 0.6f);
		ImGui::SameLine();

		// right: the picture of the picked widget, what it is, and the buttons
		ImGui::BeginChild("##wdg_detail", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
		if (_widgets_pick.size() > 1 && _widgets_pick[0] == 'b' && _widgets_model_key != _widgets_pick)
			sample_widgets_picture(std::atoi(_widgets_pick.c_str() + 1));
		if (_widgets_pick.size() > 1 && _widgets_pick[0] == 'f' && _widgets_model_key != _widgets_pick)
			read_widget_preview(_widgets_pick.substr(1));
		if (_widgets_pick.size() > 1)
		{
			const float side = std::min(ImGui::GetContentRegionAvail().x, em * 30.0f);
			const ImVec2 at = ImGui::GetCursorScreenPos();
			draw_model(_widgets_model.get(), at, ImVec2(at.x + side, at.y + side));
			if (!_widgets_model)
			{
				const char* none = TR("WDG_NO_PICTURE");
				const ImVec2 t = ImGui::CalcTextSize(none, nullptr, false, side);
				ImGui::GetWindowDrawList()->AddText(nullptr, 0.0f, ImVec2(at.x + (side - std::min(t.x, side)) * 0.5f, at.y + side * 0.5f - t.y * 0.5f),
					ImGui::GetColorU32(ImGuiCol_TextDisabled), none, nullptr, side);
			}
			ImGui::Dummy(ImVec2(side, side));
			ImGui::Spacing();
		}
		bool add = false;
		if (_widgets_pick.size() > 1 && _widgets_pick[0] == 'b')
		{
			const int id = std::atoi(_widgets_pick.c_str() + 1);
			for (const Entry& e : entries)
				if (e.id == id)
				{
					ImGui::TextUnformatted(plain(e.button).c_str());
					ImGui::TextDisabled("%s", TR(category_key(e.category)));
					ImGui::Spacing();
					ImGui::TextWrapped("%s", TR(e.tip));
				}
			ImGui::Spacing();
			ImGui::BeginDisabled(locked);
			if (id == 3 || id == 15)
			{
				// the shapes and the data ask a second question
				if (ImGui::Button(TR("WDG_ADD"), ImVec2(-FLT_MIN, 0.0f)))
					ImGui::OpenPopup(id == 3 ? "##wdg_shapes" : "##wdg_data");
				if (ImGui::BeginPopup("##wdg_shapes"))
				{
					model::ShapeWidget::Kind kind = model::ShapeWidget::Kind::Freehand;
					if (shape_grid(kind))
					{
						add_widget(model::WidgetType::Shape, kind);
						ImGui::CloseCurrentPopup();
						_show_widgets = false;
					}
					ImGui::EndPopup();
				}
				if (ImGui::BeginPopup("##wdg_data"))
				{
					data_menu();
					ImGui::EndPopup();
				}
			}
			else
				add = ImGui::Button(TR("WDG_ADD"), ImVec2(-FLT_MIN, 0.0f));
			ImGui::EndDisabled();
			if (add)
				add_builtin_widget(id), _show_widgets = false;
		}
		else if (_widgets_pick.size() > 1 && _widgets_pick[0] == 'f')
		{
			const std::string file = _widgets_pick.substr(1);
			ImGui::TextWrapped("%s", to_utf8(from_utf8(file).stem()).c_str());
			ImGui::TextDisabled("%s", TR("WDG_IMPORTED"));
			ImGui::Spacing();
			ImGui::TextUnformatted(i18n::fmt(TR("WDG_CONTAINS"), (int)_widgets_preview.items.size()).c_str());
			for (const std::string& item : _widgets_preview.items)
				ImGui::BulletText("%s", item.c_str());
			if (_widgets_preview.script)
			{
				ImGui::Spacing();
				ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", TR("WDG_SCRIPT_WARNING"));
			}
			ImGui::Spacing();
			ImGui::BeginDisabled(locked || _widgets_preview.items.empty());
			if (ImGui::Button(TR("WDG_ADD"), ImVec2(-FLT_MIN, 0.0f)))
				import_plugin(file), _show_widgets = false;
			ImGui::EndDisabled();
			if (ImGui::Button(TR("BTN_DELETE"), ImVec2(-FLT_MIN, 0.0f)))
				_widgets_delete = file;
		}
		else
			ImGui::TextDisabled("%s", TR("WDG_PICK"));

		// the widget file of the user: put in the library, or made from the selected widgets
		const float bottom = ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeight() * 2.0f - ImGui::GetStyle().ItemSpacing.y;
		if (bottom > 0.0f)
			ImGui::Dummy(ImVec2(0.0f, bottom));
		if (ImGui::Button(TR("WDG_IMPORT"), ImVec2(-FLT_MIN, 0.0f)))
		{
			const std::string filter_text = std::string(TR("FILTER_PLUGIN")) + '\0' + "*.evw" + '\0' + '\0';
			const std::string file = platform::open_file_dialog(filter_text.c_str());
			if (!file.empty())
				status(i18n::fmt(TR(keep_widget_file(file) ? "WDG_IMPORTED_MSG" : "WDG_IMPORT_FAILED"), platform::file_name(file).c_str()), false);
		}
		ImGui::SetItemTooltip("%s", TR("WDG_IMPORT_TIP"));
		ImGui::BeginDisabled(selection().empty());
		if (ImGui::Button(TR("WDG_SAVE_SELECTION"), ImVec2(-FLT_MIN, 0.0f)))
		{
			// written in the library under a free name
			std::error_code ignored;
			fs::create_directories(from_utf8(own_widgets_root()), ignored);
			fs::path target;
			for (int n = 1; fs::exists(target = from_utf8(platform::combine(own_widgets_root(), "widget-" + std::to_string(n) + ".evw"))); n++) {}
			if (export_plugin(to_utf8(target)))
				load_own_widgets(), _widgets_origin = 2;
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", TR("WDG_SAVE_SELECTION_TIP"));
		ImGui::EndChild();

		// the question of a deletion
		if (!_widgets_delete.empty() && !ImGui::IsPopupOpen("###wdg_ask"))
			ImGui::OpenPopup("###wdg_ask");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (ImGui::BeginPopupModal((std::string(TR("DLG_WIDGETS")) + "###wdg_ask").c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
		{
			ImGui::TextUnformatted(i18n::fmt(TR("WDG_DELETE_ASK"), to_utf8(from_utf8(_widgets_delete).stem()).c_str()).c_str());
			ImGui::Spacing();
			const bool ok = ImGui::Button(TR("BTN_DELETE"));
			ImGui::SameLine();
			const bool cancel = ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			if (ok)
			{
				std::error_code ignored;
				fs::remove(from_utf8(_widgets_delete), ignored);
				if (_widgets_pick == "f" + _widgets_delete)
					_widgets_pick.clear();
				load_own_widgets();
			}
			if (ok || cancel)
			{
				_widgets_delete.clear();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		ImGui::End();
	}
}
