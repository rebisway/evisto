// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode: panel of the slides and widgets, widget window, drags of widgets on the wheel, undo history

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cmath>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	static constexpr size_t max_undo = 200;
	static constexpr float handle_tolerance = 6.0f;		// pixels around an edge of the selected widget that grab it
	static constexpr float min_widget_size = 10.0f;		// slide units
	static const ImU32 selection_color = IM_COL32(90, 160, 255, 255);

	static const char* type_key(model::WidgetType t)
	{
		switch (t)
		{
		case model::WidgetType::Text: return "WIDGET_TEXT";
		case model::WidgetType::Image: return "WIDGET_IMAGE";
		case model::WidgetType::Code: return "WIDGET_CODE";
		}
		return "";
	}

	// "Text - first words" for the list of the widgets
	static std::string widget_label(const model::Widget& widget)
	{
		std::string excerpt;
		switch (widget.type())
		{
		case model::WidgetType::Text: excerpt = static_cast<const model::TextWidget&>(widget).markdown; break;
		case model::WidgetType::Image: excerpt = platform::file_name(static_cast<const model::ImageWidget&>(widget).file); break;
		case model::WidgetType::Code: excerpt = static_cast<const model::CodeWidget&>(widget).code; break;
		}
		excerpt = excerpt.substr(0, excerpt.find('\n'));
		if (excerpt.size() > 40)
		{
			size_t cut = 40;
			while (cut > 0 && ((unsigned char)excerpt[cut] & 0xC0) == 0x80)	// not inside a UTF-8 character
				cut--;
			excerpt = excerpt.substr(0, cut) + "...";
		}
		return std::string(TR(type_key(widget.type()))) + (excerpt.empty() ? "" : " - " + excerpt);
	}

	// Colour picker on a 0xRRGGBBAA value
	static bool color_edit(const char* id, uint32_t& rgba)
	{
		float c[4] = { (rgba >> 24 & 0xFF) / 255.0f, (rgba >> 16 & 0xFF) / 255.0f, (rgba >> 8 & 0xFF) / 255.0f, (rgba & 0xFF) / 255.0f };
		if (!ImGui::ColorEdit4(id, c, ImGuiColorEditFlags_AlphaBar))
			return false;
		auto byte = [](float v) { return (uint32_t)std::clamp((int)(v * 255.0f + 0.5f), 0, 255); };
		rgba = byte(c[0]) << 24 | byte(c[1]) << 16 | byte(c[2]) << 8 | byte(c[3]);
		return true;
	}

	// Number field on a float
	static bool number(const char* id, float& value, float speed, double lo, double hi, const char* format = "%.0f", const char* unit = nullptr)
	{
		double v = value;
		if (!w::number(id, v, speed, lo, hi, format, unit))
			return false;
		value = (float)v;
		return true;
	}

	// Move of an element of a list by one place; returns the new index
	template <typename T>
	static int move_item(std::vector<T>& list, int index, int dir)
	{
		const int to = index + dir;
		if (index < 0 || to < 0 || to >= (int)list.size())
			return index;
		std::swap(list[index], list[to]);
		return to;
	}

	model::Widget* App::selected_widget()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return nullptr;
		auto& widgets = _presentation.slides[_slide].widgets;
		return _widget >= 0 && _widget < (int)widgets.size() ? widgets[_widget].get() : nullptr;
	}

	bool App::text_editing() const
	{
		return ImGui::GetIO().WantTextInput || _markdown_field.focused() || _notes_field.focused() || _code_field.focused();
	}

	// ---- Panel ----

	void App::editor_panel()
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->WorkPos);
		ImGui::SetNextWindowSize(ImVec2(_panel_width, vp->WorkSize.y), ImGuiCond_Appearing);
		ImGui::SetNextWindowSizeConstraints(ImVec2(220.0f, vp->WorkSize.y), ImVec2(vp->WorkSize.x * 0.5f, vp->WorkSize.y));
		if (!ImGui::Begin("###editor", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse))
		{
			ImGui::End();
			return;
		}
		_panel_width = ImGui::GetWindowWidth();
		auto& slides = _presentation.slides;
		const bool has_slide = _slide >= 0 && _slide < (int)slides.size();
		// framing needs the places of the slides after the change
		auto frame_slide = [&](int s) { _wheel = view::Wheel::compute(_presentation); go_to(s, -1); };

		// slides
		ImGui::SeparatorText(TR("PROP_SLIDES"));
		if (ImGui::Button(TR("BTN_ADD")))
		{
			const int at = has_slide ? _slide + 1 : (int)slides.size();
			slides.insert(slides.begin() + at, model::Slide());
			touch();
			frame_slide(at);
		}
		ImGui::BeginDisabled(!has_slide);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DUPLICATE")))
		{
			slides.insert(slides.begin() + _slide + 1, slides[_slide].clone());
			touch();
			frame_slide(_slide + 1);
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE")))
		{
			slides.erase(slides.begin() + _slide);
			touch();
			if (slides.empty())
				_slide = _widget = -1;
			else
				frame_slide(std::min(_slide, (int)slides.size() - 1));
		}
		ImGui::SameLine();
		if (ImGui::ArrowButton("##slide_up", ImGuiDir_Up) && _slide > 0)
			_slide = move_item(slides, _slide, -1), touch(), frame_slide(_slide);
		ImGui::SameLine();
		if (ImGui::ArrowButton("##slide_down", ImGuiDir_Down))
			_slide = move_item(slides, _slide, 1), touch(), frame_slide(_slide);
		ImGui::EndDisabled();

		if (ImGui::BeginChild("##slides", ImVec2(0.0f, ImGui::GetContentRegionAvail().y * 0.3f), ImGuiChildFlags_Borders))
			for (int i = 0; i < (int)slides.size(); i++)
			{
				const std::string label = std::to_string(i + 1) + "  " + (slides[i].title.empty() ? TR("SLIDE_NO_TITLE") : slides[i].title) + "##s" + std::to_string(i);
				if (ImGui::Selectable(label.c_str(), i == _slide))
					go_to(i, -1);
			}
		ImGui::EndChild();

		if (_slide < 0 || _slide >= (int)slides.size())
		{
			ImGui::TextDisabled("%s", TR("MSG_SELECT_SLIDE"));
			ImGui::End();
			return;
		}
		model::Slide& slide = slides[_slide];
		if (w::begin_form("##slide", 70.0f))
		{
			w::row(TR("PROP_TITLE"));
			if (w::input("##slide_title", slide.title, TR("PROP_SLIDE_TITLE_HINT")))
				touch();
			w::row(TR("PROP_NOTES"));
			if (_notes_field.edit("##notes", slide.notes, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 6.0f), &_checker, false))
				touch();
			w::end_form();
		}

		// widgets of the slide, in navigation order
		ImGui::SeparatorText(TR("PANEL_WIDGETS"));
		if (ImGui::Button(TR("BTN_ADD_TEXT")))
			add_widget(model::WidgetType::Text);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_ADD_IMAGE")))
			add_widget(model::WidgetType::Image);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_ADD_CODE")))
			add_widget(model::WidgetType::Code);
		auto& widgets = slide.widgets;
		const bool has_widget = _widget >= 0 && _widget < (int)widgets.size();
		ImGui::BeginDisabled(!has_widget);
		if (ImGui::Button(TR("BTN_DUPLICATE##widget")))
		{
			auto copy = widgets[_widget]->clone();
			copy->frame.x += 20.0f;
			copy->frame.y += 20.0f;
			widgets.insert(widgets.begin() + _widget + 1, std::move(copy));
			_widget++;
			touch();
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE##widget")))
		{
			widgets.erase(widgets.begin() + _widget);
			_widget = -1;
			touch();
		}
		ImGui::SameLine();
		if (ImGui::ArrowButton("##widget_up", ImGuiDir_Up))
			_widget = move_item(widgets, _widget, -1), touch();
		ImGui::SameLine();
		if (ImGui::ArrowButton("##widget_down", ImGuiDir_Down))
			_widget = move_item(widgets, _widget, 1), touch();
		ImGui::EndDisabled();

		if (ImGui::BeginChild("##widgets", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
			for (int i = 0; i < (int)widgets.size(); i++)
			{
				const std::string label = std::to_string(i + 1) + "  " + widget_label(*widgets[i]) + "##w" + std::to_string(i);
				if (ImGui::Selectable(label.c_str(), i == _widget))
				{
					go_to(_slide, i);
					_show_widget = true;
				}
			}
		ImGui::EndChild();
		ImGui::End();
	}

	// ---- Widget window ----

	void App::widget_window()
	{
		model::Widget* widget = selected_widget();
		if (!widget || !_show_widget)
			return;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 20.0f, vp->WorkPos.y + 20.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
		ImGui::SetNextWindowSize(ImVec2(440.0f, 560.0f), ImGuiCond_FirstUseEver);
		const std::string title = std::string(TR("DLG_WIDGET")) + " - " + TR(type_key(widget->type())) + "###widget";
		if (!ImGui::Begin(title.c_str(), &_show_widget))
		{
			ImGui::End();
			return;
		}
		if (w::begin_form("##frame", 130.0f))
		{
			model::Rect& f = widget->frame;
			w::row("X");
			if (number("##x", f.x, 1.0f, -1e5, 1e5)) touch();
			w::row("Y");
			if (number("##y", f.y, 1.0f, -1e5, 1e5)) touch();
			w::row(TR("PROP_WIDTH"));
			if (number("##w", f.w, 1.0f, min_widget_size, 1e5)) touch();
			w::row(TR("PROP_HEIGHT"));
			if (number("##h", f.h, 1.0f, min_widget_size, 1e5)) touch();

			switch (widget->type())
			{
			case model::WidgetType::Text:
			{
				auto& t = static_cast<model::TextWidget&>(*widget);
				w::row(TR("PROP_TEXT"));
				if (_markdown_field.edit("##markdown", t.markdown, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 10.0f), &_checker, true))
					touch();
				w::row("");
				// a floating image, copied into the assets: the text goes around it
				if (ImGui::Button(TR("BTN_INSERT_IMAGE")))
				{
					const std::string file = import_image();
					if (!file.empty())
						_markdown_field.insert("<img src=\"" + file + "\" align=\"right\" width=\"40%\">");
				}
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("BTN_INSERT_IMAGE_TIP"));
				w::row(TR("PROP_FONT"));
				if (w::combo("##font", view::FontCache::available(_presentation), t.font, TR("FONT_DEFAULT")))
					touch();
				w::row(TR("PROP_SIZE"));
				if (number("##size", t.size, 0.5f, 1.0, 5000.0, "%.1f")) touch();
				w::row(TR("PROP_COLOR"));
				if (color_edit("##color", t.color)) touch();
				const std::vector<std::string> aligns = { TR("ALIGN_LEFT"), TR("ALIGN_CENTER"), TR("ALIGN_RIGHT") };
				int align = (int)t.align;
				w::row(TR("PROP_ALIGN"));
				if (w::combo("##align", aligns, align) && align >= 0)
					t.align = (model::TextWidget::Align)align, touch();
				break;
			}
			case model::WidgetType::Image:
			{
				auto& img = static_cast<model::ImageWidget&>(*widget);
				w::row(TR("PROP_FILE"));
				ImGui::TextUnformatted(img.file.empty() ? "-" : img.file.c_str());
				w::row("");
				if (ImGui::Button(TR("BTN_CHOOSE")))
				{
					const std::string file = import_image();
					if (!file.empty())
						img.file = file, touch();
				}
				w::row(TR("PROP_CROP"));
				if (ImGui::DragFloat4("##crop", &img.crop.x, 0.002f, 0.0f, 1.0f, "%.3f")) touch();
				w::row(TR("PROP_ROTATION"));
				if (number("##rotation", img.rotation, 0.5f, -360.0, 360.0, "%.1f", "deg")) touch();
				const char* corner_keys[4] = { "CORNER_TOP_LEFT", "CORNER_TOP_RIGHT", "CORNER_BOTTOM_RIGHT", "CORNER_BOTTOM_LEFT" };
				for (int i = 0; i < 4; i++)
				{
					w::row(TR(corner_keys[i]));
					if (ImGui::DragFloat2(("##corner" + std::to_string(i)).c_str(), &img.corners[i].x, 0.002f, -1.0f, 1.0f, "%.3f")) touch();
				}
				w::row("");
				if (ImGui::Button(TR("BTN_RESET_PERSPECTIVE")))
					img.corners = {}, touch();
				break;
			}
			case model::WidgetType::Code:
			{
				auto& c = static_cast<model::CodeWidget&>(*widget);
				w::row(TR("PROP_CODE"));
				ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
				_code_field.set_language(c.language);
				if (_code_field.edit("##code", c.code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 12.0f), nullptr, false))
					touch();
				ImGui::PopFont();
				w::row(TR("PROP_LANGUAGE"));
				static const std::vector<std::string> languages = { "c", "cpp", "csharp", "java", "javascript", "json", "python", "rust", "shell", "sql" };
				if (w::combo("##language", languages, c.language, "-"))
					touch();
				w::row(TR("PROP_SIZE"));
				if (number("##size", c.size, 0.5f, 1.0, 5000.0, "%.1f")) touch();
				break;
			}
			}

			// Alt+click during the talk, and the tooltip
			ImGui::Spacing();
			w::row(TR("PROP_LINK"));
			int kind = (int)widget->link;
			static const char* const link_keys[] = { "LINK_NONE", "LINK_URL", "LINK_FILE", "LINK_COMMAND" };
			if (w::combo("##link", 4, [](int i) { return TR(link_keys[i]); }, kind))
			{
				widget->link = (model::LinkKind)kind;
				touch();
			}
			if (widget->link != model::LinkKind::None)
			{
				w::row(TR("PROP_TARGET"));
				const char* hint = widget->link == model::LinkKind::Url ? "https://..." : widget->link == model::LinkKind::File ? TR("LINK_FILE_HINT") : TR("LINK_COMMAND_HINT");
				if (widget->link == model::LinkKind::File)
				{
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
					if (w::input("##target", widget->target, hint))
						touch();
					ImGui::SameLine();
					if (ImGui::Button("...##target"))
					{
						const std::string filter = std::string(TR("FILTER_ALL")) + '\0' + "*.*" + '\0' + '\0';
						const std::string file = platform::open_file_dialog(filter.c_str());
						if (!file.empty())
						{
							widget->target = file;
							touch();
						}
					}
				}
				else if (w::input("##target", widget->target, hint))
					touch();
			}
			w::row(TR("PROP_TOOLTIP"));
			if (w::input("##tooltip", widget->tooltip, TR("PROP_TOOLTIP_HINT")))
				touch();
			w::end_form();
		}
		ImGui::End();
	}

	// ---- Widgets ----

	void App::add_widget(model::WidgetType type)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			status(TR("MSG_SELECT_SLIDE"), true);
			return;
		}
		std::unique_ptr<model::Widget> widget = model::Widget::create(type);
		const float d = _presentation.slide_diameter;
		model::Rect& f = widget->frame;
		switch (type)
		{
		case model::WidgetType::Text:
			static_cast<model::TextWidget&>(*widget).markdown = TR("NEW_TEXT");
			f.w = d * 0.6f, f.h = d * 0.2f;
			break;
		case model::WidgetType::Image:
		{
			auto& img = static_cast<model::ImageWidget&>(*widget);
			img.file = import_image();
			if (img.file.empty())
				return;
			// the frame takes the proportions of the image
			const view::Texture& tex = _textures.get(_presentation.path_of(img.file));
			f.w = d * 0.5f;
			f.h = tex.valid() ? f.w * tex.height / std::max(tex.width, 1) : f.w;
			break;
		}
		case model::WidgetType::Code:
			static_cast<model::CodeWidget&>(*widget).code = "// code";
			f.w = d * 0.6f, f.h = d * 0.35f;
			break;
		}
		f.x = (d - f.w) * 0.5f;
		f.y = (d - f.h) * 0.5f;
		auto& widgets = _presentation.slides[_slide].widgets;
		widgets.push_back(std::move(widget));
		_widget = (int)widgets.size() - 1;
		_show_widget = true;
		touch();
	}

	std::string App::import_image()
	{
		// the image is copied into the folder of the presentation, which must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return "";
		}
		std::string filter = std::string(TR("FILTER_IMAGES")) + '\0' + "*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga" + '\0' + '\0';
		const std::string source = platform::open_file_dialog(filter.c_str());
		if (source.empty())
			return "";
		std::string error;
		const std::string relative = _presentation.import_asset(source, error);
		if (relative.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), source.c_str()), true);
		}
		return relative;
	}

	// ---- Drags on the wheel ----

	bool App::edit_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (_editing && !text_editing() && ImGui::IsKeyPressed(ImGuiKey_Delete, false) && selected_widget())
		{
			_presentation.slides[_slide].widgets.erase(_presentation.slides[_slide].widgets.begin() + _widget);
			_widget = -1;
			touch();
		}

		auto set_cursor = [](int edges) {
			if (edges == Move)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
			else if (edges == (Left | Top) || edges == (Right | Bottom))
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
			else if (edges == (Right | Top) || edges == (Left | Bottom))
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNESW);
			else if (edges & (Left | Right))
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			else if (edges)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
		};

		// creation mode: a press on a widget becomes a grab once the mouse moves; a press without move stays a click
		if (_pending_grab)
		{
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_pending_grab = 0;
				return false;
			}
			if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left))
				return false;
			_slide = _pending_slide;
			_widget = _pending_widget;
			_grab = _pending_grab;
			_pending_grab = 0;
			if (!selected_widget())
				return _grab = 0, false;
			_grab_mouse = io.MouseClickedPos[ImGuiMouseButton_Left];
			_grab_frame = selected_widget()->frame;
			_pressed = _dragged = false;				// no pan of the view
		}

		if (_grab)
		{
			model::Widget* widget = selected_widget();
			if (!widget || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_grab = 0;
				return true;
			}
			const float dx = (io.MousePos.x - _grab_mouse.x) / _camera.scale(), dy = (io.MousePos.y - _grab_mouse.y) / _camera.scale();
			model::Rect f = _grab_frame;
			if (_grab == Move)
				f.x += dx, f.y += dy;
			else
			{
				// the opposite edge stays in place, also when the size reaches its minimum
				if (_grab & Left)
					f.x = std::min(f.x + dx, f.x + f.w - min_widget_size), f.w = _grab_frame.x + _grab_frame.w - f.x;
				if (_grab & Right)
					f.w = std::max(f.w + dx, min_widget_size);
				if (_grab & Top)
					f.y = std::min(f.y + dy, f.y + f.h - min_widget_size), f.h = _grab_frame.y + _grab_frame.h - f.y;
				if (_grab & Bottom)
					f.h = std::max(f.h + dy, min_widget_size);
			}
			model::Rect& current = widget->frame;
			if (f.x != current.x || f.y != current.y || f.w != current.w || f.h != current.h)
				current = f, touch();
			set_cursor(_grab);
			return true;
		}

		const bool modifiers = (io.KeyCtrl && io.KeyShift) || _script_grab;
		if ((!modifiers && !_editing) || io.WantCaptureMouse)
			return false;

		// over the selected widget: its edges resize it, its inside moves it
		int edges = 0;
		if (model::Widget* widget = selected_widget())
		{
			const ImVec2 a = _camera.to_screen(_wheel.widget_min(_slide, widget->frame)), b = _camera.to_screen(_wheel.widget_max(_slide, widget->frame));
			const ImVec2 m = io.MousePos;
			const float t = handle_tolerance;
			if (m.x >= a.x - t && m.x <= b.x + t && m.y >= a.y - t && m.y <= b.y + t)
			{
				edges |= std::fabs(m.x - a.x) <= t ? Left : std::fabs(m.x - b.x) <= t ? Right : 0;
				edges |= std::fabs(m.y - a.y) <= t ? Top : std::fabs(m.y - b.y) <= t ? Bottom : 0;
				if (!edges)
					edges = Move;
			}
		}
		if (!modifiers)
		{
			set_cursor(edges);
			if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				return false;
			int slide = _slide, widget = _widget;
			if (!edges)
			{
				const ImVec2 world = _camera.to_world(io.MousePos);
				slide = _wheel.slide_at(world);
				widget = slide >= 0 ? _wheel.widget_at(_presentation, slide, world) : -1;
				if (widget < 0)
					return false;
				edges = Move;
			}
			_pending_grab = edges, _pending_slide = slide, _pending_widget = widget;
			return false;
		}
		set_cursor(edges ? edges : Move);
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		{
			if (!edges)
			{
				// another widget: it becomes the selection and moves
				const ImVec2 world = _camera.to_world(io.MousePos);
				const int slide = _wheel.slide_at(world);
				const int widget = slide >= 0 ? _wheel.widget_at(_presentation, slide, world) : -1;
				if (widget < 0)
					return true;
				_slide = slide;
				_widget = widget;
				edges = Move;
			}
			_grab = edges;
			_grab_mouse = io.MousePos;
			_grab_frame = selected_widget()->frame;
		}
		return true;
	}

	void App::draw_selection(ImDrawList* dl)
	{
		model::Widget* widget = selected_widget();
		if (!widget)
			return;
		const ImVec2 a = _camera.to_screen(_wheel.widget_min(_slide, widget->frame)), b = _camera.to_screen(_wheel.widget_max(_slide, widget->frame));
		dl->AddRect(a, b, selection_color, 0.0f, 0, 1.5f);
		const float h = 3.5f;
		const ImVec2 points[8] = { a, ImVec2((a.x + b.x) * 0.5f, a.y), ImVec2(b.x, a.y), ImVec2(b.x, (a.y + b.y) * 0.5f), b,
			ImVec2((a.x + b.x) * 0.5f, b.y), ImVec2(a.x, b.y), ImVec2(a.x, (a.y + b.y) * 0.5f) };
		for (const ImVec2& p : points)
			dl->AddRectFilled(ImVec2(p.x - h, p.y - h), ImVec2(p.x + h, p.y + h), selection_color);
	}

	// ---- History ----

	void App::reset_history()
	{
		_undo.clear();
		_redo.clear();
		_state = json::dump(_presentation.to_json(), false);
		_changed = false;
	}

	void App::commit()
	{
		_changed = false;
		std::string state = json::dump(_presentation.to_json(), false);
		if (state == _state)
			return;
		_undo.push_back(std::move(_state));
		if (_undo.size() > max_undo)
			_undo.erase(_undo.begin());
		_redo.clear();
		_state = std::move(state);
	}

	void App::undo()
	{
		if (_changed)
			commit();
		if (_undo.empty())
			return;
		_redo.push_back(std::move(_state));
		_state = std::move(_undo.back());
		_undo.pop_back();
		restore(_state);
	}

	void App::redo()
	{
		if (_redo.empty())
			return;
		_undo.push_back(std::move(_state));
		_state = std::move(_redo.back());
		_redo.pop_back();
		restore(_state);
	}

	void App::restore(const std::string& state)
	{
		json::Value root;
		if (!json::parse(state, root))
			return;
		_presentation.read(root);
		_modified = true;
		_changed = false;
		_grab = _pending_grab = 0;
		if (_slide >= (int)_presentation.slides.size())
			_slide = _widget = -1;
		else if (_slide >= 0 && _widget >= (int)_presentation.slides[_slide].widgets.size())
			_widget = -1;
	}
}
