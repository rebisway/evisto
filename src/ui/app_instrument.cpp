// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Instruments: the channels they read and their properties. A channel is a name of the values the scripts write
// (ui.shared, ui.data) and the forms fill in; the same name in two widgets connects them.

#include "ui/app.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "ui/fields.h"
#include <cfloat>
#include <cstdlib>

namespace w = imgui_widgets;

namespace ui
{
	// A number, a boolean (0 or 1) or a text that reads as a number
	bool App::channel_value(const std::string& name, double& out) const
	{
		const json::Value* v = _fields.value(name);
		if (!v)
			return false;
		switch (v->type)
		{
		case json::Value::Number: out = v->number; return true;
		case json::Value::Bool: out = v->boolean ? 1.0 : 0.0; return true;
		case json::Value::String:
		{
			char* end = nullptr;
			const double d = std::strtod(v->string.c_str(), &end);
			if (end == v->string.c_str())
				return false;
			out = d;
			return true;
		}
		default: return false;
		}
	}

	void App::instrument_properties(model::InstrumentWidget& m)
	{
		using Kind = model::InstrumentWidget::Kind;
		const float em = ImGui::GetFontSize();
		label_row("PROP_INSTRUMENT_KIND");
		const std::vector<std::string> kinds = { TR("INSTRUMENT_DIAL"), TR("INSTRUMENT_DIGITAL"), TR("INSTRUMENT_THERMOMETER"), TR("INSTRUMENT_BAR"),
			TR("INSTRUMENT_RING"), TR("INSTRUMENT_LED"), TR("INSTRUMENT_METER") };
		int kind = (int)m.kind;
		if (w::combo("##instrument_kind", kinds, kind))
			m.kind = (Kind)kind, touch();

		// the channel: typed, or picked among the names the scripts and the forms have written
		label_row("PROP_CHANNEL");
		ImGui::SetNextItemWidth(-em * 2.2f);
		if (w::input("##channel", m.channel, TR("PROP_CHANNEL_HINT")))
			touch();
		ImGui::SetItemTooltip("%s", TR("PROP_CHANNEL_TIP"));
		ImGui::SameLine();
		if (ImGui::ArrowButton("##channels", ImGuiDir_Down))
			ImGui::OpenPopup("##channel_list");
		if (ImGui::BeginPopup("##channel_list"))
		{
			const std::vector<std::string> names = _fields.names();
			if (names.empty())
				ImGui::TextDisabled("%s", TR("PROP_CHANNEL_NONE"));
			for (const std::string& name : names)
				if (ImGui::Selectable(name.c_str(), name == m.channel))
					m.channel = name, touch();
			ImGui::EndPopup();
		}
		double now = 0.0;
		const bool present = !m.channel.empty() && channel_value(m.channel, now);
		w::row("");
		if (present)
			ImGui::TextDisabled("%s", i18n::fmt(TR("PROP_CHANNEL_NOW"), std::to_string(now).c_str()).c_str());
		else
			ImGui::TextDisabled("%s", TR(m.channel.empty() ? "PROP_CHANNEL_EMPTY" : "PROP_CHANNEL_MISSING"));

		label_row("PROP_INSTRUMENT_VALUE");
		if (w::number("##instrument_value", m.value, 0.1f, -1e12, 1e12, "%g")) touch();
		ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_VALUE_TIP"));
		if (m.kind == Kind::Led)
		{
			label_row("PROP_INSTRUMENT_THRESHOLD");
			if (w::number("##instrument_threshold", m.threshold, 0.1f, -1e12, 1e12, "%g")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_THRESHOLD_TIP"));
		}
		else
		{
			label_row("PROP_INSTRUMENT_MIN");
			if (w::number("##instrument_min", m.min, 0.1f, -1e12, 1e12, "%g")) touch();
			label_row("PROP_INSTRUMENT_MAX");
			if (w::number("##instrument_max", m.max, 0.1f, -1e12, 1e12, "%g")) touch();
			if (m.max == m.min)
				m.max = m.min + 1.0;
			label_row("PROP_INSTRUMENT_DECIMALS");
			double decimals = m.decimals;
			if (w::number("##instrument_decimals", decimals, 0.05f, 0.0, 6.0, "%.0f"))
				m.decimals = (int)decimals, touch();
			label_row("PROP_INSTRUMENT_UNIT");
			if (w::input("##instrument_unit", m.unit, "km/h, °C, bar, V...")) touch();
		}
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##instrument_label", m.label, "")) touch();

		// the conversion of the value of the channel
		label_row("PROP_INSTRUMENT_SCALE");
		if (w::number("##instrument_scale", m.scale, 0.01f, -1e12, 1e12, "%g")) touch();
		ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_SCALE_TIP"));
		label_row("PROP_INSTRUMENT_OFFSET");
		if (w::number("##instrument_offset", m.offset, 0.1f, -1e12, 1e12, "%g")) touch();
		ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_SCALE_TIP"));

		if (m.kind != Kind::Led)
		{
			// the zones: a check box, then the value from which the zone starts
			label_row("PROP_INSTRUMENT_WARN");
			if (ImGui::Checkbox("##use_warn", &m.use_warn)) touch();
			ImGui::SameLine();
			ImGui::BeginDisabled(!m.use_warn);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::number("##instrument_warn", m.warn, 0.1f, -1e12, 1e12, "%g")) touch();
			ImGui::EndDisabled();
			label_row("PROP_INSTRUMENT_ALARM");
			if (ImGui::Checkbox("##use_alarm", &m.use_alarm)) touch();
			ImGui::SameLine();
			ImGui::BeginDisabled(!m.use_alarm);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::number("##instrument_alarm", m.alarm, 0.1f, -1e12, 1e12, "%g")) touch();
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_ZONES_TIP"));
		}
		label_row("PROP_COLOR");
		if (color_edit("##instrument_color", m.color)) touch();
		label_row(m.kind == Kind::Led ? "PROP_INSTRUMENT_LIT" : "PROP_INSTRUMENT_ACCENT");
		if (color_edit("##instrument_accent", m.accent)) touch();
		if (background_rows(m.background)) touch();
	}
}
