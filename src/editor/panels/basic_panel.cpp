// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/basic_panel.h"
#include "editor/panels/rows.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cfloat>
#include <string>

namespace w = imgui_widgets;

namespace ui
{
	void BasicPanel::clock(model::ClockWidget& c)
	{
		label_row("PROP_CLOCK_KIND");
		const std::vector<std::string> kinds = { TR("CLOCK_ANALOG"), TR("CLOCK_DIGITAL"), TR("CLOCK_COUNTDOWN"), TR("CLOCK_STOPWATCH") };
		int kind = (int)c.kind;
		if (w::combo("##clock_kind", kinds, kind) && kind >= 0)
			c.kind = (model::ClockWidget::Kind)kind, _host.touch();
		if (c.kind == model::ClockWidget::Kind::Countdown)
		{
			label_row("PROP_CLOCK_MINUTES");
			double minutes = c.seconds / 60.0;
			if (w::number("##clock_minutes", minutes, 0.05f, 0.1, 1440.0, "%.2f min"))
				c.seconds = (float)(minutes * 60.0), _host.touch();
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("PROP_CLOCK_MINUTES_TIP"));
		}
		else if (c.kind != model::ClockWidget::Kind::Stopwatch)
		{
			label_row("PROP_CLOCK_SECONDS");
			if (ImGui::Checkbox("##clock_seconds", &c.show_seconds)) _host.touch();
		}
		label_row("PROP_COLOR");
		if (color_edit("##clock_color", c.color)) _host.touch();
		label_row("PROP_CLOCK_ACCENT");
		if (color_edit("##clock_accent", c.accent)) _host.touch();
		if (background_rows(c.background)) _host.touch();
	}

	void BasicPanel::qr(model::QrWidget& q)
	{
		label_row("PROP_QR_TEXT");
		if (w::input("##qr_text", q.text, "https://")) _host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_QR_TEXT_TIP"));
		label_row("PROP_QR_LEVEL");
		const std::vector<std::string> levels = { "7 %", "15 %", "25 %", "30 %" };
		if (w::combo("##qr_level", levels, q.level)) _host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_QR_LEVEL_TIP"));
		label_row("PROP_COLOR");
		if (color_edit("##qr_color", q.color)) _host.touch();
		if (background_rows(q.background)) _host.touch();
	}

	void BasicPanel::code(model::CodeWidget& c)
	{
		label_row("PROP_CODE");
		ImGui::PushFont(_host.mono_font(), ImGui::GetFontSize());
		_code.set_language(c.language);
		if (_code.edit("##code", c.code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 12.0f), nullptr, false))
			_host.touch();
		ImGui::PopFont();
		label_row("PROP_LANGUAGE");
		static const std::vector<std::string> languages = { "c", "cpp", "csharp", "java", "javascript", "json", "python", "rust", "shell", "sql" };
		if (w::combo("##language", languages, c.language, "-"))
			_host.touch();
		label_row("PROP_SIZE");
		if (number("##size", c.size, 0.5f, 1.0, 5000.0, "%.1f")) _host.touch();
	}

	bool BasicPanel::drawing(model::DrawingWidget& d)
	{
		label_row("PROP_FILE");
		if (path_button("drawing", d.file) && _host.import_drawing(d))
			_host.touch();
		if (background_rows(d.background)) _host.touch();
		label_row("PROP_ONE_COLOR");
		bool one = (d.tint & 0xFF) != 0;
		if (ImGui::Checkbox("##one_color", &one))
			d.tint = one ? 0xFFFFFFFF : 0, _host.touch();
		if (one)
		{
			label_row("PROP_COLOR");
			if (color_edit("##tint", d.tint))
			{
				d.tint |= 1;									// fully transparent would mean its own colours
				_host.touch();
			}
		}
		label_row("PROP_THIN_LINES");
		if (number("##line_width", d.line_width, 0.05f, 0.1, 100.0, "%.1f")) _host.touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_THIN_LINES_TIP"));
		w::row("");
		const bool split = ImGui::Button(TR("BTN_SPLIT_DRAWING"), ImVec2(-FLT_MIN, 0.0f));
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_SPLIT_DRAWING_TIP"));
		return split;
	}
}
