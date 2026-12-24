// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Creation mode: panel of the slides and widgets, widget window, drags of widgets on the wheel, undo history

#include "app/app.h"
#include "app/link_manager.h"
#include "app/camera_controller.h"
#include "app/script_manager.h"
#include "editor/editor.h"
#include "app/history_manager.h"
#include "devices/connection_manager.h"
#include "app/runtime/channel_manager.h"
#include "app/fields.h"
#include "view/path.h"
#include "view/shapes.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "devices/media/pdf_render.h"
#include "imgui_widgets.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	static constexpr float handle_tolerance = 6.0f;		// pixels around an edge of the selected widget that grab it
	static constexpr float min_widget_size = 10.0f;		// slide units
	static const ImU32 selection_color = IM_COL32(90, 160, 255, 255);
	static constexpr float knob_distance = 28.0f;		// pixels from the top edge of the selected widget to its rotation knob
	static constexpr float knob_radius = 5.0f;
	static constexpr float pi = 3.14159265358979f;

	using view::turned;

	static ImU32 to_imgui(uint32_t rgba)
	{
		return IM_COL32(rgba >> 24 & 0xFF, rgba >> 16 & 0xFF, rgba >> 8 & 0xFF, rgba & 0xFF);
	}

	// Angle in (-180, 180]
	static float wrapped_degrees(float a)
	{
		a = std::fmod(a + 180.0f, 360.0f);
		return (a <= 0.0f ? a + 360.0f : a) - 180.0f;
	}

	// "SHAPE_" and the name of the kind in capitals
	static std::string shape_key(model::ShapeWidget::Kind k)
	{
		std::string key = std::string("SHAPE_") + model::ShapeWidget::kind_name(k);
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		return key;
	}

	// Pictures of the kinds of shapes; true when one is picked
	bool App::shape_grid(model::ShapeWidget::Kind& picked)
	{
		static constexpr int columns = 5;
		const float size = ImGui::GetFontSize() * 2.6f;
		bool done = false;
		for (int k = 0; k < (int)model::ShapeWidget::Kind::Freehand; k++)
		{
			if (k % columns)
				ImGui::SameLine();
			ImGui::PushID(k);
			if (ImGui::Selectable("##shape", k == (int)picked, ImGuiSelectableFlags_None, ImVec2(size, size)))
				picked = (model::ShapeWidget::Kind)k, done = true;
			const std::string key = shape_key((model::ShapeWidget::Kind)k);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR(key.c_str()));
			model::ShapeWidget shape;
			shape.set_kind((model::ShapeWidget::Kind)k);
			shape.stroke_width = 2.0f;
			shape.radius *= 0.15f;
			const bool brace = shape.kind == model::ShapeWidget::Kind::Brace;
			const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const float mx = size * (brace ? 0.36f : 0.14f), my = size * (shape.kind == model::ShapeWidget::Kind::Star || brace ? 0.14f : shape.kind == model::ShapeWidget::Kind::BlockDoubleArrow ? 0.28f : 0.2f);
			view::Renderer::draw_shape(ImGui::GetWindowDrawList(), shape, ImVec2(a.x + mx, a.y + my), ImVec2(b.x - mx, b.y - my), 1.0f);
			ImGui::PopID();
		}
		return done;
	}

	// Translation key of the name of a type
	static const char* type_key(model::WidgetType t)
	{
		switch (t)
		{
		case model::WidgetType::Text: return "WIDGET_TEXT";
		case model::WidgetType::Image: return "WIDGET_IMAGE";
		case model::WidgetType::Code: return "WIDGET_CODE";
		case model::WidgetType::Shape: return "WIDGET_SHAPE";
		case model::WidgetType::Script: return "WIDGET_SCRIPT";
		case model::WidgetType::Algorithm: return "WDG_CAT_ALGORITHM";
		case model::WidgetType::Gantt: return "PROJECT_GANTT";
		case model::WidgetType::Kanban: return "PROJECT_KANBAN";
		case model::WidgetType::Media: return "WIDGET_MEDIA";
		case model::WidgetType::Speaker: return "WIDGET_SPEAKER";
		case model::WidgetType::Audio: return "WIDGET_AUDIO";
		case model::WidgetType::Drawing: return "WIDGET_DRAWING";
		case model::WidgetType::Data: return "WIDGET_DATA";
		case model::WidgetType::Form: return "WIDGET_FORM";
		case model::WidgetType::Qr: return "WIDGET_QR";
		case model::WidgetType::Clock: return "WIDGET_CLOCK";
		case model::WidgetType::Camera: return "WIDGET_CAMERA";
		case model::WidgetType::Poll: return "WIDGET_POLL";
		case model::WidgetType::Instrument: return "WIDGET_INSTRUMENT";
		case model::WidgetType::Control: return "WIDGET_CONTROL";
		case model::WidgetType::Block: return "WIDGET_BLOCK";
		case model::WidgetType::TruthTable: return "WIDGET_TRUTH_TABLE";
		case model::WidgetType::Gear: return "WIDGET_GEAR";
		case model::WidgetType::Connection: return "WIDGET_CONNECTION";
		}
		return "";
	}

	// "Text - first words" for the list of the widgets
	std::string App::widget_label(const model::Widget& widget)
	{
		std::string excerpt;
		switch (widget.type())
		{
		case model::WidgetType::Text: excerpt = static_cast<const model::TextWidget&>(widget).markdown; break;
		case model::WidgetType::Image: excerpt = platform::file_name(static_cast<const model::ImageWidget&>(widget).file); break;
		case model::WidgetType::Code: excerpt = static_cast<const model::CodeWidget&>(widget).code; break;
		case model::WidgetType::Shape:
		{
			const auto& shape = static_cast<const model::ShapeWidget&>(widget);
			excerpt = TR(shape_key(shape.kind).c_str());
			if (!shape.text.empty())
				excerpt += ": " + shape.text;
			break;
		}
		case model::WidgetType::Script: excerpt = static_cast<const model::ScriptWidget&>(widget).code; break;
		case model::WidgetType::Media: excerpt = platform::file_name(static_cast<const model::MediaWidget&>(widget).file); break;
		case model::WidgetType::Drawing: excerpt = platform::file_name(static_cast<const model::DrawingWidget&>(widget).file); break;
		case model::WidgetType::Data:
		{
			const auto& d = static_cast<const model::DataWidget&>(widget);
			excerpt = !d.title.empty() ? d.title : d.text.empty() ? platform::file_name(d.file) : std::string();
			break;
		}
		case model::WidgetType::Qr: excerpt = static_cast<const model::QrWidget&>(widget).text; break;
		case model::WidgetType::Poll: excerpt = static_cast<const model::PollWidget&>(widget).question; break;
		case model::WidgetType::Connection:
		{
			const auto& c = static_cast<const model::ConnectionWidget&>(widget);
			excerpt = !c.label.empty() ? c.label : c.protocol == model::ConnectionWidget::Protocol::Gamepad ? "USB #" + std::to_string(c.device + 1)
				: c.protocol == model::ConnectionWidget::Protocol::Midi ? "MIDI " + c.midi_in
				: c.protocol == model::ConnectionWidget::Protocol::Serial ? c.serial_port : c.broker();
			break;
		}
		case model::WidgetType::Gear:
		{
			const auto& g = static_cast<const model::GearWidget&>(widget);
			excerpt = std::to_string(g.teeth) + (g.output.empty() ? "" : " (" + g.output + ")");
			break;
		}
		case model::WidgetType::Block:
		{
			const auto& b = static_cast<const model::BlockWidget&>(widget);
			excerpt = b.label.empty() ? b.output : b.label + " (" + b.output + ")";
			break;
		}
		case model::WidgetType::Control:
		{
			const auto& c = static_cast<const model::ControlWidget&>(widget);
			excerpt = c.label.empty() ? c.channel : c.channel.empty() ? c.label : c.label + " (" + c.channel + ")";
			break;
		}
		case model::WidgetType::Instrument:
		{
			const auto& m = static_cast<const model::InstrumentWidget&>(widget);
			excerpt = m.label.empty() ? m.channel : m.channel.empty() ? m.label : m.label + " (" + m.channel + ")";
			break;
		}
		case model::WidgetType::Camera: excerpt = static_cast<const model::CameraWidget&>(widget).device; break;
		case model::WidgetType::Clock:
		{
			static const char* const kinds[] = { "CLOCK_ANALOG", "CLOCK_DIGITAL", "CLOCK_COUNTDOWN", "CLOCK_STOPWATCH" };
			excerpt = TR(kinds[(int)static_cast<const model::ClockWidget&>(widget).kind]);
			break;
		}
		case model::WidgetType::Form:
			for (const auto& f : static_cast<const model::FormWidget&>(widget).fields)
				excerpt += (excerpt.empty() ? "" : ", ") + f.name;
			break;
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

	bool color_edit(const char* id, uint32_t& rgba, ImGuiColorEditFlags flags)
	{
		float c[4] = { (rgba >> 24 & 0xFF) / 255.0f, (rgba >> 16 & 0xFF) / 255.0f, (rgba >> 8 & 0xFF) / 255.0f, (rgba & 0xFF) / 255.0f };
		if (!ImGui::ColorEdit4(id, c, ImGuiColorEditFlags_AlphaBar | flags))
			return false;
		auto byte = [](float v) { return (uint32_t)std::clamp((int)(v * 255.0f + 0.5f), 0, 255); };
		rgba = byte(c[0]) << 24 | byte(c[1]) << 16 | byte(c[2]) << 8 | byte(c[3]);
		return true;
	}

	// Colour behind a picture; alpha 0 = transparent
	bool background_rows(uint32_t& color)
	{
		bool changed = false, on = (color & 0xFF) != 0;
		label_row("PROP_BACKGROUND_COLOR");
		if (ImGui::Checkbox("##has_background", &on))
			color = on ? 0xFFFFFFFF : 0, changed = true;
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_BACKGROUND_COLOR_TIP"));
		if (on)
		{
			w::row("");
			if (color_edit("##background", color))
				color |= 1, changed = true;				// the field stays while its opacity goes through 0
		}
		return changed;
	}

	// Combo of the transitions; `with_default` offers "as the slide / presentation" first
	static bool transition_combo(const char* id, model::Transition& t, bool with_default)
	{
		const char* names[] = { TR("TRANSITION_DEFAULT"), TR("TRANSITION_FLY"), TR("TRANSITION_FADE"), TR("TRANSITION_PAGE"),
			TR("TRANSITION_FLIP"), TR("TRANSITION_ZOOM") };
		const int first = with_default ? 0 : 1;
		int k = (int)t - first;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (!ImGui::Combo(id, &k, names + first, IM_ARRAYSIZE(names) - first))
			return false;
		t = (model::Transition)(k + first);
		return true;
	}

	bool App::highlight_rows(model::Highlight& h)
	{
		bool changed = false;
		auto percent = [&](const char* key, const char* id, float& value, float speed, double hi) {
			double v = value * 100.0;
			label_row(key);
			if (w::number(id, v, speed, 0.0, hi, v > 0.0 ? "%.0f %%" : TR("PROP_NONE")))
				value = (float)v / 100.0f, changed = true;
		};
		percent("PROP_HIGHLIGHT_DIM", "##hl_dim", h.dim, 0.5f, 100.0);
		percent("PROP_HIGHLIGHT_BLUR", "##hl_blur", h.blur, 0.5f, 100.0);
		percent("PROP_HIGHLIGHT_ZOOM", "##hl_zoom", h.zoom, 0.1f, model::Highlight::max_zoom * 100.0);
		percent("PROP_HIGHLIGHT_SHADOW", "##hl_shadow", h.shadow, 0.5f, 100.0);
		double frame = h.frame;
		label_row("PROP_HIGHLIGHT_FRAME");
		if (w::number("##hl_frame", frame, 0.2f, 0.0, 200.0, frame > 0.0 ? "%.0f" : TR("PROP_NONE")))
			h.frame = (float)frame, changed = true;
		label_row("PROP_HIGHLIGHT_FRAME_COLOR");
		changed |= color_edit("##hl_frame_color", h.frame_color);
		percent("PROP_HIGHLIGHT_GLOW", "##hl_glow", h.glow, 0.2f, 50.0);
		label_row("PROP_HIGHLIGHT_GLOW_COLOR");
		changed |= color_edit("##hl_glow_color", h.glow_color);
		return changed;
	}

	float label_column()
	{
		return 150.0f * ImGui::GetFontSize() / 16.0f;
	}

	void label_row(const char* key)
	{
		const char* label = TR(key);
		w::row(label);
		// the label is still the last item
		if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
			return;
		const std::string tip = std::string(key) + "_TIP";
		const char* text = TR(tip.c_str());
		const bool explained = tip != text;					// a missing key answers itself
		if (!explained && ImGui::GetItemRectSize().x <= label_column())
			return;
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
		ImGui::TextUnformatted(explained ? text : label);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
		ImGui::SetNextItemWidth(-FLT_MIN);						// asked by the row, and lost to the tooltip
	}

	bool path_button(const char* id, const std::string& path)
	{
		ImGui::PushID(id);
		std::string shown = path.empty() ? "-" : path;
		const float button = ImGui::CalcTextSize("...").x + 2.0f * ImGui::GetStyle().FramePadding.x;
		ImGui::SetNextItemWidth(std::max(1.0f, ImGui::GetContentRegionAvail().x - button - ImGui::GetStyle().ItemSpacing.x));
		ImGui::InputText("##path", shown.data(), shown.size() + 1, ImGuiInputTextFlags_ReadOnly);
		if (!path.empty())
			ImGui::SetItemTooltip("%s", path.c_str());
		ImGui::SameLine();
		const bool choose = ImGui::Button("...");
		ImGui::SetItemTooltip("%s", TR("BTN_CHOOSE"));
		ImGui::PopID();
		return choose;
	}

	// Number field on a float
	bool number(const char* id, float& value, float speed, double lo, double hi, const char* format, const char* unit)
	{
		double v = value;
		if (!w::number(id, v, speed, lo, hi, format, unit))
			return false;
		value = (float)v;
		return true;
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
		return ImGui::GetIO().WantTextInput || _markdown_field.focused() || _slide_notes_field.focused() || _code_field.focused() || _script_field.focused() || _link_manager->doc_field.focused() || (_in_place && _inline_field.focused());
	}

	// ---- Visible, locked ----

	// Icon of the visibility in the lists, crossed out when hidden
	static void draw_eye(ImDrawList* dl, const ImVec2& c, float r, ImU32 color, bool open)
	{
		dl->PathArcTo(ImVec2(c.x, c.y + r * 0.75f), r * 1.25f, -2.5f, -0.64f, 12);
		dl->PathArcTo(ImVec2(c.x, c.y - r * 0.75f), r * 1.25f, 0.64f, 2.5f, 12);
		dl->PathStroke(color, ImDrawFlags_Closed, 1.3f);
		if (open)
			dl->AddCircleFilled(c, r * 0.33f, color);
		else
			dl->AddLine(ImVec2(c.x - r * 0.8f, c.y + r * 0.8f), ImVec2(c.x + r * 0.8f, c.y - r * 0.8f), color, 1.5f);
	}

	// Icon of the lock in the lists
	static void draw_padlock(ImDrawList* dl, const ImVec2& c, float r, ImU32 color, bool closed)
	{
		dl->AddRectFilled(ImVec2(c.x - r * 0.7f, c.y - r * 0.1f), ImVec2(c.x + r * 0.7f, c.y + r * 0.9f), color, r * 0.15f);
		const float x = closed ? c.x : c.x + r * 0.55f;			// open: the shackle aside
		dl->PathArcTo(ImVec2(x, c.y - r * 0.4f), r * 0.42f, -3.14159265f, 0.0f, 10);
		if (closed)
			dl->PathLineTo(ImVec2(x + r * 0.42f, c.y));
		dl->PathLineTo(ImVec2(x + r * 0.42f, c.y - r * (closed ? 0.0f : 0.4f)));
		dl->PathStroke(color, ImDrawFlags_None, 1.5f);
		dl->AddLine(ImVec2(x - r * 0.42f, c.y - r * 0.4f), ImVec2(x - r * 0.42f, c.y), color, 1.5f);
	}

	bool App::row_flags(bool& visible, bool& locked)
	{
		const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
		const bool row = ImGui::IsMouseHoveringRect(a, b);
		const float size = ImGui::GetTextLineHeight();
		const ImVec2 after = ImGui::GetCursorScreenPos();
		bool changed = false;
		for (int k = 0; k < 2; k++)
		{
			// in the usual state, only under the mouse
			const bool usual = k == 0 ? visible : !locked;
			const ImVec2 at(b.x - size * (k == 0 ? 2.3f : 1.1f), (a.y + b.y - size) * 0.5f);
			ImGui::SetCursorScreenPos(at);
			ImGui::PushID(k);
			if (ImGui::InvisibleButton("##flag", ImVec2(size, size)))
				(k == 0 ? visible : locked) ^= true, changed = true;
			const bool hovered = ImGui::IsItemHovered();
			if (hovered)
				ImGui::SetTooltip("%s", TR(k == 0 ? "PROP_VISIBLE_TIP" : "PROP_LOCKED_TIP"));
			ImGui::PopID();
			if (usual && !row)
				continue;
			const ImU32 color = ImGui::GetColorU32(usual && !hovered ? ImGuiCol_TextDisabled : ImGuiCol_Text);
			const ImVec2 c(at.x + size * 0.5f, at.y + size * 0.5f);
			k == 0 ? draw_eye(ImGui::GetWindowDrawList(), c, size * 0.42f, color, visible) : draw_padlock(ImGui::GetWindowDrawList(), c, size * 0.42f, color, locked);
		}
		ImGui::SetCursorScreenPos(after);
		ImGui::Dummy(ImVec2(0.0f, 0.0f));
		ImGui::SetCursorScreenPos(after);
		if (changed)
			touch();
		return changed;
	}

	void App::lock_rows(bool& visible, bool& locked)
	{
		label_row("PROP_VISIBLE");
		if (ImGui::Checkbox("##visible", &visible))
			touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_VISIBLE_TIP"));
		label_row("PROP_LOCKED");
		if (ImGui::Checkbox("##locked", &locked))
			touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_LOCKED_TIP"));
	}

	// ---- Panel ----

	void App::editor_panel()
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->WorkPos);
		const float height = vp->WorkSize.y - log_dock_height();
		ImGui::SetNextWindowSize(ImVec2(_panel_width, height), ImGuiCond_Appearing);
		ImGui::SetNextWindowSizeConstraints(ImVec2(220.0f, height), ImVec2(vp->WorkSize.x * 0.5f, height));
		if (!ImGui::Begin("###editor", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse))
		{
			ImGui::End();
			return;
		}
		_panel_width = ImGui::GetWindowWidth();
		auto& slides = _presentation.slides;
		const bool has_slide = _slide >= 0 && _slide < (int)slides.size();
		// framing needs the places of the slides after the change
		auto frame_slide = [&] {
			_layout = view::Layout::compute(_presentation);
			if (_slide >= 0)
				go_to(_slide, -1);
		};

		// slides
		ImGui::SeparatorText(TR("PROP_SLIDES"));
		if (ImGui::Button(TR("BTN_ADD")))
			_open_library = true;
		ImGui::BeginDisabled(!has_slide);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DUPLICATE")))
			duplicate_slide(), frame_slide();
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE")))
			delete_slide(), frame_slide();
		ImGui::SameLine();
		if (ImGui::ArrowButton("##slide_up", ImGuiDir_Up))
			move_slide(_slide, _slide - 1), frame_slide();
		ImGui::SameLine();
		if (ImGui::ArrowButton("##slide_down", ImGuiDir_Down))
			move_slide(_slide, _slide + 1), frame_slide();
		ImGui::EndDisabled();

		if (ImGui::BeginChild("##slides", ImVec2(0.0f, ImGui::GetContentRegionAvail().y * 0.3f), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY))
			slide_list();
		ImGui::EndChild();

		if (_slide < 0 || _slide >= (int)slides.size())
		{
			ImGui::TextDisabled("%s", TR("MSG_SELECT_SLIDE"));
			ImGui::End();
			return;
		}
		model::Slide& slide = slides[_slide];
		// widgets of the slide, in navigation order
		ImGui::SeparatorText(TR("PANEL_WIDGETS"));
		ImGui::BeginDisabled(slide.locked);
		if (ImGui::Button(TR("BTN_ADD_TEXT")))
			add_widget(model::WidgetType::Text);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_ADD_IMAGE")))
			add_widget(model::WidgetType::Image);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_ADD_CODE")))
			add_widget(model::WidgetType::Code);
		if (ImGui::Button(TR("BTN_ADD_SHAPE")))
			ImGui::OpenPopup("##shapes");
		if (ImGui::BeginPopup("##shapes"))
		{
			model::ShapeWidget::Kind kind = model::ShapeWidget::Kind::Freehand;
			if (shape_grid(kind))
			{
				add_widget(model::WidgetType::Shape, kind);
				ImGui::CloseCurrentPopup();
			}
			ImGui::Separator();
			// the free shapes are drawn on the slide
			if (ImGui::MenuItem(TR("SHAPE_POLYGON")))
				set_tool(Tool::Polygon);
			if (ImGui::MenuItem(TR("SHAPE_CURVE")))
				set_tool(Tool::Curve);
			if (ImGui::MenuItem(TR("SHAPE_PEN")))
				set_tool(Tool::Pen);
			if (ImGui::MenuItem(TR("SHAPE_CONNECTOR")))
				set_tool(Tool::Connector);
			ImGui::EndPopup();
		}
		// every other widget is in the library
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_ADD_WIDGET")))
			_show_widgets = true;
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_ADD_WIDGET_TIP"));
		// the pen: on, a drag on a slide draws
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(_tool == Tool::Pen ? ImGuiCol_ButtonActive : ImGuiCol_Button));
		if (ImGui::Button(TR("BTN_PEN")))
			set_tool(_tool == Tool::Pen ? Tool::None : Tool::Pen);
		ImGui::PopStyleColor();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_PEN_TIP"));
		if (_tool == Tool::Connector)
			ImGui::TextWrapped("%s", TR("CONNECTOR_HELP"));
		else if (_tool == Tool::Join)
			ImGui::TextWrapped("%s", TR("JOIN_HELP"));
		else if (_tool != Tool::None)
		{
			ImGui::SameLine();
			color_edit("##pen_color", _pen_color, ImGuiColorEditFlags_NoInputs);
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4.0f);
			ImGui::DragFloat("##pen_width", &_pen_width, 0.2f, 1.0f, 200.0f, "%.0f");
			ImGui::TextWrapped("%s", TR(_tool == Tool::Pen ? "BTN_PEN_TIP" : "PATH_HELP"));
		}
		auto& widgets = slide.widgets;
		ImGui::EndDisabled();
		const bool has_widget = _widget >= 0 && _widget < (int)widgets.size() && !slide.locked;
		ImGui::BeginDisabled(!has_widget);
		if (ImGui::Button(TR("BTN_DUPLICATE##widget")))
			duplicate_selection();
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE##widget")))
			delete_selection();
		ImGui::SameLine();
		if (ImGui::ArrowButton("##widget_up", ImGuiDir_Up))
			order_selection(Order::Backward);
		ImGui::SameLine();
		if (ImGui::ArrowButton("##widget_down", ImGuiDir_Down))
			order_selection(Order::Forward);
		ImGui::EndDisabled();

		int from = -1, to = -1;
		const std::vector<int> selected = selection();
		if (ImGui::BeginChild("##widgets", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
		{
			const bool reveal = _editor->widget_list_reveal || _editor->widget_list_slide != _slide || _editor->widget_list_selection != _widget;
			_editor->widget_list_reveal = false;
			_editor->widget_list_slide = _slide;
			_editor->widget_list_selection = _widget;
			for (int i = 0; i < (int)widgets.size(); i++)
			{
				const std::string label = std::to_string(i + 1) + "  " + widget_label(*widgets[i]) + "##w" + std::to_string(i);
				// a widget that is not a step of the talk is greyed
				const bool step = widgets[i]->focusable && widgets[i]->visible;
				ImGui::SetNextItemAllowOverlap();
				if (!step)
					ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				if (ImGui::Selectable(label.c_str(), std::find(selected.begin(), selected.end(), i) != selected.end()))
				{
					if (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift)
						toggle_selected(_slide, i);
					else
						go_to(_slide, i);
					_show_widget = true;
				}
				if (reveal && i == _widget)
					ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY | ImGuiScrollFlags_NoScrollParent);
				reorder_row("EVISTO_WIDGET", i, from, to);
				if (!step)
				{
					ImGui::PopStyleColor();
					if (ImGui::IsItemHovered() && !widgets[i]->focusable)
						ImGui::SetTooltip("%s", TR("PROP_FOCUSABLE_OFF"));
				}
				ImGui::PushID(i);
				const bool visible = widgets[i]->visible;
				row_flags(widgets[i]->visible, widgets[i]->locked);
				if (widgets[i]->visible != visible)
					widgets[i]->set_visibility(widgets[i]->visible);
				ImGui::PopID();
			}
		}
		ImGui::EndChild();
		if (from >= 0)
			move_widget(from, to);
		ImGui::End();
	}

	bool App::reorder_row(const char* type, int index, int& from, int& to)
	{
		if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip))
		{
			ImGui::SetDragDropPayload(type, &index, sizeof(index));
			ImGui::EndDragDropSource();
		}
		if (!ImGui::BeginDragDropTarget())
			return false;
		bool dropped = false;
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(type, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect))
		{
			// a line above or below the row, where the dragged one would go
			const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
			const bool below = ImGui::GetIO().MousePos.y > (a.y + b.y) * 0.5f;
			const float y = below ? b.y : a.y;
			ImGui::GetWindowDrawList()->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), selection_color, 2.0f);
			if (payload->IsDelivery())
			{
				from = *(const int*)payload->Data;
				to = index + (below ? 1 : 0);
				if (to > from)
					to--;									// its own place closes
				dropped = true;
			}
		}
		ImGui::EndDragDropTarget();
		return dropped;
	}

	void App::slide_list()
	{
		auto& slides = _presentation.slides;
		const float thumb = (float)_prefs.thumbnail_size, text_h = ImGui::GetTextLineHeight();
		const bool pictures = thumb >= 16.0f;
		const bool reveal = _editor->slide_list_reveal || _editor->slide_list_selection != _slide;
		_editor->slide_list_reveal = false;
		_editor->slide_list_selection = _slide;
		int from = -1, to = -1;
		ImDrawList* dl = ImGui::GetWindowDrawList();
		for (int i = 0; i < (int)slides.size(); i++)
		{
			ImGui::PushID(i);
			const ImVec2 at = ImGui::GetCursorScreenPos();
			const float row = pictures ? thumb : text_h;
			ImGui::SetNextItemAllowOverlap();
			if (ImGui::Selectable("##slide", i == _slide, ImGuiSelectableFlags_None, ImVec2(0.0f, row)))
				go_to(i, -1);
			if (reveal && i == _slide)
				ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY | ImGuiScrollFlags_NoScrollParent);
			const bool visible = ImGui::IsItemVisible();
			reorder_row("EVISTO_SLIDE", i, from, to);
			row_flags(slides[i].visible, slides[i].locked);
			if (visible)
			{
				float x = at.x;
				if (pictures && i < (int)_layout.centers.size())
				{
					const ImVec2 a(at.x, at.y), b(at.x + thumb, at.y + thumb);
					view::Camera cam;
					cam.set_viewport(a, ImVec2(thumb, thumb));
					cam.set(_layout.real_view(i, cam.fit(_layout.slide_min(i), _layout.slide_max(i), 0.02f)));
					dl->PushClipRect(a, b, true);
					dl->AddRectFilled(a, b, to_imgui(_prefs.background));
					// without the pieces of the links that pass by
					std::vector<view::Join> joins;
					joins.swap(_layout.joins);
					_renderer.draw(dl, cam, _layout, _presentation, _textures, _prefs.background, false);
					joins.swap(_layout.joins);
					dl->PopClipRect();
					x = b.x + ImGui::GetStyle().ItemSpacing.x;
				}
				const std::string label = std::to_string(i + 1) + "  " + (slides[i].title.empty() ? TR("SLIDE_NO_TITLE") : slides[i].title);
				dl->AddText(ImVec2(x, at.y + (row - text_h) * 0.5f), ImGui::GetColorU32(slides[i].visible ? ImGuiCol_Text : ImGuiCol_TextDisabled), label.c_str());
			}
			ImGui::PopID();
		}
		// a drag near the top or the bottom of the list scrolls it
		const ImGuiPayload* payload = ImGui::GetDragDropPayload();
		if (payload && payload->IsDataType("EVISTO_SLIDE"))
		{
			const float y = ImGui::GetIO().MousePos.y, top = ImGui::GetWindowPos().y, bottom = top + ImGui::GetWindowHeight();
			const float speed = ImGui::GetIO().DeltaTime * 400.0f;
			if (y < top + text_h)
				ImGui::SetScrollY(ImGui::GetScrollY() - speed);
			else if (y > bottom - text_h)
				ImGui::SetScrollY(ImGui::GetScrollY() + speed);
		}
		if (from >= 0)
		{
			move_slide(from, to);
			_layout = view::Layout::compute(_presentation);
			go_to(_slide, -1);
		}
	}

	// ---- Widget window ----

	void App::widget_window()
	{
		if (!_show_widget)
			return;
		model::Widget* widget = selected_widget();
		model::Slide* slide = _slide >= 0 && _slide < (int)_presentation.slides.size() ? &_presentation.slides[_slide] : nullptr;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		if (_prefs.widget_docked)
		{
			// the panel stays without a selection, so that the view keeps its place; its left edge resizes it
			const float width = widget_dock_width();
			ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - width, vp->WorkPos.y));
			ImGui::SetNextWindowSize(ImVec2(width, vp->WorkSize.y - log_dock_height()));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
			ImGui::Begin("###widget_dock", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
				| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar
				| ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
			ImGui::PopStyleVar();
			const ImVec2 start = ImGui::GetCursorScreenPos();
			ImGui::SetCursorScreenPos(ImVec2(ImGui::GetWindowPos().x, start.y));
			ImGui::InvisibleButton("##splitter", ImVec2(ImGui::GetStyle().WindowPadding.x, ImGui::GetContentRegionAvail().y));
			if (ImGui::IsItemHovered() || ImGui::IsItemActive())
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
			if (ImGui::IsItemActive() && !ImGui::IsItemActivated())
				_prefs.widget_width = std::clamp(width - ImGui::GetIO().MouseDelta.x, 260.0f, std::max(260.0f, vp->WorkSize.x * 0.4f));
			if (ImGui::IsItemDeactivated())
				save_preferences();
			ImGui::SetCursorScreenPos(start);
			widget_header(true);
			ImGui::Separator();
			if (ImGui::BeginChild("##properties"))
			{
				if (widget)
					widget_properties(*widget);
				else if (slide)
					slide_properties(*slide);
				else
					presentation_properties();
			}
			ImGui::EndChild();
			ImGui::End();
			return;
		}
		ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 20.0f, vp->WorkPos.y + 20.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
		ImGui::SetNextWindowSize(ImVec2(440.0f, 560.0f), ImGuiCond_FirstUseEver);
		const std::string title = properties_title() + "###widget";
		if (ImGui::Begin(title.c_str(), &_show_widget))
		{
			widget_header(false);
			if (widget)
				widget_properties(*widget);
			else if (slide)
				slide_properties(*slide);
			else
				presentation_properties();
		}
		ImGui::End();
	}

	float App::widget_dock_width() const
	{
		if (!_editing || !_show_widget || !_prefs.widget_docked || _presenting)
			return 0.0f;
		return std::min(_prefs.widget_width, ImGui::GetMainViewport()->WorkSize.x * 0.4f);
	}

	std::string App::properties_title()
	{
		if (const model::Widget* widget = selected_widget())
			return std::string(TR("DLG_WIDGET")) + " - " + TR(type_key(widget->type()));
		return _slide < 0 ? std::string(TR("DLG_PROPERTIES")) : std::string(TR("DLG_SLIDE")) + " " + std::to_string(_slide + 1);
	}

	void App::toggle_properties()
	{
		_show_widget = !(_editing && _show_widget);
		if (_show_widget)
			_editing = true;
	}

	bool App::slide_place_rows(model::Slide& slide)
	{
		bool changed = false;
		if (!slide.is_free(_presentation.layout) && (_presentation.layout == model::LayoutKind::Tree || _presentation.layout == model::LayoutKind::Nested) && &slide != &_presentation.slides[0])
		{
			label_row("PROP_LEVEL");
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::InputInt("##level", &slide.level))
				slide.level = std::clamp(slide.level, 1, 20), changed = true;
			ImGui::SetItemTooltip("%s", TR("PROP_LEVEL_TIP"));
		}
		label_row("PROP_ANGLE");
		changed |= number("##slide_angle", slide.angle, 0.5f, -360.0, 360.0, "%.1f \xC2\xB0");
		float percent = slide.scale * 100.0f;
		label_row("PROP_SLIDE_SCALE");
		if (number("##slide_scale", percent, 1.0f, model::Slide::min_scale * 100.0, model::Slide::max_scale * 100.0, "%.0f %%"))
			slide.scale = percent / 100.0f, changed = true;
		return changed;
	}

	bool App::property_section(const char* label, bool& open)
	{
		ImGui::SetNextItemOpen(open, ImGuiCond_Always);
		const bool shown = ImGui::CollapsingHeader(label);
		if (shown != open)
		{
			open = shown;
			save_preferences();
		}
		return shown;
	}

	void App::slide_properties(model::Slide& slide)
	{
		if (property_section(TR("PROP_SECTION_PLACEMENT###slide_placement"), _prefs.slide_sections.placement) && w::begin_form("##slide_placement", label_column()))
		{
			ImGui::BeginDisabled(slide.locked);
			const int index = (int)(&slide - _presentation.slides.data());
			label_row("PROP_PLACEMENT");
			const char* placements[] = { TR("PROP_PLACEMENT_LINKED"), TR("LAYOUT_FREE") };
			int placement = slide.free_placement ? 1 : 0;
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::BeginDisabled(_presentation.layout == model::LayoutKind::Free);
			if (ImGui::Combo("##placement", &placement, placements, IM_ARRAYSIZE(placements)))
			{
				if (placement == 1)
				{
					// Start at the position and size computed by the previous layout.
					const view::Layout current = view::Layout::compute(_presentation);
					slide.x = current.centers[index].x, slide.y = current.centers[index].y;
					slide.scale = std::clamp(current.scales[index], model::Slide::min_scale, model::Slide::max_scale);
					slide.angle = current.turns[index] * 180.0f / pi;
					slide.placed = true;
				}
				slide.free_placement = placement == 1;
				touch();
			}
			ImGui::EndDisabled();
			if (slide.is_free(_presentation.layout))
			{
				float x = slide.x, y = slide.y;
				if (!slide.placed && index < (int)_layout.centers.size())
					x = _layout.centers[index].x, y = _layout.centers[index].y;
				w::row("X");
				bool changed = number("##x", x, 1.0f, -1e6, 1e6);
				w::row("Y");
				changed |= number("##y", y, 1.0f, -1e6, 1e6);
				if (changed)
					slide.x = x, slide.y = y, slide.placed = true, touch();
			}
			if (!slide.is_free(_presentation.layout) && _presentation.layout == model::LayoutKind::Star)
			{
				label_row("PROP_CENTER");
				if (ImGui::Checkbox("##center", &slide.center))
					touch();
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PROP_CENTER_TIP"));
			}
			if (slide_place_rows(slide))
				touch();
			ImGui::EndDisabled();
			w::end_form();
		}

		if (property_section(TR("PROP_SECTION_BEHAVIOR###slide_behavior"), _prefs.slide_sections.behavior) && w::begin_form("##slide_behavior", label_column()))
		{
			lock_rows(slide.visible, slide.locked);
			ImGui::BeginDisabled(slide.locked);
			label_row("PROP_STILL");
			if (ImGui::Checkbox("##still", &slide.still))
				touch();
			label_row("PROP_TRANSITION");
			if (transition_combo("##transition", slide.transition, true))
				touch();
			label_row("PROP_OPENS");
			if (opens_row(slide.opens))
				touch();
			if (join_rows(slide))
				touch();
			ImGui::EndDisabled();
			w::end_form();
		}

		if (property_section(TR("PROP_SECTION_PARAMETERS###slide_parameters"), _prefs.slide_sections.parameters) && w::begin_form("##slide_parameters", label_column()))
		{
			ImGui::BeginDisabled(slide.locked);
			label_row("PROP_TITLE");
			if (w::input("##title", slide.title, TR("PROP_SLIDE_TITLE_HINT")))
				touch();
			label_row("PROP_NOTES");
			const float height = std::max(ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing(), ImGui::GetTextLineHeight() * 8.0f);
			if (_slide_notes_field.edit("##notes", slide.notes, ImVec2(-1.0f, height), &_checker, false))
				touch();
			ImGui::EndDisabled();
			w::end_form();
		}

	}

	void App::widget_header(bool docked)
	{
		if (docked)
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(properties_title().c_str());
			ImGui::SameLine();
		}
		// right: the arrow docks the properties on the right or frees them; the docked panel has its close button
		const float size = ImGui::GetFrameHeight();
		const float right = size + (docked ? size + ImGui::GetStyle().ItemSpacing.x : 0.0f);
		ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - right));
		if (ImGui::ArrowButton("##dock", docked ? ImGuiDir_Left : ImGuiDir_Right))
		{
			_prefs.widget_docked = !docked;
			save_preferences();
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR(docked ? "WIDGET_FREE" : "WIDGET_DOCK"));
		if (docked)
		{
			ImGui::SameLine();
			const float pad = (size - ImGui::GetFontSize()) * 0.5f;
			const ImVec2 at = ImGui::GetCursorScreenPos();
			if (ImGui::CloseButton(ImGui::GetID("##close"), ImVec2(at.x + pad, at.y + pad)))
				_show_widget = false;
			ImGui::SetItemTooltip("%s", TR("BTN_CLOSE"));
			ImGui::Dummy(ImVec2(size, size));
		}
	}

	// Properties of the selected widget: its placement, behaviour and type-specific parameters
	static bool truth_table_rows(model::TruthTableWidget& table)
	{
		const int ni = (int)table.inputs.size(), no = (int)table.outputs.size();
		const bool custom = table.op == model::TruthTableWidget::custom;
		bool changed = false;
		const float column_width = std::max(ImGui::GetFrameHeight(), ImGui::GetContentRegionAvail().x / (ni + no) - ImGui::GetStyle().CellPadding.x * 2.0f);
		if (ImGui::BeginTable("##truth_rows", ni + no, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit,
			ImVec2(0, ImGui::GetFrameHeightWithSpacing() * std::min(table.row_count() + 2, 12))))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			for (int i = 0; i < ni; i++) ImGui::TableSetupColumn(table.input_name(i).c_str(), ImGuiTableColumnFlags_WidthFixed, column_width);
			for (int i = 0; i < no; i++) ImGui::TableSetupColumn(table.output_name(i).c_str(), ImGuiTableColumnFlags_WidthFixed, column_width);
			ImGui::TableHeadersRow();
			for (int row = 0; row < table.row_count(); row++)
			{
				ImGui::PushID(row);
				ImGui::TableNextRow();
				if (row == table.active_row) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImGuiCol_Header));
				for (int i = 0; i < ni; i++)
				{
					ImGui::TableSetColumnIndex(i);
					ImGui::Text("%d", (row >> (ni - i - 1)) & 1);
				}
				for (int i = 0; i < no; i++)
				{
					ImGui::TableSetColumnIndex(ni + i);
					bool value = (table.result(row) >> i) & 1;
					if (custom)
					{
						ImGui::PushID(i);
						if (ImGui::Checkbox("##bit", &value)) table.rows[row] ^= 1 << i, changed = true;
						ImGui::PopID();
					}
					else ImGui::Text("%d", (int)value);
				}
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		return changed;
	}

	void App::widget_properties(model::Widget& selected)
	{
		if (const int count = (int)selection().size(); count > 1)
			ImGui::TextWrapped("%s", i18n::fmt(TR("MSG_WIDGETS_SELECTED"), count).c_str());
		model::Widget* widget = &selected;
		if (property_section(TR("PROP_SECTION_PLACEMENT###widget_placement"), _prefs.widget_sections.placement) && w::begin_form("##frame", label_column()))
		{
			model::Rect& f = widget->frame;
			ImGui::BeginDisabled(is_locked(_slide, _widget));
			ImGui::BeginDisabled(model::is_connector(*widget));		// its ends decide
			w::row("X");
			if (number("##x", f.x, 1.0f, -1e5, 1e5)) touch();
			w::row("Y");
			if (number("##y", f.y, 1.0f, -1e5, 1e5)) touch();
			label_row("PROP_WIDTH");
			if (number("##w", f.w, 1.0f, min_widget_size, 1e5)) touch();
			label_row("PROP_HEIGHT");
			if (number("##h", f.h, 1.0f, min_widget_size, 1e5)) touch();
			label_row("PROP_ANGLE");
			if (number("##angle", widget->angle, 0.5f, -180.0, 180.0, "%.1f", "Â°"))
				touch();
			ImGui::EndDisabled();
			ImGui::EndDisabled();
			w::end_form();
		}

		if (property_section(TR("PROP_SECTION_BEHAVIOR###widget_behavior"), _prefs.widget_sections.behavior) && w::begin_form("##behavior", label_column()))
		{
			auto condition = [&](const char* key, std::string& value) {
				ImGui::PushID(key);
				label_row(key);
				ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
				bool changed = w::input("##condition", value, "on");
				ImGui::SameLine();
				changed |= channel_picker(_channels->fields(), value);
				if (changed) touch();
				ImGui::PopID();
			};
			condition("PROP_WIDGET_VISIBLE", widget->visible_if);
			condition("PROP_ENABLED_IF", widget->enabled_if);
			label_row("PROP_LOCKED");
			if (ImGui::Checkbox("##locked", &widget->locked)) touch();
			ImGui::BeginDisabled(is_locked(_slide, _widget));
			label_row("PROP_MIRROR_PORTS");
			if (ImGui::Checkbox("##mirror_ports", &widget->mirror_ports)) touch();
			// Alt+click during the talk, and the tooltip
			label_row("PROP_LINK");
			int kind = (int)widget->link;
			static const char* const link_keys[] = { "LINK_NONE", "LINK_URL", "LINK_FILE", "LINK_COMMAND", "LINK_PRESENTATION", "LINK_ACTION" };
			if (w::combo("##link", 6, [](int i) { return TR(link_keys[i]); }, kind))
			{
				widget->link = (model::LinkKind)kind;
				touch();
			}
			ImGui::SetItemTooltip("%s", TR("PROP_LINK_TIP"));
			if (widget->link != model::LinkKind::None)
			{
				label_row("PROP_TARGET");
				const char* hint = widget->link == model::LinkKind::Url ? "https://..." : widget->link == model::LinkKind::File ? TR("LINK_FILE_HINT")
					: widget->link == model::LinkKind::Action ? TR("LINK_ACTION_HINT") : TR("LINK_COMMAND_HINT");
				if (widget->link == model::LinkKind::Presentation)
				{
					if (opens_row(widget->target))
						touch();
				}
				else if (widget->link == model::LinkKind::File)
				{
					ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("...").x - ImGui::GetStyle().FramePadding.x * 2.0f - ImGui::GetStyle().ItemSpacing.x);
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
			label_row("PROP_TOOLTIP");
			if (w::input("##tooltip", widget->tooltip, TR("PROP_TOOLTIP_HINT")))
				touch();
			label_row("PROP_TRANSITION");
			if (transition_combo("##widget_transition", widget->transition, true))
				touch();
			label_row("PROP_APPEAR");
			const char* appears[] = { TR("APPEAR_NONE"), TR("APPEAR_FADE"), TR("APPEAR_RISE"), TR("APPEAR_LEFT"), TR("APPEAR_RIGHT"),
				TR("APPEAR_ZOOM"), TR("APPEAR_POP") };
			int appear = (int)widget->appear;
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::Combo("##appear", &appear, appears, IM_ARRAYSIZE(appears)))
			{
				widget->appear = (model::Appear)appear;
				widget->appear_start = opening_clock();			// played here at once
				touch();
			}
			ImGui::SetItemTooltip("%s", TR("PROP_APPEAR_TIP"));
			if (widget->appear != model::Appear::None)
			{
				label_row("PROP_APPEAR_DURATION");
				double duration = widget->appear_duration;
				if (w::number("##appear_duration", duration, 0.01f, 0.05, 10.0, "%.2f s"))
					widget->appear_duration = (float)duration, widget->appear_start = opening_clock(), touch();
			}
			label_row("PROP_FOCUSABLE");
			if (ImGui::Checkbox("##focusable", &widget->focusable))
				touch();
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("PROP_FOCUSABLE_TIP"));
			if (widget->focusable)
			{
				label_row("PROP_OWN_HIGHLIGHT");
				if (ImGui::Checkbox("##own_highlight", &widget->own_highlight))
				{
					if (widget->own_highlight)					// starts from what is seen
						widget->highlight = _presentation.highlight;
					touch();
				}
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PROP_OWN_HIGHLIGHT_TIP"));
				if (widget->own_highlight && highlight_rows(widget->highlight))
					touch();
			}
			ImGui::EndDisabled();
			w::end_form();
		}

		if (property_section(TR("PROP_SECTION_PARAMETERS###widget_parameters"), _prefs.widget_sections.parameters) && w::begin_form("##parameters", label_column()))
		{
			ImGui::BeginDisabled(is_locked(_slide, _widget));
			// a widget from a widget file: its name, and its guide when it has one
			if (widget->plugin.type == json::Value::Object)
			{
				const model::PluginInfo info = model::PluginInfo::from_json(widget->plugin);
				label_row("PROP_PLUGIN");
				const std::string name = model::PluginInfo::pick(info.name, i18n::current());
				ImGui::TextUnformatted(name.empty() ? "-" : name.c_str());
				if (!model::PluginInfo::pick(info.guide, i18n::current()).empty())
				{
					ImGui::SameLine();
					if (ImGui::SmallButton(TR("WDG_GUIDE")))
						show_plugin_guide(info);
				}
			}

			bool split = false;
			switch (widget->type())
			{
			case model::WidgetType::Text:
			{
				auto& t = static_cast<model::TextWidget&>(*widget);
				label_row("PROP_TEXT");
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
				style_rows(t);
				// the look of a styled text is the one of its style: a change goes to all its texts
				auto restyle = [&] { _presentation.update_style(t); touch(); };
				label_row("PROP_FONT");
				if (w::combo("##font", view::FontCache::available(_presentation), t.font, TR("FONT_DEFAULT")))
					restyle();
				label_row("PROP_SIZE");
				if (number("##size", t.size, 0.5f, 1.0, 5000.0, "%.1f")) restyle();
				label_row("PROP_COLOR");
				if (color_edit("##color", t.color)) restyle();
				const std::vector<std::string> aligns = { TR("ALIGN_LEFT"), TR("ALIGN_CENTER"), TR("ALIGN_RIGHT") };
				int align = (int)t.align;
				label_row("PROP_ALIGN");
				if (w::combo("##align", aligns, align) && align >= 0)
					t.align = (model::TextWidget::Align)align, restyle();
				break;
			}
			case model::WidgetType::Image:
			{
				auto& img = static_cast<model::ImageWidget&>(*widget);
				label_row("PROP_FILE");
				if (path_button("image", img.file)) open_media_library(true, &img);
				if (!img.pdf.empty())
				{
					label_row("PROP_PDF_PAGE");
					const int pages = pdf_pages(img.pdf);
					double page = img.page;
					const std::string format = "%.0f / " + std::to_string(pages);
					if (w::number("##pdf_page", page, 0.1f, 1.0, std::max(pages, 1), format.c_str()))
						set_pdf_page(img, (int)page);
				}
				if (background_rows(img.background)) touch();
				label_row("PROP_CROP");
				if (ImGui::DragFloat4("##crop", &img.crop.x, 0.002f, 0.0f, 1.0f, "%.3f")) touch();
				label_row("PROP_ROTATION");
				if (number("##rotation", img.rotation, 0.5f, -360.0, 360.0, "%.1f", "deg")) touch();
				const char* corner_keys[4] = { "CORNER_TOP_LEFT", "CORNER_TOP_RIGHT", "CORNER_BOTTOM_RIGHT", "CORNER_BOTTOM_LEFT" };
				for (int i = 0; i < 4; i++)
				{
					label_row(corner_keys[i]);
					if (ImGui::DragFloat2(("##corner" + std::to_string(i)).c_str(), &img.corners[i].x, 0.002f, -1.0f, 1.0f, "%.3f")) touch();
				}
				w::row("");
				if (ImGui::Button(TR("BTN_RESET_PERSPECTIVE")))
					img.corners = {}, touch();
				break;
			}
			case model::WidgetType::Shape:
			{
				auto& s = static_cast<model::ShapeWidget&>(*widget);
				using Kind = model::ShapeWidget::Kind;
				label_row("PROP_SHAPE");
				ImGui::SetNextItemWidth(-FLT_MIN);
				// a free shape keeps its kind: its points make no other shape
				ImGui::BeginDisabled(s.kind == Kind::Freehand || s.kind == Kind::Connector);
				if (ImGui::BeginCombo("##shape_kind", TR(shape_key(s.kind).c_str()), ImGuiComboFlags_HeightLargest))
				{
					Kind kind = s.kind;
					if (shape_grid(kind) && kind != s.kind)
						s.set_kind(kind), touch();
					ImGui::EndCombo();
				}
				ImGui::EndDisabled();
				if (can_convert(s))
				{
					w::row("");
					if (ImGui::Button(TR("BTN_TO_POINTS"), ImVec2(-FLT_MIN, 0.0f)))
						convert_to_points(s);
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("BTN_TO_POINTS_TIP"));
				}
				if (s.kind == Kind::RegularPolygon || s.kind == Kind::Star)
				{
					label_row(s.kind == Kind::Star ? "PROP_BRANCHES" : "PROP_SIDES");
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::SliderInt("##sides", &s.sides, 3, 24, "%d", ImGuiSliderFlags_AlwaysClamp)) touch();
				}
				const bool has_ratio = s.kind == Kind::Triangle || s.kind == Kind::Parallelogram || s.kind == Kind::Trapezoid || s.kind == Kind::Star
					|| s.kind == Kind::Cross || s.kind == Kind::BlockArrow || s.kind == Kind::BlockDoubleArrow || s.kind == Kind::Chevron
					|| s.kind == Kind::Bubble || s.kind == Kind::Cylinder;
				if (has_ratio)
				{
					label_row("PROP_RATIO");
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::SliderFloat("##ratio", &s.ratio, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) touch();
				}
				if (s.kind == Kind::Freehand)
				{
					bool changed = false;
					label_row("PROP_POINTS");
					bool points = edited_points() != nullptr;
					if (ImGui::Checkbox("##points", &points))
						edit_points(points);
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("POINTS_HELP"));
					label_row("PROP_CLOSED");
					changed |= ImGui::Checkbox("##closed", &s.closed);
					label_row("PROP_SMOOTH");
					changed |= ImGui::Checkbox("##smooth", &s.smooth);
					if (changed)
					{
						const model::Rect f = s.frame;
						fit_points(s, ImVec2(f.x + f.w * 0.5f, f.y + f.h * 0.5f), local_points(s));
						touch();
					}
				}
				if (s.is_closed())
				{
					label_row("PROP_SHAPE_TEXT");
					if (_markdown_field.edit("##shape_text", s.text, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 4.0f), &_checker, false)) touch();
					if (!s.text.empty())
					{
						label_row("PROP_SIZE");
						if (number("##text_size", s.text_size, 0.5f, 1.0, 5000.0, "%.1f")) touch();
						label_row("PROP_TEXT_COLOR");
						if (color_edit("##text_color", s.text_color)) touch();
					}
				}
				if (s.is_closed())
				{
					label_row("PROP_FILL");
					if (color_edit("##fill", s.fill)) touch();
				}
				label_row("PROP_STROKE");
				if (color_edit("##stroke", s.stroke)) touch();
				label_row("PROP_STROKE_WIDTH");
				if (number("##stroke_width", s.stroke_width, 0.2f, 0.0, 500.0, "%.1f")) touch();
				label_row("PROP_DASH");
				const char* dashes[] = { TR("DASH_SOLID"), TR("DASH_DASHED"), TR("DASH_DOTTED") };
				int dash = (int)s.dash;
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::Combo("##dash", &dash, dashes, IM_ARRAYSIZE(dashes)))
					s.dash = (model::ShapeWidget::Dash)dash, touch();
				if (s.kind == Kind::Connector)
				{
					label_row("PROP_ROUTE");
					const std::vector<std::string> routes = { TR("ROUTE_STRAIGHT"), TR("ROUTE_ELBOW"), TR("ROUTE_CURVE") };
					int route = (int)s.route;
					if (w::combo("##route", routes, route))
						s.route = (model::ShapeWidget::Route)route, touch();
				}
				if (s.has_heads())
				{
					const std::vector<std::string> names = { TR("HEAD_NONE"), TR("HEAD_TRIANGLE"), TR("HEAD_STEALTH"), TR("HEAD_OPEN"), TR("HEAD_CIRCLE"), TR("HEAD_DIAMOND"), TR("HEAD_BAR") };
					bool changed = false;
					for (int i = 0; i < 2; i++)
					{
						label_row(i == 0 ? "PROP_HEAD_START" : "PROP_HEAD_END");
						int head = (int)s.heads[i];
						if (w::combo(i == 0 ? "##head0" : "##head1", names, head))
							s.heads[i] = (model::ShapeWidget::Head)head, changed = true;
					}
					if (s.heads[0] != model::ShapeWidget::Head::None || s.heads[1] != model::ShapeWidget::Head::None)
					{
						label_row("PROP_HEAD_SIZE");
						changed |= number("##head_size", s.head_size, 0.01f, 0.1, 20.0, "%.2f", "x");
					}
					if (changed)
					{
						// the frame cuts what goes beyond it once it is turned
						const model::Rect f = s.frame;
						const float least = view::head_width(s, s.stroke_width);
						if (s.kind == Kind::Freehand)
							fit_points(s, ImVec2(f.x + f.w * 0.5f, f.y + f.h * 0.5f), local_points(s));
						else if (s.kind != Kind::Connector && f.h < least)
							s.frame.y -= (least - f.h) * 0.5f, s.frame.h = least;
						touch();
					}
				}
				if (s.is_closed())
				{
					label_row("PROP_GROW");
					number("##grow", _grow_by, 0.5f, -2000.0, 2000.0, "%.0f");
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("PROP_GROW_TIP"));
					w::row("");
					if (ImGui::Button(TR("BTN_GROW"), ImVec2(-FLT_MIN, 0.0f)))
						grow_shape(s, _grow_by);
				}
				if (s.kind == Kind::Rectangle || s.kind == Kind::Bubble)
				{
					label_row("PROP_RADIUS");
					if (number("##radius", s.radius, 0.5f, 0.0, 5000.0, "%.0f")) touch();
				}
				break;
			}
			case model::WidgetType::Script:
			{
				auto& sc = static_cast<model::ScriptWidget&>(*widget);
				const auto& channels = pyscript::registered_channels(&sc, sc.code);
				for (const std::string& name : channels.inputs)
				{
					label_row("PROP_CONNECTION_INPUT");
					ImGui::TextWrapped("%s", name.c_str());
				}
				for (const std::string& name : channels.outputs)
				{
					label_row("PROP_BLOCK_OUTPUT");
					ImGui::TextWrapped("%s", name.c_str());
				}
				label_row("PROP_CODE");
				ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
				_code_field.set_language("python");
				if (_code_field.edit("##script", sc.code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 16.0f), nullptr, false))
					touch();
				ImGui::PopFont();
				w::row("");
				if (ImGui::Button(TR("BTN_SCRIPT_EDITOR"), ImVec2(-FLT_MIN, 0.0f)))
					open_script_editor();
				label_row("PROP_SIZE");
				if (number("##size", sc.size, 0.5f, 1.0, 5000.0, "%.1f")) touch();
				w::row("");
				ImGui::TextDisabled("%s", TR("SCRIPT_HELP"));
				label_row("PROP_TEST");
				script_test(sc);
				break;
			}
			case model::WidgetType::Gantt:
			case model::WidgetType::Kanban:
				project_properties(static_cast<model::ProjectWidget&>(*widget));
				break;
			case model::WidgetType::Algorithm:
			{
				auto& a = static_cast<model::AlgorithmWidget&>(*widget);
				using Kind = model::AlgorithmWidget::Kind;
				const char* kinds[] = { TR("ALGO_START"), TR("ALGO_END"), TR("ALGO_ASSIGN"), TR("ALGO_CONDITION"), TR("ALGO_LOOP"), TR("ALGO_LOOP_END"), TR("ALGO_CONTROLLER"), TR("ALGO_FUNCTION"), TR("ALGO_CALL"), TR("ALGO_RETURN"), TR("ALGO_DELAY"), TR("ALGO_WAIT"), TR("ALGO_FOR"), TR("ALGO_REPEAT"), TR("ALGO_BREAK"), TR("ALGO_CONTINUE"), TR("ALGO_LIST"), TR("ALGO_APPEND"), TR("ALGO_LIST_SET") };
				int kind = (int)a.kind;
				label_row("PROP_TYPE"); ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::Combo("##kind", &kind, kinds, 19)) a.kind = (Kind)kind, touch();
				auto field = [&](const char* label, std::string& value) {
					label_row(label); ImGui::PushID(label);
					if (w::input("##value", value)) touch();
					ImGui::PopID();
				};
				field("ALGO_PROGRAM", a.program); field("SCRIPT_NAME", a.name);
				if (a.flow_outputs()) field((a.kind == Kind::LoopEnd || a.kind == Kind::Break || a.kind == Kind::Continue) ? "ALGO_LOOP" : a.kind == Kind::Controller ? "ALGO_START" : a.flow_label(0), a.next);
				if (a.flow_outputs() == 2) field(a.flow_label(1), a.otherwise);
				if (a.kind == Kind::Function) field("ALGO_PARAMETER", a.parameter);
				if (a.kind == Kind::Call) { field("ALGO_ARGUMENT", a.argument); field("ALGO_RESULT", a.result_variable); }
				if (a.kind == Kind::Return) field("ALGO_RETURN_VALUE", a.return_value);
				if (a.kind != Kind::Controller) { label_row("ALGO_BREAKPOINT"); if (ImGui::Checkbox("##breakpoint", &a.breakpoint)) touch(); }
				if (a.kind == Kind::Delay || a.kind == Kind::Append) field(a.kind == Kind::Delay ? "ALGO_SECONDS" : "SCRIPT_VALUE", a.left);
				if (a.kind == Kind::List || a.kind == Kind::Append || a.kind == Kind::ListSet) field("ALGO_LIST_NAME", a.variable);
				if (a.kind == Kind::ListSet) { field("ALGO_INDEX", a.left); field("SCRIPT_VALUE", a.right); }
				if (a.kind == Kind::For) { field("ALGO_VARIABLE", a.variable); field("ALGO_FROM", a.left); field("ALGO_TO", a.right); field("ALGO_INCREMENT", a.increment); }
				if (a.kind == Kind::Delay || a.kind == Kind::Append || a.kind == Kind::For || a.kind == Kind::ListSet)
					if (channel_rows(a.left_channel, false, "ALGO_LEFT_CHANNEL")) touch();
				if (a.kind == Kind::For || a.kind == Kind::ListSet)
					if (channel_rows(a.right_channel, false, "ALGO_RIGHT_CHANNEL")) touch();
				if (a.kind == Kind::Assign || a.kind == Kind::Condition || a.kind == Kind::Loop || a.kind == Kind::Repeat || a.kind == Kind::Wait)
				{
					const char* arithmetic[] = { "=", "+", "-", "*", "/", "%" };
					const char* comparisons[] = { "==", "!=", "<", "<=", ">", ">=" };
					field("ALGO_LEFT", a.left); field("ALGO_RIGHT", a.right);
					if (channel_rows(a.left_channel, false, "ALGO_LEFT_CHANNEL")) touch();
					if (channel_rows(a.right_channel, false, "ALGO_RIGHT_CHANNEL")) touch();
					label_row("ALGO_OPERATOR"); ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::Combo("##op", &a.operation, a.kind == Kind::Assign ? arithmetic : comparisons, 6)) touch();
					if (a.kind == Kind::Assign) { field("ALGO_VARIABLE", a.variable); if (channel_rows(a.output, true, "PROP_BLOCK_OUTPUT")) touch(); }
				}
				if (a.kind == Kind::Start || a.kind == Kind::Controller) { label_row("PROP_TEST"); algorithm_controls(a, _slide, true); }
				break;
			}
			case model::WidgetType::Audio:
				audio_properties(static_cast<model::AudioWidget&>(*widget));
				break;
			case model::WidgetType::Speaker:
				speaker_properties(static_cast<model::SpeakerWidget&>(*widget));
				break;
			case model::WidgetType::Media:
				media_properties(static_cast<model::MediaWidget&>(*widget));
				break;
			case model::WidgetType::Data:
				data_properties(static_cast<model::DataWidget&>(*widget));
				break;
			case model::WidgetType::Form:
				form_properties(static_cast<model::FormWidget&>(*widget));
				break;
			case model::WidgetType::Camera:
			{
				auto& c = static_cast<model::CameraWidget&>(*widget);
				camera_properties(c);
				if (c.border > 0.0f)
				{
					label_row("PROP_COLOR");
					if (color_edit("##border_color", c.border_color)) touch();
				}
				break;
			}
			case model::WidgetType::Clock:
			{
				auto& c = static_cast<model::ClockWidget&>(*widget);
				label_row("PROP_CLOCK_KIND");
				const std::vector<std::string> kinds = { TR("CLOCK_ANALOG"), TR("CLOCK_DIGITAL"), TR("CLOCK_COUNTDOWN"), TR("CLOCK_STOPWATCH") };
				int kind = (int)c.kind;
				if (w::combo("##clock_kind", kinds, kind) && kind >= 0)
					c.kind = (model::ClockWidget::Kind)kind, touch();
				if (c.kind == model::ClockWidget::Kind::Countdown)
				{
					label_row("PROP_CLOCK_MINUTES");
					double minutes = c.seconds / 60.0;
					if (w::number("##clock_minutes", minutes, 0.05f, 0.1, 1440.0, "%.2f min"))
						c.seconds = (float)(minutes * 60.0), touch();
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("PROP_CLOCK_MINUTES_TIP"));
				}
				else if (c.kind != model::ClockWidget::Kind::Stopwatch)
				{
					label_row("PROP_CLOCK_SECONDS");
					if (ImGui::Checkbox("##clock_seconds", &c.show_seconds)) touch();
				}
				label_row("PROP_COLOR");
				if (color_edit("##clock_color", c.color)) touch();
				label_row("PROP_CLOCK_ACCENT");
				if (color_edit("##clock_accent", c.accent)) touch();
				if (background_rows(c.background)) touch();
				break;
			}
			case model::WidgetType::Poll:
				poll_properties(static_cast<model::PollWidget&>(*widget));
				break;
			case model::WidgetType::Connection:
				connection_properties(static_cast<model::ConnectionWidget&>(*widget));
				break;
			case model::WidgetType::Gear:
				gear_properties(static_cast<model::GearWidget&>(*widget));
				break;
			case model::WidgetType::TruthTable:
				truth_table_properties(static_cast<model::TruthTableWidget&>(*widget));
				break;
			case model::WidgetType::Block:
				block_properties(static_cast<model::BlockWidget&>(*widget));
				break;
			case model::WidgetType::Control:
				control_properties(static_cast<model::ControlWidget&>(*widget));
				break;
			case model::WidgetType::Instrument:
				instrument_properties(static_cast<model::InstrumentWidget&>(*widget));
				break;
			case model::WidgetType::Qr:
			{
				auto& q = static_cast<model::QrWidget&>(*widget);
				label_row("PROP_QR_TEXT");
				if (w::input("##qr_text", q.text, "https://")) touch();
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PROP_QR_TEXT_TIP"));
				label_row("PROP_QR_LEVEL");
				const std::vector<std::string> levels = { "7 %", "15 %", "25 %", "30 %" };
				if (w::combo("##qr_level", levels, q.level)) touch();
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PROP_QR_LEVEL_TIP"));
				label_row("PROP_COLOR");
				if (color_edit("##qr_color", q.color)) touch();
				if (background_rows(q.background)) touch();
				break;
			}
			case model::WidgetType::Drawing:
			{
				auto& d = static_cast<model::DrawingWidget&>(*widget);
				label_row("PROP_FILE");
				if (path_button("drawing", d.file) && import_drawing(d))
					touch();
				if (background_rows(d.background)) touch();
				label_row("PROP_ONE_COLOR");
				bool one = (d.tint & 0xFF) != 0;
				if (ImGui::Checkbox("##one_color", &one))
					d.tint = one ? 0xFFFFFFFF : 0, touch();
				if (one)
				{
					label_row("PROP_COLOR");
					if (color_edit("##tint", d.tint))
					{
						d.tint |= 1;									// fully transparent would mean its own colours
						touch();
					}
				}
				label_row("PROP_THIN_LINES");
				if (number("##line_width", d.line_width, 0.05f, 0.1, 100.0, "%.1f")) touch();
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PROP_THIN_LINES_TIP"));
				w::row("");
				split = ImGui::Button(TR("BTN_SPLIT_DRAWING"), ImVec2(-FLT_MIN, 0.0f));
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("BTN_SPLIT_DRAWING_TIP"));
				break;
			}
			case model::WidgetType::Code:
			{
				auto& c = static_cast<model::CodeWidget&>(*widget);
				label_row("PROP_CODE");
				ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
				_code_field.set_language(c.language);
				if (_code_field.edit("##code", c.code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 12.0f), nullptr, false))
					touch();
				ImGui::PopFont();
				label_row("PROP_LANGUAGE");
				static const std::vector<std::string> languages = { "c", "cpp", "csharp", "java", "javascript", "json", "python", "rust", "shell", "sql" };
				if (w::combo("##language", languages, c.language, "-"))
					touch();
				label_row("PROP_SIZE");
				if (number("##size", c.size, 0.5f, 1.0, 5000.0, "%.1f")) touch();
				break;
			}
			}

			ImGui::EndDisabled();
			w::end_form();
			if (widget->type() == model::WidgetType::TruthTable)
			{
				ImGui::BeginDisabled(is_locked(_slide, _widget));
				if (truth_table_rows(static_cast<model::TruthTableWidget&>(*widget))) touch();
				ImGui::EndDisabled();
			}
			if (split)
				split_drawing();						// the widget is gone after that
		}
	}

	// ---- Text styles ----

	void App::style_rows(model::TextWidget& text)
	{
		label_row("PROP_STYLE");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::BeginCombo("##style", text.style.empty() ? TR("STYLE_NONE") : text.style.c_str()))
		{
			if (ImGui::Selectable(TR("STYLE_NONE"), text.style.empty()))
				text.style.clear(), touch();
			for (const model::TextStyle& s : _presentation.styles)
				if (ImGui::Selectable(s.name.c_str(), s.name == text.style))
				{
					text.style = s.name;
					_presentation.apply_styles();
					touch();
				}
			ImGui::EndCombo();
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_STYLE_TIP"));
		w::row("");
		if (ImGui::Button(TR("BTN_STYLE_NEW")))
		{
			_presentation.add_style(text, TR("STYLE_DEFAULT_NAME"));
			touch();
		}
		w::row("");
		ImGui::BeginDisabled(text.style.empty());
		if (ImGui::Button(TR("BTN_STYLE_RENAME")))
		{
			snprintf(_style_name, sizeof(_style_name), "%s", text.style.c_str());
			ImGui::OpenPopup("##rename_style");
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE##style")))
		{
			_presentation.remove_style(text.style);
			touch();
		}
		ImGui::EndDisabled();
		if (ImGui::BeginPopup("##rename_style"))
		{
			if (ImGui::IsWindowAppearing())
				ImGui::SetKeyboardFocusHere();
			const bool entered = ImGui::InputText("##style_name", _style_name, sizeof(_style_name), ImGuiInputTextFlags_EnterReturnsTrue);
			const bool valid = text.style == _style_name || (_style_name[0] && !_presentation.style(_style_name));
			ImGui::BeginDisabled(!valid);
			if (ImGui::Button("OK") || (entered && valid))
			{
				if (_presentation.rename_style(text.style, _style_name))
					touch();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndDisabled();
			ImGui::EndPopup();
		}
	}

	// ---- Widgets ----

	// Adds a widget with the defaults of its type in the middle of the slide and selects it. `file` is already chosen for
	// a pasted or dropped picture
	void App::add_widget(model::WidgetType type, model::ShapeWidget::Kind shape, const std::string& file)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			status(TR("MSG_SELECT_SLIDE"), true);
			return;
		}
		if (refuse_locked(_slide))
			return;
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
			img.file = file.empty() ? import_image() : file;
			if (img.file.empty())
				return;
			// the frame takes the proportions of the image
			const view::Texture& tex = _textures.get(_presentation.path_of(img.file));
			f.w = d * 0.5f;
			f.h = tex.valid() ? f.w * tex.height / std::max(tex.width, 1) : f.w;
			break;
		}
		case model::WidgetType::Data:
			open_import(file);										// the widget comes once its window is accepted
			return;
		case model::WidgetType::Drawing:
			if (!import_drawing(static_cast<model::DrawingWidget&>(*widget), file))
				return;
			break;
		case model::WidgetType::Code:
			static_cast<model::CodeWidget&>(*widget).code = "// code";
			f.w = d * 0.6f, f.h = d * 0.35f;
			break;
		case model::WidgetType::Qr:
			static_cast<model::QrWidget&>(*widget).text = "https://example.com";
			f.w = f.h = d * 0.35f;
			break;
		case model::WidgetType::Clock:
			static_cast<model::ClockWidget&>(*widget).kind = model::ClockWidget::Kind::Countdown;
			f.w = f.h = d * 0.35f;
			break;
		case model::WidgetType::Camera:
			f.w = d * 0.5f, f.h = f.w * 9.0f / 16.0f;
			break;
		case model::WidgetType::Connection:
		{
			auto& c = static_cast<model::ConnectionWidget&>(*widget);
			model::ConnectionWidget::Row row;
			row.topic = "home/temperature", row.channel = new_channel_name("mqtt");
			c.rows.push_back(row);
			c.focusable = false;
			// the user's own connection starts at once; the ones that came with the presentation still wait for the consent
			const auto others = [](const model::Slide& s) {
				return std::any_of(s.widgets.begin(), s.widgets.end(), [](const auto& o) { return o->type() == model::WidgetType::Connection; });
			};
			_connection_manager->set_allowed(_connection_manager->allowed() || std::none_of(_presentation.slides.begin(), _presentation.slides.end(), others));
			f.w = d * 0.34f, f.h = d * 0.2f;
			break;
		}
		case model::WidgetType::Gear:
		{
			auto& g = static_cast<model::GearWidget&>(*widget);
			g.output = new_channel_name("gear");
			f.w = f.h = d * 0.36f;
			break;
		}
		case model::WidgetType::TruthTable:
		{
			auto& table = static_cast<model::TruthTableWidget&>(*widget);
			table.outputs[0] = new_channel_name("logic");
			widget->focusable = false;
			f.w = d * 0.32f, f.h = d * 0.34f;
			break;
		}
		case model::WidgetType::Block:
		{
			auto& b = static_cast<model::BlockWidget&>(*widget);
			b.output = new_channel_name("block");
			b.focusable = false;
			f.w = d * 0.22f, f.h = d * 0.14f;
			break;
		}
		case model::WidgetType::Control:
		{
			auto& c = static_cast<model::ControlWidget&>(*widget);
			c.label = TR("CONTROL_SAMPLE_LABEL");
			c.channel = new_channel_name("switch");
			c.focusable = false;					// the talk does not stop on it: it is used, not shown
			f.w = d * 0.3f, f.h = d * 0.26f;
			break;
		}
		case model::WidgetType::Instrument:
		{
			auto& m = static_cast<model::InstrumentWidget&>(*widget);
			m.value = 42.0, m.label = TR("INSTRUMENT_SAMPLE_LABEL");
			f.w = f.h = d * 0.38f;
			break;
		}
		case model::WidgetType::Poll:
		{
			auto& p = static_cast<model::PollWidget&>(*widget);
			p.question = TR("POLL_QUESTION");
			p.options = { TR("POLL_OPTION_A"), TR("POLL_OPTION_B"), TR("POLL_OPTION_C") };
			p.counts.assign(3, 0);
			p.id = new_poll_id();
			f.w = d * 0.7f, f.h = d * 0.42f;
			break;
		}
		case model::WidgetType::Form:
		{
			auto& form = static_cast<model::FormWidget&>(*widget);
			model::FormWidget::Field name, agree, level;
			name.kind = model::FormWidget::Field::Kind::Text, name.name = "name", name.label = TR("FORM_SAMPLE_NAME");
			level.kind = model::FormWidget::Field::Kind::Slider, level.name = "level", level.label = TR("FORM_SAMPLE_LEVEL"), level.max = 10.0, level.value = 5.0;
			agree.kind = model::FormWidget::Field::Kind::Check, agree.name = "agree", agree.label = TR("FORM_SAMPLE_AGREE");
			form.fields = { name, level, agree };
			f.w = d * 0.5f, f.h = d * 0.3f;
			break;
		}
		case model::WidgetType::Script:
			if (script_count() == 0)
				_script_manager->scripts_allowed = _script_manager->scripts_trusted = true;	// the first script of the presentation is the user's
			static_cast<model::ScriptWidget&>(*widget).code =
				"import math\n\n"
				"freq = 1.0\n"
				"animate = True\n\n"
				"def draw(ui):\n"
				"    global freq, animate\n"
				"    freq = ui.slider(\"Frequency\", freq, 0.2, 5.0)\n"
				"    animate = ui.checkbox(\"Animate\", animate)\n"
				"    t = ui.time() if animate else 0.0\n"
				"    xs = [i / 50 * math.pi for i in range(101)]\n"
				"    ui.plot([math.sin(freq * x + t) for x in xs], xs)\n";
			f.w = d * 0.6f, f.h = d * 0.5f;
			break;
		case model::WidgetType::Gantt:
		case model::WidgetType::Kanban:
		{
			auto& view=static_cast<model::ProjectWidget&>(*widget);
			if (_presentation.projects.empty()) { model::Project project; project.title=TR("PROJECT_NEW"); project.channel_prefix="project1"; _presentation.projects.push_back(std::move(project)); }
			view.project_id=_presentation.projects.front().id;
			f.w=d*0.86f; f.h=d*0.63f; widget->focusable=false;
			break;
		}
		case model::WidgetType::Algorithm:
			f.w = d * 0.23f; f.h = d * 0.09f;
			break;
		case model::WidgetType::Audio:
			static_cast<model::AudioWidget&>(*widget).file = file;
			static_cast<model::AudioWidget&>(*widget).audio_out = new_typed_channel(model::PortType::Audio, "audio");
			widget->focusable = false;
			f.w = d * 0.30f, f.h = d * 0.22f;
			break;
		case model::WidgetType::Speaker:
			static_cast<model::SpeakerWidget&>(*widget).file = file;
			widget->focusable = false;
			f.w = d * 0.25f, f.h = d * 0.22f;
			break;
		case model::WidgetType::Media:
		{
			auto& m = static_cast<model::MediaWidget&>(*widget);
			m.file = import_media();
			if (m.file.empty())
				return;
			f.w = d * 0.6f, f.h = f.w * 9.0f / 16.0f;		// the video is fitted in its frame, centred
			break;
		}
		case model::WidgetType::Shape:
		{
			auto& s = static_cast<model::ShapeWidget&>(*widget);
			s.set_kind(shape);
			using Kind = model::ShapeWidget::Kind;
			switch (shape)
			{
			case Kind::Line:
			case Kind::Arrow:
			case Kind::DoubleArrow:
				f.w = d * 0.4f, f.h = d * 0.06f;
				break;
			case Kind::Triangle:
			case Kind::Diamond:
			case Kind::RegularPolygon:
			case Kind::Star:
			case Kind::Cross:
			case Kind::Heart:
				f.w = f.h = d * 0.3f;
				break;
			case Kind::Brace:
				f.w = d * 0.06f, f.h = d * 0.35f;
				break;
			default:
				f.w = d * 0.4f, f.h = d * 0.25f;
				break;
			}
			break;
		}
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
		if (!_next_image.empty())
			return std::exchange(_next_image, std::string());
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
		// Delete removes the selected point while the points are edited
		if (_tool == Tool::None && points_input())
			return true;
		if (_stroke.empty() && !edited_points() && _editing && !text_editing() && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
			delete_selection();
		_editor->drag().guides.clear();

		if (_tool != Tool::None)
			return tool_input();
		if (comments_input())
			return true;
		if (wires_input())
			return true;

		auto set_cursor = [](int edges) {
			if (edges == Move || edges == SlideMove)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
			else if (edges == SlideResize)
				ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
			else if (edges == Rotate || edges == EndGrab)
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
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
			if (_pending_grab != Marquee && !(_pending_widget >= 0 && is_selected(_pending_slide, _pending_widget)))
				select(_pending_slide, _pending_widget >= 0 ? std::vector<int>{ _pending_widget } : std::vector<int>());
			_grab = _pending_grab;
			_pending_grab = 0;
			const bool several = selection().size() > 1 && !edited_points();
			const bool slide_grab = _grab == SlideMove || _grab == SlideResize;
			if (_grab != Marquee && (_grab == Move || (several && !slide_grab) ? free_selection().empty() : is_locked(_pending_slide, slide_grab ? -1 : _widget)))
				return _grab = 0, false;
			_grab_mouse = io.MouseClickedPos[ImGuiMouseButton_Left];
			_camera_controller->pressed = _camera_controller->dragged = false;				// not a click on the view
			if (_grab == Marquee)
			{
				if (_pending_slide != _slide)
					select(_pending_slide, {});
			}
			else if (slide_grab)
			{
				if (_slide < 0 || _slide >= (int)_presentation.slides.size())
					return _grab = 0, false;
				_grab_slide = _layout.centers[_slide];
				_grab_slide_scale = _presentation.slides[_slide].scale;
			}
			else if (!selected_widget())
				return _grab = 0, false;
			else
				begin_widget_grab();
		}

		if (_grab == Marquee)
		{
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
				end_marquee(), _grab = 0;
			return true;
		}

		if (_grab == SlideMove || _grab == SlideResize)
		{
			if (_slide < 0 || _slide >= (int)_presentation.slides.size() || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_grab = 0;
				return true;
			}
			model::Slide& s = _presentation.slides[_slide];
			const ImVec2 w0 = _camera.to_world(_grab_mouse), w1 = _camera.to_world(io.MousePos);
			if (_grab == SlideResize)
			{
				const float before = std::hypot(w0.x - _grab_slide.x, w0.y - _grab_slide.y);
				const float after = std::hypot(w1.x - _grab_slide.x, w1.y - _grab_slide.y);
				const float scale = std::clamp(_grab_slide_scale * after / std::max(before, 1e-3f), model::Slide::min_scale, model::Slide::max_scale);
				if (scale != s.scale)
					s.scale = scale, touch();
			}
			else
			{
				const float x = _grab_slide.x + w1.x - w0.x, y = _grab_slide.y + w1.y - w0.y;
				if (!s.placed || x != s.x || y != s.y)
					s.x = x, s.y = y, s.placed = true, touch();
			}
			set_cursor(_grab);
			return true;
		}

		if (_grab == EndGrab)
		{
			drag_end();
			return true;
		}

		if (_grab)
		{
			model::Widget* widget = selected_widget();
			if (!widget || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_grab = 0;
				return true;
			}
			if (_editor->drag().group)
			{
				drag_group(io.MousePos);
				set_cursor(_grab);
				return true;
			}
			const view::Camera cam = slide_camera(_slide);
			const ImVec2 w0 = cam.to_world(_grab_mouse), w1 = cam.to_world(io.MousePos);
			const float dx = w1.x - w0.x, dy = w1.y - w0.y;			// world units, which are slide units
			model::Rect f = _grab_frame;
			float angle = _grab_angle;
			if (_grab == Rotate)
			{
				// the knob points from the centre to the mouse; Shift snaps to 15 degrees
				const ImVec2 c = _layout.widget_center(_slide, f);
				angle = std::atan2(w1.y - c.y, w1.x - c.x) * 180.0f / pi + 90.0f;
				if (io.KeyShift)
					angle = std::round(angle / 15.0f) * 15.0f;
				angle = wrapped_degrees(angle);
			}
			else if (_grab == Move)
			{
				move_grabbed(dx, dy);
				set_cursor(_grab);
				return true;
			}
			else
			{
				// in the axes of the widget, from its centre; the opposite edge stays in place, also at the minimum size
				const ImVec2 d = turned(ImVec2(dx, dy), -_grab_angle);
				float l = -f.w * 0.5f, r = f.w * 0.5f, t = -f.h * 0.5f, b = f.h * 0.5f;
				if (_grab & Left)
					l = std::min(l + d.x, r - min_widget_size);
				if (_grab & Right)
					r = std::max(r + d.x, l + min_widget_size);
				if (_grab & Top)
					t = std::min(t + d.y, b - min_widget_size);
				if (_grab & Bottom)
					b = std::max(b + d.y, t + min_widget_size);
				// the centre moves by the shift of the middle of the edges, turned back to the slide
				const ImVec2 shift = turned(ImVec2((l + r) * 0.5f, (t + b) * 0.5f), _grab_angle);
				const float cx = f.x + f.w * 0.5f + shift.x, cy = f.y + f.h * 0.5f + shift.y;
				f.w = r - l, f.h = b - t;
				f.x = cx - f.w * 0.5f, f.y = cy - f.h * 0.5f;
				// upright: the edge that moves snaps to the lines of the other widgets
				if (_grab_angle == 0.0f)
					for (int axis = 0; axis < 2; axis++)
					{
						const int low = axis == 0 ? Left : Top, high = axis == 0 ? Right : Bottom;
						if (!(_grab & (low | high)))
							continue;
						float& pos = axis == 0 ? f.x : f.y;
						float& len = axis == 0 ? f.w : f.h;
						float edge = _grab & low ? pos : pos + len;
						const float by = snap(axis, &edge, 1);
						if (len + (_grab & low ? -by : by) < min_widget_size)
							continue;
						edge += by;
						if (_grab & low)
							pos += by, len -= by;
						else
							len += by;
						add_guides(axis, &edge, 1, Box{ { f.x, f.y }, { f.x + f.w, f.y + f.h } });
					}
			}
			model::Rect& current = widget->frame;
			if (f.x != current.x || f.y != current.y || f.w != current.w || f.h != current.h || angle != widget->angle)
				current = f, widget->angle = angle, touch();
			set_cursor(_grab);
			return true;
		}

		const bool modifiers = (io.KeyCtrl && io.KeyShift) || _script_grab;
		if ((!modifiers && !_editing) || io.WantCaptureMouse)
			return false;

		// over the selected widget: its knob turns it, its edges resize it, its inside moves it
		int edges = 0, over = _widget;
		const std::vector<int> selected = selection();
		if (selected.size() > 1 && !edited_points())
		{
			// several: the box around them resizes and turns them, any of them moves them all
			edges = group_handle(io.MousePos);
			const ImVec2 world = slide_camera(_slide).to_world(io.MousePos);
			for (int i : edges ? std::vector<int>() : selected)
			{
				ImVec2 k[4];
				_layout.widget_corners(_slide, *_presentation.slides[_slide].widgets[i], k);
				const ImVec2 u(k[1].x - k[0].x, k[1].y - k[0].y), v(k[3].x - k[0].x, k[3].y - k[0].y), m(world.x - k[0].x, world.y - k[0].y);
				const float a = m.x * u.x + m.y * u.y, b = m.x * v.x + m.y * v.y;
				if (a >= 0.0f && b >= 0.0f && a <= u.x * u.x + u.y * u.y && b <= v.x * v.x + v.y * v.y)
					edges = Move, over = i;
			}
		}
		else if (model::Widget* widget = selected_widget(); widget && model::is_connector(*widget))
		{
			const int end = end_handle(static_cast<model::ShapeWidget&>(*widget), io.MousePos);
			if (end >= 0 && !is_locked(_slide, _widget))
				_connector_end = end, edges = EndGrab;
			else if (_layout.widget_at(_presentation, _slide, _camera.to_world(io.MousePos)) == _widget)
				edges = Move;
		}
		else if (widget && !is_locked(_slide, _widget))
		{
			const ImVec2 m = io.MousePos;
			const ImVec2 knob = knob_position(*widget);
			const bool points = edited_points() != nullptr;		// in place of the knob and of the edges
			if (!points && (m.x - knob.x) * (m.x - knob.x) + (m.y - knob.y) * (m.y - knob.y) <= (knob_radius + 3.0f) * (knob_radius + 3.0f))
				edges = Rotate;
			else
			{
				// the mouse in the axes of the widget, in pixels from its centre
				const view::Camera cam = slide_camera(_slide);
				const float s = cam.scale();
				const ImVec2 c = _layout.widget_center(_slide, widget->frame), w = cam.to_world(m);
				const ImVec2 local = turned(ImVec2((w.x - c.x) * s, (w.y - c.y) * s), -widget->angle);
				const float hw = widget->frame.w * 0.5f * s, hh = widget->frame.h * 0.5f * s, t = points ? 0.0f : handle_tolerance;
				if (std::fabs(local.x) <= hw + t && std::fabs(local.y) <= hh + t)
				{
					if (!points)
						edges |= std::fabs(local.x + hw) <= t ? Left : std::fabs(local.x - hw) <= t ? Right : 0;
					if (!points)
						edges |= std::fabs(local.y + hh) <= t ? Top : std::fabs(local.y - hh) <= t ? Bottom : 0;
					if (!edges)
						edges = Move;
				}
			}
		}
		if (!modifiers)
		{
			// Drag the edge of a selected free slide to resize it around its centre.
			if (!edges && _widget < 0 && _slide >= 0 && _slide < (int)_layout.centers.size() &&
				_presentation.slides[_slide].is_free(_presentation.layout) && !is_locked(_slide, -1) && !io.KeyShift)
			{
				const view::Camera cam = slide_camera(_slide);
				const ImVec2 q = cam.to_world(io.MousePos), c = _layout.centers[_slide];
				const float dx = q.x - c.x, dy = q.y - c.y;
				const float radius = _presentation.slide_shape == model::SlideShape::Disc ? std::hypot(dx, dy) : std::max(std::fabs(dx), std::fabs(dy));
				if (std::fabs(radius - _layout.diameter * 0.5f) * cam.scale() <= handle_tolerance)
					edges = SlideResize;
			}
			set_cursor(edges);
			if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				return false;
			int slide = _slide, widget = over;
			if (!edges)
			{
				const ImVec2 world = _camera.to_world(io.MousePos);
				slide = _layout.slide_at(world);
				widget = slide >= 0 ? _layout.widget_at(_presentation, slide, world) : -1;
				if (widget < 0 && io.KeyShift && (slide >= 0 || _slide >= 0))
				{
					edges = Marquee;
					slide = slide >= 0 ? slide : _slide;
				}
				else if (widget < 0)
				{
					// A free slide can move independently of the layout.
					if (slide < 0 || !_presentation.slides[slide].is_free(_presentation.layout))
						return false;
					edges = SlideMove;
				}
				else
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
				const int slide = _layout.slide_at(world);
				const int widget = slide >= 0 ? _layout.widget_at(_presentation, slide, world) : -1;
				if (widget < 0)
					return true;
				select(slide, { widget });
				edges = Move;
			}
			if (edges == Move || (selection().size() > 1 && !edited_points()) ? free_selection().empty() : is_locked(_slide, _widget))
				return true;
			_grab = edges;
			_grab_mouse = io.MousePos;
			begin_widget_grab();
		}
		return true;
	}

	ImVec2 App::knob_position(const model::Widget& widget) const
	{
		ImVec2 k[4];
		_layout.widget_corners(_slide, widget, k);
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 a = cam.to_screen(k[0]), b = cam.to_screen(k[1]), d = cam.to_screen(k[3]);
		// beyond the middle of the top edge, away from the bottom one
		const ImVec2 up(a.x - d.x, a.y - d.y);
		const float len = std::max(std::sqrt(up.x * up.x + up.y * up.y), 1e-3f);
		return ImVec2((a.x + b.x) * 0.5f + up.x / len * knob_distance, (a.y + b.y) * 0.5f + up.y / len * knob_distance);
	}

	void App::draw_selection(ImDrawList* dl)
	{
		draw_stroke(dl);
		draw_guides(dl);
		draw_join_tool(dl);
		draw_targets(dl);
		draw_wires(dl);
		const view::Camera cam = slide_camera(_slide);
		model::Widget* widget = selected_widget();
		// the slide: an outline just outside its edge, fainter when the selection is one of its widgets
		if (_editing && _slide >= 0 && _slide < (int)_layout.centers.size())
		{
			const float gap = 4.0f, thickness = 3.0f;			// pixels
			const ImU32 color = widget ? (selection_color & ~IM_COL32_A_MASK) | (ImU32)110 << IM_COL32_A_SHIFT : selection_color;
			const float half = _layout.diameter * 0.5f * cam.scale() + gap;
			const ImVec2 c = cam.to_screen(_layout.centers[_slide]);
			if (_presentation.slide_shape == model::SlideShape::Disc)
				dl->AddCircle(c, half, color, 0, thickness);
			else
			{
				// the corners follow the angle of the view
				ImVec2 q[4];
				const ImVec2 signs[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
				for (int i = 0; i < 4; i++)
				{
					const ImVec2 d = turned(ImVec2(signs[i].x * half, signs[i].y * half), cam.angle() * 180.0f / pi);
					q[i] = ImVec2(c.x + d.x, c.y + d.y);
				}
				dl->AddPolyline(q, 4, color, ImDrawFlags_Closed, thickness);
			}
		}
		if (!widget)
			return;
		if (edited_points())
		{
			draw_points(dl);
			return;
		}
		ImVec2 k[4];
		const std::vector<int> selected = selection();
		if (selected.size() > 1)
		{
			for (int i : selected)
			{
				_layout.widget_corners(_slide, *_presentation.slides[_slide].widgets[i], k);
				for (ImVec2& p : k)
					p = cam.to_screen(p);
				dl->AddPolyline(k, 4, (selection_color & ~IM_COL32_A_MASK) | (ImU32)130 << IM_COL32_A_SHIFT, ImDrawFlags_Closed, 1.0f);
			}
			draw_group(dl, selection_color);
			return;
		}
		if (model::is_connector(*widget))
		{
			draw_connector(dl, static_cast<const model::ShapeWidget&>(*widget));
			return;
		}
		_layout.widget_corners(_slide, *widget, k);
		for (ImVec2& p : k)
			p = cam.to_screen(p);
		dl->AddPolyline(k, 4, selection_color, ImDrawFlags_Closed, 1.5f);
		if (is_locked(_slide, _widget))
			return;											// no handle
		const float h = 3.5f;
		auto mid = [](const ImVec2& p, const ImVec2& q) { return ImVec2((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f); };
		const ImVec2 points[8] = { k[0], mid(k[0], k[1]), k[1], mid(k[1], k[2]), k[2], mid(k[2], k[3]), k[3], mid(k[3], k[0]) };
		for (const ImVec2& p : points)
			dl->AddRectFilled(ImVec2(p.x - h, p.y - h), ImVec2(p.x + h, p.y + h), selection_color);
		const ImVec2 knob = knob_position(*widget);
		dl->AddLine(points[1], knob, selection_color, 1.5f);
		dl->AddCircleFilled(knob, knob_radius, selection_color);
	}

	// ---- History ----

	// Puts back a state of the history; the selection is kept when it still exists
	void App::restore(const std::string& state)
	{
		media_clear();									// the widgets are replaced
		json::Value root;
		if (!json::parse(state, root))
			return;
		const std::string data = _presentation.script_data;
		_presentation.read(root);
		_presentation.script_data = data;				// what was typed in the forms is not undone
		_modified = true;
		_history->set_changed(false);
		_grab = _pending_grab = 0;
		_editor->clear_secondary();
		if (_slide >= (int)_presentation.slides.size())
			_slide = _widget = -1;
		else if (_slide >= 0 && _widget >= (int)_presentation.slides[_slide].widgets.size())
			_widget = -1;
		hold_unreviewed_scripts();
	}
}
