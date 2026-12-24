// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/content_panel.h"
#include "editor/panels/rows.h"
#include "editor/panels/script_panel.h"
#include "script/pyscript.h"
#include "view/shapes.h"
#include "view/textures.h"
#include "view/fonts.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cfloat>
#include <string>

namespace w = imgui_widgets;

namespace ui
{
	std::string shape_key(model::ShapeWidget::Kind k)
	{
		std::string key = std::string("SHAPE_") + model::ShapeWidget::kind_name(k);
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		return key;
	}

	void ContentPanel::text(model::TextWidget& t)
	{
		label_row("PROP_TEXT");
		if (_markdown.edit("##markdown", t.markdown, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 10.0f), &_checker, true))
			_host.touch();
		w::row("");
		// a floating image, copied into the assets: the text goes around it
		if (ImGui::Button(TR("BTN_INSERT_IMAGE")))
		{
			const std::string file = _host.import_image();
			if (!file.empty())
				_markdown.insert("<img src=\"" + file + "\" align=\"right\" width=\"40%\">");
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_INSERT_IMAGE_TIP"));
		_host.style_rows(t);
		// the look of a styled text is the one of its style: a change goes to all its texts
		auto restyle = [&] { _host.presentation().update_style(t); _host.touch(); };
		label_row("PROP_FONT");
		if (w::combo("##font", view::FontCache::available(_host.presentation()), t.font, TR("FONT_DEFAULT")))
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
	}

	void ContentPanel::image(model::ImageWidget& img)
	{
		label_row("PROP_FILE");
		if (path_button("image", img.file)) _host.open_media_library(true, &img);
		if (!img.pdf.empty())
		{
			label_row("PROP_PDF_PAGE");
			const int pages = _host.pdf_pages(img.pdf);
			double page = img.page;
			const std::string format = "%.0f / " + std::to_string(pages);
			if (w::number("##pdf_page", page, 0.1f, 1.0, std::max(pages, 1), format.c_str()))
				_host.set_pdf_page(img, (int)page);
		}
		if (background_rows(img.background)) _host.touch();
		label_row("PROP_CROP");
		if (ImGui::DragFloat4("##crop", &img.crop.x, 0.002f, 0.0f, 1.0f, "%.3f")) _host.touch();
		label_row("PROP_ROTATION");
		if (number("##rotation", img.rotation, 0.5f, -360.0, 360.0, "%.1f", "deg")) _host.touch();
		const char* corner_keys[4] = { "CORNER_TOP_LEFT", "CORNER_TOP_RIGHT", "CORNER_BOTTOM_RIGHT", "CORNER_BOTTOM_LEFT" };
		for (int i = 0; i < 4; i++)
		{
			label_row(corner_keys[i]);
			if (ImGui::DragFloat2(("##corner" + std::to_string(i)).c_str(), &img.corners[i].x, 0.002f, -1.0f, 1.0f, "%.3f")) _host.touch();
		}
		w::row("");
		if (ImGui::Button(TR("BTN_RESET_PERSPECTIVE")))
			img.corners = {}, _host.touch();
	}

