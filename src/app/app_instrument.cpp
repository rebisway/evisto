// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Instruments: the channels they read and their properties. A channel is a name of the values the scripts write
// (ui.shared, ui.data) and the forms fill in; the same name in two widgets connects them.

#include "model/formula.h"
#include "app/app.h"
#include "app/runtime/channel_manager.h"
#include "app/runtime/core_simulation.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "app/fields.h"
#include <algorithm>
#include <cfloat>
#include <cstdlib>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	bool channel_picker(const model::Fields& fields, std::string& channel)
	{
		bool changed = false;
		if (ImGui::ArrowButton("##channels", ImGuiDir_Down))
			ImGui::OpenPopup("##channel_list");
		if (ImGui::BeginPopup("##channel_list"))
		{
			const std::vector<std::string> names = fields.names();
			ImGui::SeparatorText(TR("PROP_CHANNEL_CONSTANTS"));
			for (const std::string& name : names)
				if (const json::Value* value = model::Fields::constant(name))
				{
					char figure[32];
					std::snprintf(figure, sizeof(figure), "%g", value->number);
					const std::string item = name + " = " + figure + "###" + name;
					if (ImGui::Selectable(item.c_str(), name == channel))
						channel = name, changed = true;
					ImGui::SetItemTooltip("%s", TR("PROP_CHANNEL_CONSTANT_TIP"));
				}
			ImGui::SeparatorText(TR("PROP_CHANNEL_VARIABLES"));
			bool any = false;
			for (const std::string& name : names)
				if (!model::Fields::constant(name))
				{
					any = true;
					if (ImGui::Selectable(name.c_str(), name == channel))
						channel = name, changed = true;
				}
			if (!any)
				ImGui::TextDisabled("%s", TR("PROP_CHANNEL_NONE"));
			ImGui::EndPopup();
		}
		return changed;
	}

	void App::truth_table_properties(model::TruthTableWidget& table)
	{
		using Table = model::TruthTableWidget;
		auto configure = [&](int op, int in, int out) {
			table.configure(op, in, out);
			for (auto& name : table.outputs)
				if (name.empty()) name = new_channel_name("logic");
			touch();
		};
		label_row("TRUTH_MODE");
		int mode = table.op == Table::custom ? 1 : 0;
		if (w::combo("##truth_mode", { TR("TRUTH_LOGIC"), TR("TRUTH_CUSTOM") }, mode))
			configure(mode ? Table::custom : 0, (int)table.inputs.size(), (int)table.outputs.size());
		if (table.op != Table::custom)
		{
			label_row("PROP_BLOCK_OP");
			std::vector<std::string> ops;
			for (int i = 0; i < Table::custom; i++)
				ops.emplace_back(i < 8 ? TR((std::string("LOGIC_") + Table::operation_keys[i]).c_str()) : TR(Table::operation_keys[i]));
			int op = table.op;
			if (w::combo("##truth_op", ops, op)) configure(op, 0, 0);
		}
		else
		{
			int in = (int)table.inputs.size(), out = (int)table.outputs.size();
			label_row("TRUTH_INPUTS");
			if (ImGui::InputInt("##truth_inputs", &in)) configure(Table::custom, std::clamp(in, 1, Table::max_inputs), out);
			label_row("TRUTH_OUTPUTS");
			if (ImGui::InputInt("##truth_outputs", &out)) configure(Table::custom, (int)table.inputs.size(), std::clamp(out, 1, Table::max_outputs));
		}
		for (int group = 0; group < 2; group++)
		{
			auto& channels = group ? table.outputs : table.inputs;
			ImGui::PushID(group);
			for (int i = 0; i < (int)channels.size(); i++)
			{
				ImGui::PushID(i);
				const std::string label = group ? table.output_name(i) : table.input_name(i);
				w::row(i18n::fmt(TR(group ? "TRUTH_OUTPUT" : "PROP_BLOCK_INPUT"), label.c_str()).c_str());
				ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
				if (w::input("##truth_channel", channels[i], TR("PROP_CHANNEL_HINT"))) touch();
				ImGui::SameLine();
				if (channel_picker(_channels->fields(), channels[i])) touch();
				ImGui::PopID();
			}
			ImGui::PopID();
		}

	}

	void App::block_properties(model::BlockWidget& b)
	{
		using Kind = model::BlockWidget::Kind;
		label_row("PROP_BLOCK_KIND");
		const std::vector<std::string> kinds = { TR("BLOCK_GENERATOR"), TR("BLOCK_COMPARE"), TR("BLOCK_LOGIC"), TR("BLOCK_MATH"), TR("BLOCK_TIMER"),
			TR("BLOCK_SMOOTH"), TR("BLOCK_INTEGRATOR"), TR("BLOCK_COUNTER"), TR("BLOCK_PID"),
			TR("BLOCK_FORMULA"), TR("BLOCK_STOPWATCH"), TR("BLOCK_PENDULUM"), TR("BLOCK_SPRING"), TR("BLOCK_RELAY"), TR("BLOCK_FLIP_FLOP"), TR("BLOCK_SHIFT_REGISTER"), TR("BLOCK_BINARY_COUNTER") };
		int kind = (int)b.kind;
		if (w::combo("##block_kind", kinds, kind))
		{
			b.kind = (Kind)kind, b.op = 0;
			if (b.kind == Kind::FlipFlop && b.output_not.empty()) b.output_not = new_channel_name("not_q");
			if (b.bit_register())
			{
				for (auto& name : b.bit_outputs) if (name.empty()) name = new_channel_name("bit");
				if (b.kind == Kind::BinaryCounter && b.inputs[0].channel.empty()) b.inputs[0].value = 1.0;
			}
			touch();
		}
		ImGui::SetItemTooltip("%s", TR(("BLOCK_" + std::string(b.kind == Kind::Generator ? "GENERATOR" : b.kind == Kind::Compare ? "COMPARE" : b.kind == Kind::Logic ? "LOGIC"
			: b.kind == Kind::Math ? "MATH" : b.kind == Kind::Timer ? "TIMER" : b.kind == Kind::Smooth ? "SMOOTH" : b.kind == Kind::Integrator ? "INTEGRATOR"
			: b.kind == Kind::Counter ? "COUNTER" : b.kind == Kind::Formula ? "FORMULA" : b.kind == Kind::Stopwatch ? "STOPWATCH" : b.kind == Kind::Pendulum ? "PENDULUM" : b.kind == Kind::Spring ? "SPRING" : b.kind == Kind::Relay ? "RELAY" : b.kind == Kind::FlipFlop ? "FLIP_FLOP" : b.kind == Kind::ShiftRegister ? "SHIFT_REGISTER" : b.kind == Kind::BinaryCounter ? "BINARY_COUNTER" : "PID") + "_TIP").c_str()));
		// the operation, for the kinds that have several
		std::vector<std::string> ops;
		switch (b.kind)
		{
		case Kind::Generator: ops = { TR("WAVE_SINE"), TR("WAVE_SQUARE"), TR("WAVE_TRIANGLE"), TR("WAVE_SAW"), TR("WAVE_RANDOM") }; break;
		case Kind::Logic: for (const char* name : model::logic_names) ops.emplace_back(TR((std::string("LOGIC_") + name).c_str())); break;
		case Kind::Math: ops = { "A + B", "A \xe2\x88\x92 B", "A \xc3\x97 B", "A \xc3\xb7 B", "min(A, B)", "max(A, B)", "|A|" }; break;
		case Kind::Timer: ops = { TR("TIMER_DELAY"), TR("TIMER_PULSE"), TR("TIMER_BLINK") }; break;
		case Kind::Stopwatch: ops = { TR("STOPWATCH_WHILE"), TR("STOPWATCH_TOGGLE") }; break;
		case Kind::Relay: ops = { TR("RELAY_NO"), TR("RELAY_NC") }; break;
		case Kind::FlipFlop: for (const char* name : model::BlockWidget::flip_names) ops.emplace_back(name); break;
		default: break;
		}
		if (!ops.empty())
		{
			label_row("PROP_BLOCK_OP");
			if (w::combo("##block_op", ops, b.op))
				touch();
		}
		if (b.bit_register())
		{
			label_row("PROP_BIT_COUNT");
			int bits = (int)b.bit_outputs.size();
			if (ImGui::InputInt("##bits", &bits))
			{
				b.bit_outputs.resize(std::clamp(bits, 1, model::BlockWidget::max_bits));
				for (auto& name : b.bit_outputs) if (name.empty()) name = new_channel_name("bit");
				touch();
			}
		}
		// The generator EN port is the common activation property; other inputs have their own channels.
		for (int i = 0; b.kind != Kind::Generator && i < b.input_count(); i++)
		{
			ImGui::PushID(i);
			const std::string name = b.kind == Kind::Relay ? TR(i == 0 ? "RELAY_SIGNAL" : "RELAY_TRIGGER") : i18n::fmt(TR("PROP_BLOCK_INPUT"), b.input_name(i));
			w::row(name.c_str());
			ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 5.5f);
			if (w::input("##in", b.inputs[i].channel, TR("PROP_CHANNEL_HINT")))
				touch();
			ImGui::SetItemTooltip("%s", TR(b.kind == Kind::Relay ? (i == 0 ? "RELAY_SIGNAL_TIP" : "RELAY_TRIGGER_TIP") : "PROP_BLOCK_INPUT_TIP"));
			ImGui::SameLine();
			if (channel_picker(_channels->fields(), b.inputs[i].channel)) touch();
			ImGui::SameLine();
			ImGui::BeginDisabled(!b.inputs[i].channel.empty());
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::number("##fixed", b.inputs[i].value, 0.1f, -1e12, 1e12, "%g"))
				touch();
			ImGui::EndDisabled();
			ImGui::PopID();
		}
		for (int i = 0; i < b.output_count(); i++)
		{
			ImGui::PushID(i);
			std::string& output = b.output_channel(i);
			if (b.sequential())
				w::row(i18n::fmt(TR("TRUTH_OUTPUT"), b.output_name(i).c_str()).c_str());
			else label_row("PROP_BLOCK_OUTPUT");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##block_out", output, TR("PROP_CHANNEL_HINT"))) touch();
			ImGui::SetItemTooltip("%s", TR(model::Fields::constant(output) ? "PROP_CHANNEL_CONSTANT_TIP" : "PROP_CHANNEL_OUT_TIP"));
			ImGui::SameLine();
			ImGui::PushID("block_output");
			if (channel_picker(_channels->fields(), output)) touch();
			ImGui::PopID();
			const json::Value* constant = model::Fields::constant(output);
			w::row("");
			char figure[48];
			const double current = _simulation->block_output(b);
			const double value = i == 0 ? current : b.bit_register() ? double(((unsigned)current >> (i - 1)) & 1u) : b.active && current == 0.0 ? 1.0 : 0.0;
			std::snprintf(figure, sizeof(figure), "%g", constant ? constant->number : value);
			ImGui::TextDisabled("%s", i18n::fmt(TR(constant ? "PROP_CHANNEL_CONSTANT" : "PROP_CHANNEL_NOW"), figure).c_str());
			ImGui::PopID();
		}
		auto number_row = [&](const char* key, double& v, double lo, double hi) {
			label_row(key);
			if (w::number((std::string("##") + key).c_str(), v, 0.05f, lo, hi, "%g"))
				touch();
		};
		switch (b.kind)
		{
		case Kind::Generator:
			number_row("PROP_BLOCK_PERIOD", b.period, 0.01, 1e6);
			number_row("PROP_BLOCK_AMPLITUDE", b.amplitude, -1e12, 1e12);
			number_row("PROP_BLOCK_OFFSET", b.offset, -1e12, 1e12);
			break;
		case Kind::Compare:
			number_row("PROP_INSTRUMENT_THRESHOLD", b.threshold, -1e12, 1e12);
			number_row("PROP_BLOCK_HYSTERESIS", b.hysteresis, 0.0, 1e12);
			break;
		case Kind::Timer: number_row("PROP_BLOCK_DURATION", b.period, 0.01, 1e6); break;
		case Kind::Smooth: number_row("PROP_BLOCK_TAU", b.period, 0.01, 1e6); break;
		case Kind::Integrator:
			number_row("PROP_BLOCK_GAIN", b.gain, -1e12, 1e12);
			number_row("PROP_INSTRUMENT_MIN", b.min, -1e12, 1e12);
			number_row("PROP_INSTRUMENT_MAX", b.max, -1e12, 1e12);
			break;
		case Kind::Pendulum: number_row("PROP_BLOCK_START_ANGLE", b.amplitude, -180.0, 180.0); break;
		case Kind::Spring: number_row("PROP_BLOCK_START_POSITION", b.amplitude, -1e12, 1e12); break;
		case Kind::Formula:
		{
			label_row("PROP_BLOCK_FORMULA");
			if (w::input("##formula", b.formula, "a * b + c")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_BLOCK_FORMULA_TIP"));
			// a fault is shown where it is, with the inputs at their present values
			std::string error;
			double v = 0.0;
			if (!model::formula::evaluate(b.formula, { { "a", 0.0 }, { "b", 0.0 }, { "c", 0.0 }, { "t", 0.0 }, { "dt", 0.0 }, { "out", 0.0 } }, v, &error))
			{
				w::row("");
				ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", error.c_str());
			}
			break;
		}
		case Kind::FlipFlop:
			label_row("FLIP_INITIAL_Q");
			if (ImGui::Checkbox("##initial_q", &b.initial_q)) touch();
			break;
		case Kind::Pid:
			number_row("PROP_BLOCK_KP", b.kp, -1e12, 1e12);
			number_row("PROP_BLOCK_KI", b.ki, -1e12, 1e12);
			number_row("PROP_BLOCK_KD", b.kd, -1e12, 1e12);
			number_row("PROP_INSTRUMENT_MIN", b.min, -1e12, 1e12);
			number_row("PROP_INSTRUMENT_MAX", b.max, -1e12, 1e12);
			break;
		default: break;
		}
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##block_label", b.label, "")) touch();
		label_row("PROP_CONTROL_ACCENT");
		if (color_edit("##block_accent", b.accent)) touch();
	}

	// The rows of the channel: the name, typed or picked among the names the scripts, the forms and the controls have
	// written, then what it holds now. `writes`: the channel of a control, which it fills itself
	bool App::channel_rows(std::string& channel, bool writes, const char* label)
	{
		bool changed = false;
		ImGui::PushID(label);
		label_row(label);
		ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 2.2f);
		changed |= w::input("##channel", channel, TR("PROP_CHANNEL_HINT"));
		ImGui::SetItemTooltip("%s", TR(model::Fields::constant(channel) ? "PROP_CHANNEL_CONSTANT_TIP" : writes ? "PROP_CHANNEL_OUT_TIP" : "PROP_CHANNEL_TIP"));
		ImGui::SameLine();
		changed |= channel_picker(_channels->fields(), channel);
		double now = 0.0;
		const bool present = !channel.empty() && _channels->number(channel, now);
		w::row("");
		char figure[48];
		std::snprintf(figure, sizeof(figure), "%g", now);
		if (present)
			ImGui::TextDisabled("%s", i18n::fmt(TR(model::Fields::constant(channel) ? "PROP_CHANNEL_CONSTANT" : "PROP_CHANNEL_NOW"), figure).c_str());
		else
			ImGui::TextDisabled("%s", TR(channel.empty() ? (writes ? "PROP_CHANNEL_NEEDED" : "PROP_CHANNEL_EMPTY") : "PROP_CHANNEL_MISSING"));
		ImGui::PopID();
		return changed;
	}

	void App::control_properties(model::ControlWidget& c)
	{
		using Kind = model::ControlWidget::Kind;
		label_row("PROP_CONTROL_KIND");
		const std::vector<std::string> kinds = { TR("CONTROL_SWITCH"), TR("CONTROL_BUTTON"), TR("CONTROL_SLIDER"), TR("CONTROL_KNOB"), TR("CONTROL_SELECTOR"),
			TR("CONTROL_STEPPER"), TR("CONTROL_RADIO"), TR("CONTROL_STOP"), TR("CONTROL_LEVER"), TR("CONTROL_JOYSTICK"), TR("CONTROL_KEYPAD"), TR("CONTROL_PIANO"), TR("CONTROL_MIXER") };
		int kind = (int)c.kind;
		if (w::combo("##control_kind", kinds, kind))
		{
			c.kind = (Kind)kind;
			if ((c.kind == Kind::Selector || c.kind == Kind::Radio) && c.options.empty())
				c.options = { TR("CONTROL_SAMPLE_OFF"), "1", "2", "3" };
			if (c.kind == Kind::Piano)
				c.min = 48.0, c.max = 72.0, c.value = 0.0, c.step = 0.0, c.decimals = 0;
			if (c.kind == Kind::Mixer && c.options.empty())
				c.options = { new_channel_name("track"), new_channel_name("track") + "b" };
			c.value = c.clamp(c.value);
			touch();
		}
		if (channel_rows(c.channel, true, c.kind == Kind::Joystick ? "PROP_CHANNEL_X" : "PROP_CHANNEL"))
			touch();
		if (c.kind == Kind::Joystick && channel_rows(c.channel_y, true, "PROP_CHANNEL_Y"))
			touch();
		if (c.kind == Kind::Piano)
		{
			if (typed_port_row(TR("MIDI_IN_BUS"), c.midi_in_bus, model::PortType::Midi)) touch();
			if (typed_port_row(TR("MIDI_OUT_BUS"), c.midi_out_bus, model::PortType::Midi)) touch();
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
				touch();
			}
			ImGui::SetItemTooltip("%s", TR("PROP_MIXER_STRIPS_TIP"));
			c.audio_inputs.resize(c.options.size());
			for (int i = 0; i < (int)c.audio_inputs.size(); i++)
			{
				ImGui::PushID(i);
				if (typed_port_row(std::string(TR("AUDIO_IN")) + " " + std::to_string(i + 1), c.audio_inputs[i], model::PortType::Audio)) touch();
				ImGui::PopID();
			}
			if (typed_port_row(TR("AUDIO_OUT"), c.audio_out, model::PortType::Audio)) touch();
		}
		label_row("PROP_INSTRUMENT_LABEL");
		if (w::input("##control_label", c.label, "")) touch();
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
				c.value = on ? 1.0 : 0.0, touch();
			if (c.kind == Kind::Button)
			{
				label_row("PROP_CONTROL_LATCH");
				if (ImGui::Checkbox("##latch", &c.latch)) touch();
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
		case Kind::Piano:
		{
			// the range of its keys, as MIDI notes
			ImGui::TextDisabled("%s", TR("PROP_PIANO_NONE"));
			label_row("PROP_PIANO_LOW");
			if (w::number("##piano_low", c.min, 0.1f, 0.0, 126.0, "%.0f")) touch();
			label_row("PROP_PIANO_HIGH");
			if (w::number("##piano_high", c.max, 0.1f, 1.0, 127.0, "%.0f")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_PIANO_RANGE_TIP"));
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
			TR("INSTRUMENT_RING"), TR("INSTRUMENT_LED"), TR("INSTRUMENT_METER"), TR("INSTRUMENT_PANEL"), TR("INSTRUMENT_TANK"), TR("INSTRUMENT_TREND"),
			TR("INSTRUMENT_COMPASS"), TR("INSTRUMENT_VU"), TR("INSTRUMENT_SEGMENTS"), TR("INSTRUMENT_XY"),
			TR("INSTRUMENT_LIGHT"), TR("INSTRUMENT_PIPE"), TR("INSTRUMENT_PUMP"), TR("INSTRUMENT_VALVE"), TR("INSTRUMENT_ALARMS"),
			TR("INSTRUMENT_PLOT"), TR("INSTRUMENT_PENDULUM"), TR("INSTRUMENT_SPRING") };
		int kind = (int)m.kind;
		if (w::combo("##instrument_kind", kinds, kind))
			m.kind = (Kind)kind, touch();

		if (channel_rows(m.channel, false, m.kind == Kind::Xy ? "PROP_CHANNEL_X" : m.kind == Kind::Plot ? "PROP_CHANNEL_A" : "PROP_CHANNEL"))
			touch();
		if ((m.kind == Kind::Xy || m.kind == Kind::Alarms || m.kind == Kind::Plot) && channel_rows(m.channel_y, false, m.kind == Kind::Xy ? "PROP_CHANNEL_Y" : m.kind == Kind::Plot ? "PROP_CHANNEL_B" : "PROP_CHANNEL_ACK"))
			touch();
		if (m.kind == Kind::Plot)
		{
			label_row("PROP_PLOT_FORMULA");
			if (w::input("##plot_formula", m.formula, "a * sin(b * x)")) touch();
			ImGui::SetItemTooltip("%s", TR("PROP_PLOT_FORMULA_TIP"));
			std::string error;
			double y = 0.0;
			if (!model::formula::evaluate(m.formula, { { "x", 0.0 }, { "a", 0.0 }, { "b", 0.0 }, { "t", 0.0 } }, y, &error))
			{
				w::row("");
				ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.35f, 1.0f), "%s", error.c_str());
			}
			label_row("PROP_PLOT_X_MIN");
			if (w::number("##x_min", m.x_min, 0.05f, -1e12, 1e12, "%g")) touch();
			label_row("PROP_PLOT_X_MAX");
			if (w::number("##x_max", m.x_max, 0.05f, -1e12, 1e12, "%g")) touch();
		}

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
		if (c.channel.empty() && c.kind != Kind::Piano)
			return;
		// the first value, written when the talk shows the control
		if (live && !c.channel.empty() && !_channels->fields().value(c.channel))
			form_set(c.channel, json::Value::of(c.value), false);
		if (live && c.kind == Kind::Mixer)
			for (const std::string& strip : c.options)
				if (!strip.empty() && !_channels->fields().value(strip))
					form_set(strip, json::Value::of(c.value), false);
		if (live && c.kind == Kind::Joystick && !c.channel_y.empty() && !_channels->fields().value(c.channel_y))
			form_set(c.channel_y, json::Value::of((c.min + c.max) * 0.5), false);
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
		case Kind::Stop:
		case Kind::Lever:
			if (ImGui::IsItemActivated())
				next = current != 0.0 ? 0.0 : 1.0;
			break;
		case Kind::Joystick:
		{
			// both values follow the stick while it is held, and come back to the middle when it is let go
			const double mid = (c.min + c.max) * 0.5;
			double x = mid, y = mid;
			if (ImGui::IsItemActive())
			{
				ImVec2 centre;
				float half = 0.0f;
				view::Renderer::joystick_square(c, lo, hi, centre, half);
				const ImVec2 m = ImGui::GetIO().MousePos;
				const float fx = std::clamp((m.x - centre.x) / std::max(half * 0.72f, 1.0f), -1.0f, 1.0f);
				const float fy = std::clamp((centre.y - m.y) / std::max(half * 0.72f, 1.0f), -1.0f, 1.0f);
				x = c.clamp(mid + fx * (c.max - c.min) * 0.5), y = c.clamp(mid + fy * (c.max - c.min) * 0.5);
			}
			else if (!ImGui::IsItemDeactivated())
				break;
			if (x != current)
				form_set(c.channel, json::Value::of(x), true);
			double now_y = mid;
			if (!c.channel_y.empty() && (!_channels->number(c.channel_y, now_y) || now_y != y))
				form_set(c.channel_y, json::Value::of(y), true);
			return;
		}
		case Kind::Piano:
		{
			if (ImGui::IsItemActivated()) _piano_keyboard = &c;
			else if (_piano_keyboard == &c && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsItemHovered()) _piano_keyboard = nullptr;
			std::vector<int> notes;
			if (ImGui::IsItemActive())
			{
				const int key = view::Renderer::piano_key(c, lo, hi, ImGui::GetIO().MousePos);
				if (key >= 0) notes.push_back(key);
			}
			const auto& io = ImGui::GetIO();
			if (_piano_keyboard == &c && !io.WantTextInput && !io.KeyCtrl && !io.KeyAlt && !io.KeySuper)
			{
				static constexpr ImGuiKey keys[] = { ImGuiKey_A, ImGuiKey_W, ImGuiKey_S, ImGuiKey_E, ImGuiKey_D, ImGuiKey_F, ImGuiKey_T, ImGuiKey_G, ImGuiKey_Y, ImGuiKey_H, ImGuiKey_U, ImGuiKey_J, ImGuiKey_K };
				const int first = std::clamp((int)std::min(c.min, c.max), 0, 127);
				for (int i = 0; i < (int)std::size(keys); i++)
					if (first + i <= std::min(127.0, std::max(c.min, c.max)) && ImGui::IsKeyDown(keys[i])) notes.push_back(first + i);
			}
			std::sort(notes.begin(), notes.end()); notes.erase(std::unique(notes.begin(), notes.end()), notes.end());
			auto& state = _pianos[&c];
			if (state.bus != c.midi_out_bus) { _channels->midi_release(&c); state.notes.clear(); state.bus = c.midi_out_bus; }
			for (int key : state.notes) if (!std::binary_search(notes.begin(), notes.end(), key)) _channels->midi_event(state.bus, &c, { 0x80, (unsigned char)key, 0 });
			for (int key : notes) if (!std::binary_search(state.notes.begin(), state.notes.end(), key)) _channels->midi_event(state.bus, &c, { 0x90, (unsigned char)key, 100 });
			if (!notes.empty()) next = notes.back();
			else if (!state.notes.empty() || ImGui::IsItemDeactivated()) next = 0.0;
			state.notes = notes; state.frame = ImGui::GetFrameCount();
			c.pressed_notes = notes;
			const auto external = _channels->midi_notes(c.midi_in_bus);
			c.pressed_notes.insert(c.pressed_notes.end(), external.begin(), external.end());
			break;
		}
		case Kind::Mixer:
		{
			// the strip grabbed stays the one moved until the mouse is let go
			if (ImGui::IsItemActivated())
				_mixer_strip[&c] = view::Renderer::mixer_strip(c, lo, hi, ImGui::GetIO().MousePos);
			if (!ImGui::IsItemActive())
				break;
			const int strip = _mixer_strip[&c];
			const std::string& name = strip < (int)c.options.size() ? c.options[strip] : c.channel;
			const double v = view::Renderer::mixer_value_at(c, lo, hi, ImGui::GetIO().MousePos);
			double now = 0.0;
			if (!name.empty() && (!_channels->number(name, now) || now != v))
				form_set(name, json::Value::of(v), true);
			return;
		}
		case Kind::Keypad:
		{
			// the figures gather in an entry of this control; OK writes it, C clears it
			if (!ImGui::IsItemActivated())
				break;
			std::string& entry = _keypad_entry[&c];
			const int key = view::Renderer::keypad_key(c, lo, hi, ImGui::GetIO().MousePos);
			if (key >= 0 && key <= 9 && entry.size() < 12)
				entry += (char)('0' + key);
			else if (key == 10)
				entry.clear();
			else if (key == 11 && !entry.empty())
			{
				next = c.clamp(std::strtod(entry.c_str(), nullptr));
				entry.clear();
			}
			break;
		}
		case Kind::Stepper:
		case Kind::Radio:
			// one change at each click, where it is
			if (ImGui::IsItemActivated())
				next = view::Renderer::control_value_at(c, lo, hi, ImGui::GetIO().MousePos, current);
			break;
		case Kind::Button:
			if (c.latch)
			{
				if (ImGui::IsItemActivated())
					next = current != 0.0 ? 0.0 : 1.0;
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
		if (!c.channel.empty() && next != current)
			form_set(c.channel, json::Value::of(next), true);
	}
}

