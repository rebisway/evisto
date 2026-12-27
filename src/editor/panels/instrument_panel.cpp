// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/instrument_panel.h"
#include "editor/panels/rows.h"
#include "model/formula.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include <algorithm>
#include <cfloat>

namespace w = imgui_widgets;

namespace ui
{
	void InstrumentPanel::control(model::ControlWidget& c)
	{
		using Kind = model::ControlWidget::Kind;
		label_row("PROP_CONTROL_KIND");
		const std::vector<std::string> kinds = { TR("CONTROL_SWITCH"), TR("CONTROL_BUTTON"), TR("CONTROL_SLIDER"), TR("CONTROL_KNOB"), TR("CONTROL_SELECTOR"),
			TR("CONTROL_STEPPER"), TR("CONTROL_RADIO"), TR("CONTROL_STOP"), TR("CONTROL_LEVER"), TR("CONTROL_JOYSTICK"), TR("CONTROL_KEYPAD"), TR("CONTROL_PIANO"), TR("CONTROL_MIXER"), TR("CONTROL_RANGE") };
		int kind = (int)c.kind;
		if (w::combo("##control_kind", kinds, kind))
		{
			c.kind = (Kind)kind;
			if ((c.kind == Kind::Selector || c.kind == Kind::Radio) && c.options.empty())
				c.options = { TR("CONTROL_SAMPLE_OFF"), "1", "2", "3" };
			if (c.kind == Kind::Piano)
				c.min = 48.0, c.max = 72.0, c.value = 0.0, c.step = 0.0, c.decimals = 0;
			if (c.kind == Kind::Mixer && c.options.empty())
				c.options = { _host.new_channel_name("track"), _host.new_channel_name("track") + "b" };
			c.value = c.clamp(c.value);
			_host.touch();
		}
		Expected produced{ Expected::Number, c.min, c.max, {}, c.unit };
		if (c.kind == Kind::Switch || c.kind == Kind::Button || c.kind == Kind::Stop || c.kind == Kind::Lever) produced = { Expected::Switch };
		else if (c.kind == Kind::Selector || c.kind == Kind::Radio) produced = { Expected::Index };
		else if (c.kind == Kind::Piano) produced = { Expected::Note };
		if (_host.channel_rows(c.channel, true, c.kind == Kind::Joystick ? "PROP_CHANNEL_X" : c.kind == Kind::Range ? "PROP_CHANNEL_LOW" : "PROP_CHANNEL", produced))
			_host.touch();
		if (c.kind == Kind::Joystick && _host.channel_rows(c.channel_y, true, "PROP_CHANNEL_Y", produced))
			_host.touch();
		if (c.kind == Kind::Range && _host.channel_rows(c.channel_y, true, "PROP_CHANNEL_HIGH", produced))
			_host.touch();
		if (c.kind == Kind::Piano)
		{
			if (_host.typed_port_row(TR("MIDI_IN_BUS"), c.midi_in_bus, model::PortType::Midi)) _host.touch();
			if (_host.typed_port_row(TR("MIDI_OUT_BUS"), c.midi_out_bus, model::PortType::Midi)) _host.touch();
		}
		if (c.kind == Kind::Mixer)
		{
			// one channel per line, a strip each
			label_row("PROP_MIXER_STRIPS");
			std::string text;
			for (const std::string& o : c.options)
				text += (text.empty() ? "" : "\n") + o;
			if (multiline_field("##strips", text, ImVec2(-FLT_MIN, 0.0f)))
			{
				c.options.clear();
				size_t p = 0;
				while (p <= text.size() && c.options.size() < 32)
				{
					const size_t e = std::min(text.find('\n', p), text.size());
					if (e > p)
						c.options.push_back(text.substr(p, e - p));
					p = e + 1;
				}
				_host.touch();
			}
			ImGui::SetItemTooltip("%s", TR("PROP_MIXER_STRIPS_TIP"));
			c.audio_inputs.resize(c.options.size());
			for (int i = 0; i < (int)c.audio_inputs.size(); i++)
			{
				ImGui::PushID(i);
				if (_host.typed_port_row(std::string(TR("AUDIO_IN")) + " " + std::to_string(i + 1), c.audio_inputs[i], model::PortType::Audio)) _host.touch();
				ImGui::PopID();
			}
			if (_host.typed_port_row(TR("AUDIO_OUT"), c.audio_out, model::PortType::Audio)) _host.touch();
		}
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##control_label", c.label, "")) _host.touch();
		label_row("PROP_CONTROL_START");
		switch (c.kind)
		{
		case Kind::Switch:
		case Kind::Button:
		case Kind::Stop:
		case Kind::Lever:
		{
			bool on = c.value != 0.0;
			if (ImGui::Checkbox("##control_on", &on))
				c.value = on ? 1.0 : 0.0, _host.touch();
			if (c.kind == Kind::Button)
			{
				label_row("PROP_CONTROL_LATCH");
				if (ImGui::Checkbox("##latch", &c.latch)) _host.touch();
			}
			break;
		}
		case Kind::Selector:
		case Kind::Radio:
		{
			int at = (int)c.value;
			std::vector<std::string> names;
			for (int i = 0; i < c.positions(); i++)
				names.push_back(i < (int)c.options.size() ? c.options[i] : std::to_string(i));
			if (w::combo("##control_start", names, at))
				c.value = at, _host.touch();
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
				_host.touch();
			}
			ImGui::SetItemTooltip("%s", TR("PROP_CONTROL_POSITIONS_TIP"));
			break;
		}
		case Kind::Piano:
		{
			// the range of its keys, as MIDI notes
			ImGui::TextDisabled("%s", TR("PROP_PIANO_NONE"));
			label_row("PROP_PIANO_LOW");
			if (w::number("##piano_low", c.min, 0.1f, 0.0, 126.0, "%.0f")) _host.touch();
			label_row("PROP_PIANO_HIGH");
			if (w::number("##piano_high", c.max, 0.1f, 1.0, 127.0, "%.0f")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_PIANO_RANGE_TIP"));
			break;
		}
		default:
			if (w::number("##control_value", c.value, 0.1f, -1e12, 1e12, "%g"))
				c.value = c.clamp(c.value), _host.touch();
			if (c.kind == Kind::Range)
			{
				label_row("PROP_CONTROL_HIGH");
				if (w::number("##control_high", c.high, 0.1f, -1e12, 1e12, "%g"))
					c.high = c.clamp(c.high), _host.touch();
			}
			if (c.kind == Kind::Slider || c.kind == Kind::Knob || c.kind == Kind::Range)
			{
				label_row("PROP_CONTROL_LOG");
				if (ImGui::Checkbox("##control_log", &c.log)) _host.touch();
				ImGui::SetItemTooltip("%s", TR("PROP_CONTROL_LOG_TIP"));
			}
			label_row("PROP_INSTRUMENT_MIN");
			if (w::number("##control_min", c.min, 0.1f, -1e12, 1e12, "%g")) _host.touch();
			label_row("PROP_INSTRUMENT_MAX");
			if (w::number("##control_max", c.max, 0.1f, -1e12, 1e12, "%g")) _host.touch();
			if (c.max == c.min)
				c.max = c.min + 1.0;
			label_row("PROP_CONTROL_STEP");
			if (w::number("##control_step", c.step, 0.01f, 0.0, 1e12, "%g")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_CONTROL_STEP_TIP"));
			label_row("PROP_INSTRUMENT_DECIMALS");
			{
				double decimals = c.decimals;
				if (w::number("##control_decimals", decimals, 0.05f, 0.0, 6.0, "%.0f"))
					c.decimals = (int)decimals, _host.touch();
			}
			label_row("PROP_INSTRUMENT_UNIT");
			if (w::input("##control_unit", c.unit, "")) _host.touch();
			break;
		}
		label_row("PROP_COLOR");
		if (color_edit("##control_color", c.color)) _host.touch();
		label_row("PROP_CONTROL_ACCENT");
		if (color_edit("##control_accent", c.accent)) _host.touch();
		if (background_rows(c.background)) _host.touch();
	}

	void InstrumentPanel::instrument(model::InstrumentWidget& m)
	{
		using Kind = model::InstrumentWidget::Kind;
		const float em = ImGui::GetFontSize();
		label_row("PROP_INSTRUMENT_KIND");
		const std::vector<std::string> kinds = { TR("INSTRUMENT_DIAL"), TR("INSTRUMENT_DIGITAL"), TR("INSTRUMENT_THERMOMETER"), TR("INSTRUMENT_BAR"),
			TR("INSTRUMENT_RING"), TR("INSTRUMENT_LED"), TR("INSTRUMENT_METER"), TR("INSTRUMENT_PANEL"), TR("INSTRUMENT_TANK"), TR("INSTRUMENT_TREND"),
			TR("INSTRUMENT_COMPASS"), TR("INSTRUMENT_VU"), TR("INSTRUMENT_SEGMENTS"), TR("INSTRUMENT_XY"),
			TR("INSTRUMENT_LIGHT"), TR("INSTRUMENT_PIPE"), TR("INSTRUMENT_PUMP"), TR("INSTRUMENT_VALVE"), TR("INSTRUMENT_ALARMS"),
			TR("INSTRUMENT_PLOT"), TR("INSTRUMENT_PENDULUM"), TR("INSTRUMENT_SPRING"), TR("INSTRUMENT_FORMATTED"), TR("INSTRUMENT_POSITIONS"), TR("INSTRUMENT_TABLE"), TR("INSTRUMENT_ANALYZER"), TR("INSTRUMENT_VECTOR"),
			TR("INSTRUMENT_SCOPE"), TR("INSTRUMENT_SPECTROGRAM"), TR("INSTRUMENT_FILE"), TR("INSTRUMENT_CHRONOGRAM"), TR("INSTRUMENT_KPI"),
			TR("INSTRUMENT_ALARM_MAP"), TR("INSTRUMENT_HORIZON"), TR("INSTRUMENT_EQUATION"), TR("INSTRUMENT_CALENDAR") };
		int kind = (int)m.kind;
		if (w::combo("##instrument_kind", kinds, kind))
			m.kind = (Kind)kind, _host.touch();

		// the range applies to the channel only when its value is shown as it is
		Expected read{ Expected::Number };
		const bool ranged = m.kind != Kind::Digital && m.kind != Kind::Segments && m.kind != Kind::Trend && m.kind != Kind::Led && m.kind != Kind::Light
			&& m.kind != Kind::Alarms && m.kind != Kind::Plot && m.kind != Kind::Compass && m.kind != Kind::Pendulum && m.kind != Kind::Pipe && m.kind != Kind::Pump && m.kind != Kind::Formatted && m.kind != Kind::Positions && m.kind != Kind::Table && m.kind != Kind::File && m.kind != Kind::Chronogram && m.kind != Kind::Kpi && m.kind < Kind::AlarmMap && !m.listens();
		if (ranged && m.scale == 1.0 && m.offset == 0.0) read = { Expected::Number, m.min, m.max };
		if (m.kind == Kind::Vector) read = { Expected::Any };
		else if (m.kind == Kind::Positions) read = { Expected::Index };
		else if (m.kind == Kind::Compass || m.kind == Kind::Pendulum) read.quantity = TR("QTY_ANGLE");
		else if (m.scale == 1.0 && m.offset == 0.0) read.unit = m.unit;
		if (m.listens())
		{
			label_row("PROP_ANALYZER_BUS");
			if (w::input("##bus", m.bus, "")) _host.touch();
		}
		if (m.kind != Kind::Table && m.kind != Kind::Chronogram && m.kind != Kind::AlarmMap && m.kind != Kind::Equation && m.kind != Kind::Calendar && m.kind != Kind::File && !m.listens() && _host.channel_rows(m.channel, false, m.kind == Kind::Xy ? "PROP_CHANNEL_X" : m.kind == Kind::Plot ? "PROP_CHANNEL_A" : "PROP_CHANNEL", read))
			_host.touch();
		if ((m.kind == Kind::Xy || m.kind == Kind::Alarms || m.kind == Kind::Plot) && _host.channel_rows(m.channel_y, false, m.kind == Kind::Xy ? "PROP_CHANNEL_Y" : m.kind == Kind::Plot ? "PROP_CHANNEL_B" : "PROP_CHANNEL_ACK",
			m.kind == Kind::Alarms ? Expected{ Expected::Switch } : read))
			_host.touch();
		if (m.kind == Kind::Horizon && _host.channel_rows(m.channel_y, false, "PROP_CHANNEL_ROLL", read))
			_host.touch();
		if (m.kind == Kind::Equation)
		{
			label_row("PROP_EQUATION");
			if (w::input("##equation", m.format, "E = m c^2")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_EQUATION_TIP"));
		}
		if (m.kind == Kind::Kpi)
		{
			if (_host.channel_rows(m.channel_y, false, "PROP_CHANNEL_TARGET", read))
				_host.touch();
			if (m.channel_y.empty())
			{
				label_row("PROP_KPI_TARGET");
				if (w::number("##target", m.threshold, 0.5f, -1e12, 1e12, "%g")) _host.touch();
			}
		}
		if (m.kind == Kind::File)
		{
			using Mode = model::InstrumentWidget::FileMode;
			label_row("PROP_FILE_MODE");
			const std::vector<std::string> modes = { TR("FILE_TEXT"), TR("FILE_LOG"), TR("FILE_JSON_READ"), TR("FILE_JSON_WRITE") };
			int mode = (int)m.file_mode;
			if (w::combo("##file_mode", modes, mode))
				m.file_mode = (Mode)mode, _host.touch();
			label_row("PROP_FILE");
			if (w::input("##file", m.file, mode == 1 ? "journal.log" : mode >= 2 ? "data.json" : "notes.txt")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_FILE_TIP"));
			if ((m.file_mode == Mode::Text && _host.channel_rows(m.channel, true, "PROP_CHANNEL", { Expected::Any }))
				|| (m.file_mode == Mode::Log && _host.channel_rows(m.channel, false, "PROP_CHANNEL", { Expected::Any })))
				_host.touch();
			if (m.file_mode == Mode::Log && _host.channel_rows(m.channel_y, false, "PROP_FILE_TRIGGER", { Expected::Switch }))
				_host.touch();
			if ((m.file_mode == Mode::Log || m.file_mode == Mode::JsonWrite) && !m.file.empty())
			{
				w::row("");
				bool allowed = _host.file_write_allowed(m.file);
				if (ImGui::Checkbox(TR("FILE_ALLOW"), &allowed))
					_host.allow_file_write(m.file, allowed);
			}
		}
		if (m.kind == Kind::Formatted)
		{
			label_row("PROP_INSTRUMENT_FORMAT");
			if (w::input("##format", m.format, "{}")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_FORMAT_TIP"));
		}
		if (m.kind == Kind::Positions || m.kind == Kind::Table || m.kind == Kind::Chronogram || m.kind == Kind::AlarmMap || m.kind == Kind::Calendar || (m.kind == Kind::File && m.file_mode >= model::InstrumentWidget::FileMode::JsonRead))
		{
			// one name per line
			label_row(m.kind == Kind::Calendar ? "PROP_CALENDAR_DAYS" : m.kind == Kind::Table || m.kind == Kind::Chronogram || m.kind == Kind::AlarmMap ? "PROP_TABLE_CHANNELS" : m.kind == Kind::File ? "PROP_FILE_KEYS" : "PROP_CONTROL_POSITIONS");
			std::string text;
			for (const std::string& o : m.options)
				text += (text.empty() ? "" : "\n") + o;
			if (multiline_field("##positions", text, ImVec2(-FLT_MIN, 0.0f)))
			{
				m.options.clear();
				for (size_t p = 0; p <= text.size() && m.options.size() < 32;)
				{
					const size_t e = std::min(text.find('\n', p), text.size());
					if (e > p)
						m.options.push_back(text.substr(p, e - p));
					p = e + 1;
				}
				_host.touch();
			}
		}
		if (m.kind == Kind::Plot)
		{
			label_row("PROP_PLOT_FORMULA");
			if (w::input("##plot_formula", m.formula, "a * sin(b * x)")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_PLOT_FORMULA_TIP"));
			std::string error;
			double y = 0.0;
			if (!model::formula::evaluate(m.formula, { { "x", 0.0 }, { "a", 0.0 }, { "b", 0.0 }, { "t", 0.0 } }, y, &error))
			{
				w::row("");
				ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", error.c_str());
			}
			label_row("PROP_PLOT_X_MIN");
			if (w::number("##x_min", m.x_min, 0.05f, -1e12, 1e12, "%g")) _host.touch();
			label_row("PROP_PLOT_X_MAX");
			if (w::number("##x_max", m.x_max, 0.05f, -1e12, 1e12, "%g")) _host.touch();
		}

		label_row("PROP_INSTRUMENT_VALUE");
		if (w::number("##instrument_value", m.value, 0.1f, -1e12, 1e12, "%g")) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_VALUE_TIP"));
		if (m.kind == Kind::Led)
		{
			label_row("PROP_INSTRUMENT_THRESHOLD");
			if (w::number("##instrument_threshold", m.threshold, 0.1f, -1e12, 1e12, "%g")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_THRESHOLD_TIP"));
		}
		else
		{
			label_row("PROP_INSTRUMENT_MIN");
			if (w::number("##instrument_min", m.min, 0.1f, -1e12, 1e12, "%g")) _host.touch();
			label_row("PROP_INSTRUMENT_MAX");
			if (w::number("##instrument_max", m.max, 0.1f, -1e12, 1e12, "%g")) _host.touch();
			if (m.max == m.min)
				m.max = m.min + 1.0;
			label_row("PROP_INSTRUMENT_DECIMALS");
			double decimals = m.decimals;
			if (w::number("##instrument_decimals", decimals, 0.05f, 0.0, 6.0, "%.0f"))
				m.decimals = (int)decimals, _host.touch();
			label_row("PROP_INSTRUMENT_UNIT");
			if (w::input("##instrument_unit", m.unit, "km/h, °C, bar, V...")) _host.touch();
		}
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##instrument_label", m.label, "")) _host.touch();

		// the conversion of the value of the channel
		label_row("PROP_INSTRUMENT_SCALE");
		if (w::number("##instrument_scale", m.scale, 0.01f, -1e12, 1e12, "%g")) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_SCALE_TIP"));
		label_row("PROP_INSTRUMENT_OFFSET");
		if (w::number("##instrument_offset", m.offset, 0.1f, -1e12, 1e12, "%g")) _host.touch();
		ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_SCALE_TIP"));

		if (m.kind != Kind::Led)
		{
			// the zones: a check box, then the value from which the zone starts
			label_row("PROP_INSTRUMENT_WARN");
			if (ImGui::Checkbox("##use_warn", &m.use_warn)) _host.touch();
			ImGui::SameLine();
			ImGui::BeginDisabled(!m.use_warn);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::number("##instrument_warn", m.warn, 0.1f, -1e12, 1e12, "%g")) _host.touch();
			ImGui::EndDisabled();
			label_row("PROP_INSTRUMENT_ALARM");
			if (ImGui::Checkbox("##use_alarm", &m.use_alarm)) _host.touch();
			ImGui::SameLine();
			ImGui::BeginDisabled(!m.use_alarm);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::number("##instrument_alarm", m.alarm, 0.1f, -1e12, 1e12, "%g")) _host.touch();
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("%s", TR("PROP_INSTRUMENT_ZONES_TIP"));
		}
		label_row("PROP_COLOR");
		if (color_edit("##instrument_color", m.color)) _host.touch();
		label_row(m.kind == Kind::Led ? "PROP_INSTRUMENT_LIT" : "PROP_INSTRUMENT_ACCENT");
		if (color_edit("##instrument_accent", m.accent)) _host.touch();
		if (background_rows(m.background)) _host.touch();
	}
}