	void ContentPanel::shape(model::ShapeWidget& s)
	{
		using Kind = model::ShapeWidget::Kind;
		label_row("PROP_SHAPE");
		ImGui::SetNextItemWidth(-FLT_MIN);
		// a free shape keeps its kind: its points make no other shape
		ImGui::BeginDisabled(s.kind == Kind::Freehand || s.kind == Kind::Connector);
		if (ImGui::BeginCombo("##shape_kind", TR(shape_key(s.kind).c_str()), ImGuiComboFlags_HeightLargest))
		{
			Kind kind = s.kind;
			if (_host.pick_shape(kind) && kind != s.kind)
				s.set_kind(kind), _host.touch();
			ImGui::EndCombo();
		}
		ImGui::EndDisabled();
		if (_host.convertible(s))
		{
			w::row("");
			if (ImGui::Button(TR("BTN_TO_POINTS"), ImVec2(-FLT_MIN, 0.0f)))
				_host.convert_to_points(s);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("BTN_TO_POINTS_TIP"));
		}
		if (s.kind == Kind::RegularPolygon || s.kind == Kind::Star)
		{
			label_row(s.kind == Kind::Star ? "PROP_BRANCHES" : "PROP_SIDES");
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::SliderInt("##sides", &s.sides, 3, 24, "%d", ImGuiSliderFlags_AlwaysClamp)) _host.touch();
		}
		const bool has_ratio = s.kind == Kind::Triangle || s.kind == Kind::Parallelogram || s.kind == Kind::Trapezoid || s.kind == Kind::Star
			|| s.kind == Kind::Cross || s.kind == Kind::BlockArrow || s.kind == Kind::BlockDoubleArrow || s.kind == Kind::Chevron
			|| s.kind == Kind::Bubble || s.kind == Kind::Cylinder;
		if (has_ratio)
		{
			label_row("PROP_RATIO");
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::SliderFloat("##ratio", &s.ratio, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) _host.touch();
		}
		if (s.kind == Kind::Freehand)
		{
			bool changed = false;
			label_row("PROP_POINTS");
			bool points = _host.edited_points() != nullptr;
			if (ImGui::Checkbox("##points", &points))
				_host.edit_points(points);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("POINTS_HELP"));
			label_row("PROP_CLOSED");
			changed |= ImGui::Checkbox("##closed", &s.closed);
			label_row("PROP_SMOOTH");
			changed |= ImGui::Checkbox("##smooth", &s.smooth);
			if (changed)
			{
				const model::Rect f = s.frame;
				_host.refit(s, ImVec2(f.x + f.w * 0.5f, f.y + f.h * 0.5f), _host.points_of(s));
				_host.touch();
			}
		}
		if (s.is_closed())
		{
			label_row("PROP_SHAPE_TEXT");
			if (_markdown.edit("##shape_text", s.text, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 4.0f), &_checker, false)) _host.touch();
			if (!s.text.empty())
			{
				label_row("PROP_SIZE");
				if (number("##text_size", s.text_size, 0.5f, 1.0, 5000.0, "%.1f")) _host.touch();
				label_row("PROP_TEXT_COLOR");
				if (color_edit("##text_color", s.text_color)) _host.touch();
			}
		}
		if (s.is_closed())
		{
			label_row("PROP_FILL");
			if (color_edit("##fill", s.fill)) _host.touch();
		}
		label_row("PROP_STROKE");
		if (color_edit("##stroke", s.stroke)) _host.touch();
		label_row("PROP_STROKE_WIDTH");
		if (number("##stroke_width", s.stroke_width, 0.2f, 0.0, 500.0, "%.1f")) _host.touch();
		label_row("PROP_DASH");
		const char* dashes[] = { TR("DASH_SOLID"), TR("DASH_DASHED"), TR("DASH_DOTTED") };
		int dash = (int)s.dash;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::Combo("##dash", &dash, dashes, IM_ARRAYSIZE(dashes)))
			s.dash = (model::ShapeWidget::Dash)dash, _host.touch();
		if (s.kind == Kind::Connector)
		{
			label_row("PROP_ROUTE");
			const std::vector<std::string> routes = { TR("ROUTE_STRAIGHT"), TR("ROUTE_ELBOW"), TR("ROUTE_CURVE") };
			int route = (int)s.route;
			if (w::combo("##route", routes, route))
				s.route = (model::ShapeWidget::Route)route, _host.touch();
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
					_host.refit(s, ImVec2(f.x + f.w * 0.5f, f.y + f.h * 0.5f), _host.points_of(s));
				else if (s.kind != Kind::Connector && f.h < least)
					s.frame.y -= (least - f.h) * 0.5f, s.frame.h = least;
				_host.touch();
			}
		}
		if (s.is_closed())
		{
			label_row("PROP_GROW");
			number("##grow", _host.grow_by(), 0.5f, -2000.0, 2000.0, "%.0f");
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("PROP_GROW_TIP"));
			w::row("");
			if (ImGui::Button(TR("BTN_GROW"), ImVec2(-FLT_MIN, 0.0f)))
				_host.grow_shape(s, _host.grow_by());
		}
		if (s.kind == Kind::Rectangle || s.kind == Kind::Bubble)
		{
			label_row("PROP_RADIUS");
			if (number("##radius", s.radius, 0.5f, 0.0, 5000.0, "%.0f")) _host.touch();
		}
	}

	void ContentPanel::script(model::ScriptWidget& sc)
	{
		const auto& channels = pyscript::registered_channels(&sc, sc.code);
		// what ui.register tells of the port, else any value
		auto describe = [&](const std::string& name) {
			Expected expected;
			if (const auto found = channels.descriptions.find(name); found != channels.descriptions.end())
			{
				const auto& d = found->second;
				expected = { d.kind == "switch" ? Expected::Switch : d.kind == "number" ? Expected::Number : d.kind == "index" ? Expected::Index
					: d.kind == "note" ? Expected::Note : Expected::Any, d.low, d.high, d.label };
			}
			_host.channel_tip(name, expected);
		};
		for (const std::string& name : channels.inputs)
		{
			label_row("PROP_CONNECTION_INPUT");
			ImGui::TextWrapped("%s", name.c_str());
			describe(name);
		}
		for (const std::string& name : channels.outputs)
		{
			label_row("PROP_BLOCK_OUTPUT");
			ImGui::TextWrapped("%s", name.c_str());
			describe(name);
		}
		script_properties(_host, sc, channels.properties);
		label_row("PROP_CODE");
		ImGui::PushFont(_host.mono_font(), ImGui::GetFontSize());
		_code.set_language("python");
		if (_code.edit("##script", sc.code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 16.0f), nullptr, false))
			_host.touch();
		ImGui::PopFont();
		w::row("");
		if (ImGui::Button(TR("BTN_SCRIPT_EDITOR"), ImVec2(-FLT_MIN, 0.0f)))
			_host.open_script_editor();
		label_row("PROP_SIZE");
		if (number("##size", sc.size, 0.5f, 1.0, 5000.0, "%.1f")) _host.touch();
		w::row("");
		ImGui::TextDisabled("%s", TR("SCRIPT_HELP"));
		label_row("PROP_TEST");
		_host.script_test(sc);
	}
}
