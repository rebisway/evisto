// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Instruments: the channels they read and their properties. A channel is a name of the values the scripts write
// (ui.shared, ui.data) and the forms fill in; the same name in two widgets connects them.

#include "ui/app.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "ui/fields.h"
#include <cfloat>
#include <cstdlib>
#include <cstdio>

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

	// The rows of the channel: the name, typed or picked among the names the scripts, the forms and the controls have
	// written, then what it holds now. `writes`: the channel of a control, which it fills itself
	bool App::channel_rows(std::string& channel, bool writes)
	{
		bool changed = false;
		label_row("PROP_CHANNEL");
		ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 2.2f);
		changed |= w::input("##channel", channel, TR("PROP_CHANNEL_HINT"));
		ImGui::SetItemTooltip("%s", TR(writes ? "PROP_CHANNEL_OUT_TIP" : "PROP_CHANNEL_TIP"));
		ImGui::SameLine();
		if (ImGui::ArrowButton("##channels", ImGuiDir_Down))
			ImGui::OpenPopup("##channel_list");
		if (ImGui::BeginPopup("##channel_list"))
		{
			const std::vector<std::string> names = _fields.names();
			if (names.empty())
				ImGui::TextDisabled("%s", TR("PROP_CHANNEL_NONE"));
			for (const std::string& name : names)
				if (ImGui::Selectable(name.c_str(), name == channel))
					channel = name, changed = true;
			ImGui::EndPopup();
		}
		double now = 0.0;
		const bool present = !channel.empty() && channel_value(channel, now);
		w::row("");
		char figure[48];
		std::snprintf(figure, sizeof(figure), "%g", now);
		if (present)
			ImGui::TextDisabled("%s", i18n::fmt(TR("PROP_CHANNEL_NOW"), figure).c_str());
		else
			ImGui::TextDisabled("%s", TR(channel.empty() ? (writes ? "PROP_CHANNEL_NEEDED" : "PROP_CHANNEL_EMPTY") : "PROP_CHANNEL_MISSING"));
		return changed;
	}

	void App::control_properties(model::ControlWidget& c)
	{
		using Kind = model::ControlWidget::Kind;
		label_row("PROP_CONTROL_KIND");
		const std::vector<std::string> kinds = { TR("CONTROL_SWITCH"), TR("CONTROL_BUTTON"), TR("CONTROL_SLIDER"), TR("CONTROL_KNOB"), TR("CONTROL_SELECTOR") };
		int kind = (int)c.kind;
		if (w::combo("##control_kind", kinds, kind))
		{
			c.kind = (Kind)kind;
			if (c.kind == Kind::Selector && c.options.empty())
				c.options = { TR("CONTROL_SAMPLE_OFF"), "1", "2", "3" };
			c.value = c.clamp(c.value);
			touch();
		}
		if (channel_rows(c.channel, true))
			touch();
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##control_label", c.label, "")) touch();
		label_row("PROP_CONTROL_START");
		switch (c.kind)
		{
		case Kind::Switch:
		case Kind::Button:
		{
			bool on = c.value > 0.5;
			if (ImGui::Checkbox("##control_on", &on))
				c.value = on ? 1.0 : 0.0, touch();
			if (c.kind == Kind::Button)
			{
				label_row("PROP_CONTROL_LATCH");
				if (ImGui::Checkbox("##latch", &c.latch)) touch();
			}
			break;
		}
		case Kind::Selector:
		{
			int at = (int)c.value;
			std::vector<std::string> names;
			for (int i = 0; i < c.positions(); i++)
				names.push_back(i < (int)c.options.size() ? c.options[i] : std::to_string(i));
			if (w::combo("##control_start", names, at))
				c.value = at, touch();
			label_row("PROP_CONTROL_POSITIONS");
			std::string text;
			for (const std::string& o : c.options)
				text += (text.empty() ? "" : "\n") + o;
			if (multiline_field("##positions", text, ImVec2(-FLT_MIN, 0.0f)))
			{
				c.options.clear();
				size_t p = 0;
				while (p <= text.size())
				{
					const size_t e = std::min(text.find('\n', p), text.size());
					if (e > p)
						c.options.push_back(text.substr(p, e - p));
					p = e + 1;
				}
				c.value = c.clamp(c.value);
				touch();
			}
			ImGui::SetItemTooltip("%s", TR("PROP_CONTROL_POSITIONS_TIP"));
			break;
		}
		default:
			if (w::number("##control_value", c.value, 0.1f, -1e12, 1e12, "%g"))
				c.value = c.clamp(c.value), touch();
			label_row("PROP_INSTRUMENT_MIN");
			if (w::number("##control_min", c.min, 0.1f, -1e12, 1e12, "%g")) touch();
			label_row("PROP_INSTRUMENT_MAX");
			if (w::number("##control_max", c.max, 0.1f, -1e12, 1e12, "%g")) touch();
			if (c.max == c.min)
				c.max = c.min + 1.0;
			label_row("PROP_CONTROL_STEP");
			if (w::number("##control_step", c.step, 0.01f, 0.0, 1e12, "%g")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONTROL_STEP_TIP"));
			label_row("PROP_INSTRUMENT_DECIMALS");
			{
				double decimals = c.decimals;
				if (w::number("##control_decimals", decimals, 0.05f, 0.0, 6.0, "%.0f"))
					c.decimals = (int)decimals, touch();
			}
			label_row("PROP_INSTRUMENT_UNIT");
			if (w::input("##control_unit", c.unit, "")) touch();
			break;
		}
		label_row("PROP_COLOR");
		if (color_edit("##control_color", c.color)) touch();
		label_row("PROP_CONTROL_ACCENT");
		if (color_edit("##control_accent", c.accent)) touch();
		if (background_rows(c.background)) touch();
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

		if (channel_rows(m.channel, false))
			touch();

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

namespace ui
{
	void App::use_control(const model::ControlWidget& c, ImVec2 lo, ImVec2 hi, bool live)
	{
		using Kind = model::ControlWidget::Kind;
		if (c.channel.empty())
			return;
		// the first value, written when the talk shows the control
		if (live && !_fields.value(c.channel))
			form_set(c.channel, json::Value::of(c.value), false);
		ImGui::SetCursorScreenPos(lo);
		ImGui::InvisibleButton("##control", ImVec2(std::max(hi.x - lo.x, 1.0f), std::max(hi.y - lo.y, 1.0f)));
		if (!live)
			return;
		if (ImGui::IsItemHovered())
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		const double current = _renderer.control_value(c);
		double next = current;
		switch (c.kind)
		{
		case Kind::Switch:
			if (ImGui::IsItemActivated())
				next = current > 0.5 ? 0.0 : 1.0;
			break;
		case Kind::Button:
			if (c.latch)
			{
				if (ImGui::IsItemActivated())
					next = current > 0.5 ? 0.0 : 1.0;
			}
			else if (ImGui::IsItemActivated())
				next = 1.0;
			else if (ImGui::IsItemDeactivated())
				next = 0.0;
			break;
		default:
			if (ImGui::IsItemActive())
				next = view::Renderer::control_value_at(c, lo, hi, ImGui::GetIO().MousePos, current);
			break;
		}
		if (next != current)
			form_set(c.channel, json::Value::of(next), true);
	}
}

namespace ui
{
	std::string App::new_channel_name(const std::string& stem) const
	{
		for (int n = 1;; n++)
		{
			const std::string name = stem + std::to_string(n);
			bool used = false;
			for (const auto& slide : _presentation.slides)
				for (const auto& w : slide.widgets)
					if (w->type() == model::WidgetType::Control && static_cast<const model::ControlWidget&>(*w).channel == name)
						used = true;
			if (!used)
				return name;
		}
	}
}