namespace ui
{
	std::string App::new_channel_name(const std::string& stem) const
	{
		const auto names = _channels->fields().names();
		for (int n = 1;; n++)
		{
			const std::string name = stem + std::to_string(n);
			bool used = std::binary_search(names.begin(), names.end(), name);
			for (const auto& slide : _presentation.slides)
				for (const auto& w : slide.widgets)
					if ((w->type() == model::WidgetType::Control && static_cast<const model::ControlWidget&>(*w).channel == name)
						|| (w->type() == model::WidgetType::Block && (static_cast<const model::BlockWidget&>(*w).output == name || static_cast<const model::BlockWidget&>(*w).output_not == name))
						|| (w->type() == model::WidgetType::Gear && static_cast<const model::GearWidget&>(*w).output == name))
						used = true;
					else if (w->type() == model::WidgetType::Block)
					{
						const auto& b = static_cast<const model::BlockWidget&>(*w);
						used |= std::find(b.bit_outputs.begin(), b.bit_outputs.end(), name) != b.bit_outputs.end();
					}
					else if (w->type() == model::WidgetType::TruthTable)
					{
						const auto& table = static_cast<const model::TruthTableWidget&>(*w);
						used |= std::find(table.outputs.begin(), table.outputs.end(), name) != table.outputs.end();
					}
			if (!used)
				return name;
		}
	}
}

