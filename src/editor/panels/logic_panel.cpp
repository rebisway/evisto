// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/logic_panel.h"
#include "editor/panels/rows.h"
#include "model/fields.h"
#include "model/formula.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/logic.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

namespace w = imgui_widgets;

namespace ui
{
	void LogicPanel::truth_table(model::TruthTableWidget& table)
	{
		using Table = model::TruthTableWidget;
		auto configure = [&](int op, int in, int out) {
			table.configure(op, in, out);
			for (auto& name : table.outputs)
				if (name.empty()) name = _host.new_channel_name("logic");
			_host.touch();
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
				if (w::input("##truth_channel", channels[i], TR("PROP_CHANNEL_HINT"))) _host.touch();
				_host.channel_tip(channels[i], { Expected::Switch });
				ImGui::SameLine();
				if (_host.pick_channel(channels[i])) _host.touch();
				ImGui::PopID();
			}
			ImGui::PopID();
		}

	}

	void LogicPanel::block(model::BlockWidget& b)
	{
		using Kind = model::BlockWidget::Kind;
		label_row("PROP_BLOCK_KIND");
		const std::vector<std::string> kinds = { TR("BLOCK_GENERATOR"), TR("BLOCK_COMPARE"), TR("BLOCK_LOGIC"), TR("BLOCK_MATH"), TR("BLOCK_TIMER"),
			TR("BLOCK_SMOOTH"), TR("BLOCK_INTEGRATOR"), TR("BLOCK_COUNTER"), TR("BLOCK_PID"),
			TR("BLOCK_FORMULA"), TR("BLOCK_STOPWATCH"), TR("BLOCK_PENDULUM"), TR("BLOCK_SPRING"), TR("BLOCK_RELAY"), TR("BLOCK_FLIP_FLOP"), TR("BLOCK_SHIFT_REGISTER"), TR("BLOCK_BINARY_COUNTER"),
			TR("BLOCK_SATURATION"), TR("BLOCK_DEAD_ZONE"), TR("BLOCK_RAMP"), TR("BLOCK_DERIVATIVE"), TR("BLOCK_AVERAGE"), TR("BLOCK_EXTREMUM"), TR("BLOCK_EDGE"), TR("BLOCK_DEBOUNCE"), TR("BLOCK_DELAY"),
			TR("BLOCK_RMS"), TR("BLOCK_SAMPLE_HOLD"), TR("BLOCK_MULTIPLEXER"), TR("BLOCK_INTERPOLATION"), TR("BLOCK_WINDOW"), TR("BLOCK_NOISE"), TR("BLOCK_COLLECT"), TR("BLOCK_ARRAY"), TR("BLOCK_CONVERT"), TR("BLOCK_QUALITY"),
			TR("BLOCK_ADDER"), TR("BLOCK_COMPARATOR"), TR("BLOCK_REGISTER"), TR("BLOCK_RAM"), TR("BLOCK_ROM"), TR("BLOCK_ALU"),
			TR("BLOCK_ENCODER"), TR("BLOCK_DECODER"), TR("BLOCK_BUS_MERGE"), TR("BLOCK_BUS_SPLIT"),
			TR("BLOCK_QUARTZ"), TR("BLOCK_PRESET_COUNTER"), TR("BLOCK_STATE_MACHINE"), TR("BLOCK_SCHEDULE"),
			TR("BLOCK_TRANSFER"), TR("BLOCK_ENVELOPE") };
		std::vector<std::string> all_kinds = kinds;
		for (const model::LabInfo& info : model::lab_blocks())
			all_kinds.emplace_back(TR(("BLOCK_" + std::string(info.key)).c_str()));
		int kind = (int)b.kind;
		if (w::combo("##block_kind", all_kinds, kind))
		{
			b.kind = (Kind)kind, b.op = 0;
			if (b.lab())
			{
				b.reset_lab();
				for (int i = 0; i < b.output_count(); i++)
					if (b.output_channel(i).empty()) b.output_channel(i) = _host.new_channel_name("lab");
			}
			if (b.kind == Kind::FlipFlop && b.output_not.empty()) b.output_not = _host.new_channel_name("not_q");
			if (b.arithmetic())
				for (int i = 1; i < b.output_count(); i++)
					if (b.output_channel(i).empty()) b.output_channel(i) = _host.new_channel_name(b.kind == Kind::Comparator ? "cmp" : b.kind == Kind::PresetCounter ? "end" : "carry");
			if (b.kind == Kind::Decoder && b.inputs[1].channel.empty()) b.inputs[1].value = 1.0;
			if (b.kind == Kind::Schedule) b.inputs[0].value = 1.0;
			if (b.kind == Kind::Transfer) b.data = "1 / 1 1";
			if (b.kind == Kind::Envelope) b.data = "0.1 0.2 0.7 0.5";
			if (b.kind == Kind::Quartz) b.gain = 1.0, b.amplitude = 50.0, b.inputs[0].value = 1.0;
			if (b.kind == Kind::PresetCounter && b.inputs[2].channel.empty()) b.inputs[2].value = 10.0;
			if (b.fanned())
			{
				for (auto& name : b.bit_outputs) if (name.empty()) name = _host.new_channel_name("bit");
				if (b.kind == Kind::BinaryCounter && b.inputs[0].channel.empty()) b.inputs[0].value = 1.0;
			}
			_host.touch();
		}
		// in the order of the kinds
		static const char* tips[] = { "GENERATOR", "COMPARE", "LOGIC", "MATH", "TIMER", "SMOOTH", "INTEGRATOR", "COUNTER", "PID", "FORMULA",
			"STOPWATCH", "PENDULUM", "SPRING", "RELAY", "FLIP_FLOP", "SHIFT_REGISTER", "BINARY_COUNTER",
			"SATURATION", "DEAD_ZONE", "RAMP", "DERIVATIVE", "AVERAGE", "EXTREMUM", "EDGE", "DEBOUNCE", "DELAY",
			"RMS", "SAMPLE_HOLD", "MULTIPLEXER", "INTERPOLATION", "WINDOW", "NOISE", "COLLECT", "ARRAY", "CONVERT", "QUALITY", "ADDER", "COMPARATOR", "REGISTER", "RAM", "ROM", "ALU", "ENCODER", "DECODER", "BUS_MERGE", "BUS_SPLIT", "QUARTZ", "PRESET_COUNTER", "STATE_MACHINE", "SCHEDULE", "TRANSFER", "ENVELOPE" };
		ImGui::SetItemTooltip("%s", TR(("BLOCK_" + std::string(b.lab() ? b.lab_info().key : tips[(int)b.kind]) + "_TIP").c_str()));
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
		case Kind::Extremum: ops = { TR("EXTREMUM_MAX"), TR("EXTREMUM_MIN") }; break;
		case Kind::Window: ops = { TR("EXTREMUM_MAX"), TR("EXTREMUM_MIN"), TR("WINDOW_GAP") }; break;
		case Kind::Noise: ops = { TR("NOISE_UNIFORM"), TR("NOISE_GAUSSIAN") }; break;
		case Kind::Collect: ops = { TR("COLLECT_HISTORY"), TR("COLLECT_PACK") }; break;
		case Kind::Array: ops = { TR("ARRAY_ITEM"), TR("ARRAY_SIZE"), TR("ARRAY_SUM"), TR("ARRAY_MEAN"), TR("EXTREMUM_MIN"), TR("EXTREMUM_MAX") }; break;
		case Kind::Convert: ops = { "\xc2\xb0""C \xe2\x86\x92 \xc2\xb0""F", "\xc2\xb0""F \xe2\x86\x92 \xc2\xb0""C", "\xc2\xb0""C \xe2\x86\x92 K", "K \xe2\x86\x92 \xc2\xb0""C",
			"\xc2\xb0 \xe2\x86\x92 rad", "rad \xe2\x86\x92 \xc2\xb0", "m/s \xe2\x86\x92 km/h", "km/h \xe2\x86\x92 m/s", "bar \xe2\x86\x92 psi", "psi \xe2\x86\x92 bar",
			"\xc3\x97 \xe2\x86\x92 dB", "dB \xe2\x86\x92 \xc3\x97", TR("CONVERT_ROUND") }; break;
		case Kind::Quality: ops = { TR("QUALITY_STATE"), TR("QUALITY_AGE"), TR("QUALITY_TIME") }; break;
		case Kind::PresetCounter: ops = { TR("COUNT_UP"), TR("COUNT_DOWN") }; break;
		case Kind::Edge: ops = { TR("EDGE_RISING"), TR("EDGE_FALLING"), TR("EDGE_BOTH") }; break;
		default: break;
		}
		if (!ops.empty())
		{
			label_row("PROP_BLOCK_OP");
			if (w::combo("##block_op", ops, b.op))
				_host.touch();
		}
		if (b.fanned() || b.gathers())
		{
			label_row("PROP_BIT_COUNT");
			int bits = (int)b.bit_outputs.size();
			if (ImGui::InputInt("##bits", &bits))
			{
				b.bit_outputs.resize(std::clamp(bits, 1, model::BlockWidget::max_bits));
				if (b.fanned())
					for (auto& name : b.bit_outputs) if (name.empty()) name = _host.new_channel_name("bit");
				_host.touch();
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
				_host.touch();
			// logic inputs are 0 or 1; a relay switches any number, on a 0 or 1 trigger
			const bool binary = b.kind == Kind::Logic || b.kind == Kind::FlipFlop || b.kind == Kind::ShiftRegister || b.kind == Kind::BinaryCounter
				|| b.gathers() || b.kind == Kind::Schedule || b.kind == Kind::Envelope || b.kind == Kind::StateMachine || b.kind == Kind::Quartz || (b.kind == Kind::PresetCounter && i < 2) || (b.kind == Kind::Decoder && i == 1) || (b.kind == Kind::Relay && i == 1) || (b.kind == Kind::SampleHold && i == 1) || (b.kind == Kind::Multiplexer && i == 2);
			_host.channel_tip(b.inputs[i].channel, { binary ? Expected::Switch : (b.kind == Kind::Array && i == 0) || b.kind == Kind::Quality ? Expected::Any : Expected::Number });
			ImGui::SameLine();
			if (_host.pick_channel(b.inputs[i].channel)) _host.touch();
			ImGui::SameLine();
			ImGui::BeginDisabled(!b.inputs[i].channel.empty());
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (w::number("##fixed", b.inputs[i].value, 0.1f, -1e12, 1e12, "%g"))
				_host.touch();
			ImGui::EndDisabled();
			ImGui::PopID();
		}
		for (int i = 0; i < b.output_count(); i++)
		{
			ImGui::PushID(i);
			std::string& output = b.output_channel(i);
			if (b.sequential() || b.output_count() > 1)
				w::row(i18n::fmt(TR("TRUTH_OUTPUT"), b.output_name(i).c_str()).c_str());
			else label_row("PROP_BLOCK_OUTPUT");
			ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##block_out", output, TR("PROP_CHANNEL_HINT"))) _host.touch();
			const bool logical = b.kind == Kind::Comparator || (i == 1 && (b.kind == Kind::Adder || b.kind == Kind::Alu)) || b.kind == Kind::Compare || b.kind == Kind::Logic || b.kind == Kind::Timer || b.kind == Kind::Edge || b.kind == Kind::FlipFlop || b.fanned() || (i == 1 && (b.kind == Kind::Encoder || b.kind == Kind::PresetCounter)) || b.kind == Kind::Quartz || b.kind == Kind::Schedule;
			_host.channel_tip(output, { logical ? Expected::Switch : b.kind == Kind::Collect ? Expected::Any : Expected::Number });
			ImGui::SameLine();
			ImGui::PushID("block_output");
			if (_host.pick_channel(output)) _host.touch();
			ImGui::PopID();
			const json::Value* constant = model::Fields::constant(output);
			w::row("");
			char figure[48];
			const double current = _host.block_output(b);
			const double value = b.arithmetic() ? b.output_value(i, current) : i == 0 ? current : b.bit_register() ? double(((unsigned)current >> (i - 1)) & 1u) : b.active && current == 0.0 ? 1.0 : 0.0;
			std::snprintf(figure, sizeof(figure), "%g", constant ? constant->number : value);
			ImGui::TextDisabled("%s", i18n::fmt(TR(constant ? "PROP_CHANNEL_CONSTANT" : "PROP_CHANNEL_NOW"), figure).c_str());
			ImGui::PopID();
		}
		auto number_row = [&](const char* key, double& v, double lo, double hi) {
			label_row(key);
			if (w::number((std::string("##") + key).c_str(), v, 0.05f, lo, hi, "%g"))
				_host.touch();
		};
		if (b.arithmetic() && b.kind != Kind::Comparator && !b.fanned() && !b.gathers() && b.kind != Kind::Quartz && b.kind != Kind::StateMachine && b.kind != Kind::Schedule)
		{
			label_row("PROP_WORD_BITS");
			if (ImGui::InputInt("##word_bits", &b.width))
				b.width = std::clamp(b.width, 1, 32), _host.touch();
		}
		if (b.kind == Kind::Ram || b.kind == Kind::Rom)
		{
			label_row("PROP_MEMORY_DATA");
			if (w::input("##memory_data", b.data, "1, 2, 0x0C")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_MEMORY_DATA_TIP"));
		}
		if (b.kind == Kind::Quartz)
		{
			label_row("PROP_QUARTZ_FREQUENCY");
			if (w::number("##frequency", b.gain, 0.1f, 0.0, 1000.0, "%g Hz")) _host.touch();
			label_row("PROP_QUARTZ_DUTY");
			if (w::number("##duty", b.amplitude, 1.0f, 0.0, 100.0, "%g %%")) _host.touch();
		}
		if (b.kind == Kind::PresetCounter)
		{
			label_row("PROP_COUNTER_BASE");
			int base = b.base == 8 ? 0 : b.base == 10 ? 1 : 2;
			if (w::combo("##base", { TR("BASE_OCTAL"), TR("BASE_DECIMAL"), TR("BASE_HEXADECIMAL") }, base))
				b.base = base == 0 ? 8 : base == 1 ? 10 : 16, _host.touch();
		}
		if (b.kind == Kind::StateMachine)
		{
			label_row("PROP_TRANSITIONS");
			if (w::input("##state_machine", b.data, "0>1:A, 1>2:B, 2>0:3s")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_TRANSITIONS_TIP"));
		}
		if (b.kind == Kind::Schedule)
		{
			label_row("PROP_SCHEDULE");
			if (w::input("##schedule", b.data, "08:00-12:00, 14:00-18:00")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_SCHEDULE_TIP"));
		}
		if (b.kind == Kind::Transfer)
		{
			label_row("PROP_COEFFICIENTS");
			if (w::input("##transfer", b.data, "1 / 1 1")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_COEFFICIENTS_TIP"));
		}
		if (b.kind == Kind::Envelope)
		{
			label_row("PROP_ENVELOPE");
			if (w::input("##envelope", b.data, "0.1 0.2 0.7 0.5")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_ENVELOPE_TIP"));
		}
		if (b.lab() && *b.lab_info().params)
		{
			label_row("PROP_LAB_PARAMS");
			if (w::input("##params", b.data, b.lab_info().params)) _host.touch();
			ImGui::SetItemTooltip("%s", TR(("BLOCK_" + std::string(b.lab_info().key) + "_TIP").c_str()));
		}
		if (b.kind == Kind::Alu)
			ImGui::TextDisabled("%s", TR("PROP_ALU_OPERATIONS"));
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
		case Kind::Average:
		case Kind::Rms:
		case Kind::Window:
		case Kind::Delay:
		case Kind::Debounce: number_row("PROP_BLOCK_DURATION", b.period, 0.001, 3600.0); break;
		case Kind::Saturation:
			number_row("PROP_INSTRUMENT_MIN", b.min, -1e12, 1e12);
			number_row("PROP_INSTRUMENT_MAX", b.max, -1e12, 1e12);
			break;
		case Kind::Noise: number_row("PROP_BLOCK_AMPLITUDE", b.amplitude, 0.0, 1e12); break;
		case Kind::Convert:
			if (b.op == 12) number_row("PROP_CONVERT_STEP", b.gain, 0.0, 1e12);
			break;
		case Kind::Quality:
			if (b.op == 0) number_row("PROP_QUALITY_AGE", b.period, 0.001, 3600.0);
			ImGui::SetItemTooltip("%s", TR("PROP_QUALITY_TIP"));
			break;
		case Kind::Collect:
			if (b.op == 0)
			{
				number_row("PROP_BLOCK_PERIOD", b.period, 0.01, 3600.0);
				number_row("PROP_BLOCK_LENGTH", b.max, 1.0, 1024.0);
			}
			break;
		case Kind::Interpolation:
			label_row("PROP_BLOCK_POINTS");
			if (w::input("##points", b.points, "0:0, 100:100")) _host.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_BLOCK_POINTS_TIP"));
			break;
		case Kind::DeadZone: number_row("PROP_BLOCK_WIDTH", b.threshold, 0.0, 1e12); break;
		case Kind::Ramp: number_row("PROP_BLOCK_RATE", b.gain, 0.0, 1e12); break;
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
			if (w::input("##formula", b.formula, "a * b + c")) _host.touch();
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
			if (ImGui::Checkbox("##initial_q", &b.initial_q)) _host.touch();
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
		if (w::input("##block_label", b.label, "")) _host.touch();
		label_row("PROP_CONTROL_ACCENT");
		if (color_edit("##block_accent", b.accent)) _host.touch();
	}
}