namespace ui
{
	void App::place_gear(model::GearWidget& g)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || g.mesh.empty())
			return;
		const model::GearWidget* driver = nullptr;
		for (const auto& w : _presentation.slides[_slide].widgets)
			if (w.get() != &g && w->type() == model::WidgetType::Gear && static_cast<const model::GearWidget&>(*w).output == g.mesh)
				driver = static_cast<const model::GearWidget*>(w.get());
		if (!driver)
			return;
		const double d1 = std::min(driver->frame.w, driver->frame.h), m = driver->module_for(d1);
		const double d2 = m * (g.teeth + g.shift + 2.0 + g.tip);
		const double distance = driver->pitch_radius(d1) + m * (g.teeth + g.shift) * 0.5;
		// along the line from the centre of the driver to this one, to the right when they share a centre
		const double cx = driver->frame.x + driver->frame.w * 0.5, cy = driver->frame.y + driver->frame.h * 0.5;
		double dx = g.frame.x + g.frame.w * 0.5 - cx, dy = g.frame.y + g.frame.h * 0.5 - cy;
		const double len = std::sqrt(dx * dx + dy * dy);
		if (len < 1e-6)
			dx = 1.0, dy = 0.0;
		else
			dx /= len, dy /= len;
		g.frame.w = g.frame.h = (float)d2;
		g.frame.x = (float)(cx + dx * distance - d2 * 0.5);
		g.frame.y = (float)(cy + dy * distance - d2 * 0.5);
		touch();
	}

	void App::gear_properties(model::GearWidget& g)
	{
		label_row("PROP_GEAR_TEETH");
		double teeth = g.teeth;
		if (w::number("##teeth", teeth, 0.1f, 3.0, 400.0, "%.0f"))
			g.teeth = (int)teeth, touch();
		label_row("PROP_GEAR_PRESSURE");
		if (w::number("##pressure", g.pressure, 0.1f, 1.0, 44.0, "%.1f")) touch();
		label_row("PROP_GEAR_DEDENDUM");
		if (w::number("##dedendum", g.dedendum, 0.01f, 0.1, 3.0, "%.2f")) touch();
		label_row("PROP_GEAR_SHIFT");
		if (w::number("##shift", g.shift, 0.01f, -10.0, 10.0, "%.2f")) touch();
		label_row("PROP_GEAR_TIP");
		if (w::number("##tip", g.tip, 0.01f, -2.0, 4.0, "%.2f")) touch();
		label_row("PROP_GEAR_SPOKES");
		double spokes = g.spokes;
		if (w::number("##spokes", spokes, 0.05f, 0.0, 12.0, "%.0f"))
			g.spokes = (int)spokes, touch();
		label_row("PROP_GEAR_HUB");
		if (w::number("##hub", g.hub, 0.005f, 0.0, 0.8, "%.2f")) touch();

		// how it turns: by itself, or meshed with another gear
		std::vector<std::string> drivers = { TR("GEAR_BY_ITSELF") };
		int chosen = 0;
		for (const auto& w : _presentation.slides[_slide].widgets)
			if (w.get() != &g && w->type() == model::WidgetType::Gear && !static_cast<const model::GearWidget&>(*w).output.empty())
			{
				drivers.push_back(static_cast<const model::GearWidget&>(*w).output);
				if (drivers.back() == g.mesh)
					chosen = (int)drivers.size() - 1;
			}
		label_row("PROP_GEAR_MESH");
		if (w::combo("##mesh", drivers, chosen))
		{
			g.mesh = chosen == 0 ? std::string() : drivers[chosen];
			if (!g.mesh.empty())
				place_gear(g);
			touch();
		}
		if (g.mesh.empty())
		{
			label_row("PROP_GEAR_SPEED");
			if (w::number("##speed", g.speed, 0.1f, -1e6, 1e6, "%g")) touch();
			if (channel_rows(g.channel, false))
				touch();
		}
		else
		{
			w::row("");
			if (ImGui::Button(TR("BTN_GEAR_PLACE")))
				place_gear(g);
			ImGui::SetItemTooltip("%s", TR("BTN_GEAR_PLACE_TIP"));
		}
		label_row("PROP_BLOCK_OUTPUT");
		ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
		if (w::input("##gear_out", g.output, TR("PROP_CHANNEL_HINT"))) touch();
		ImGui::SetItemTooltip("%s", TR(model::Fields::constant(g.output) ? "PROP_CHANNEL_CONSTANT_TIP" : "PROP_GEAR_OUTPUT_TIP"));
		ImGui::SameLine();
		ImGui::PushID("gear_output");
		if (channel_picker(_channels->fields(), g.output)) touch();
		ImGui::PopID();
		label_row("PROP_COLOR");
		if (color_edit("##gear_color", g.color)) touch();
		label_row("PROP_GEAR_EDGE");
		if (color_edit("##gear_edge", g.edge)) touch();
		label_row("PROP_GEAR_HOLE");
		if (color_edit("##gear_hole", g.hole)) touch();
	}
}
