// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/algorithm_panel.h"
#include "editor/panels/rows.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "model/widgets/algorithm.h"
#include <cfloat>
#include <string>

namespace w = imgui_widgets;

namespace ui
{
	void algorithm_properties(PanelHost& _host, model::AlgorithmWidget& a)
	{
				using Kind = model::AlgorithmWidget::Kind;
		const char* kinds[] = { TR("ALGO_START"), TR("ALGO_END"), TR("ALGO_ASSIGN"), TR("ALGO_CONDITION"), TR("ALGO_LOOP"), TR("ALGO_LOOP_END"), TR("ALGO_CONTROLLER"), TR("ALGO_FUNCTION"), TR("ALGO_CALL"), TR("ALGO_RETURN"), TR("ALGO_DELAY"), TR("ALGO_WAIT"), TR("ALGO_FOR"), TR("ALGO_REPEAT"), TR("ALGO_BREAK"), TR("ALGO_CONTINUE"), TR("ALGO_LIST"), TR("ALGO_APPEND"), TR("ALGO_LIST_SET"), TR("ALGO_INPUT"), TR("ALGO_OUTPUT"), TR("GRAFCET_STEP"), TR("GRAFCET_TRANSITION"), TR("GRAFCET_ACTION") };
		int kind = (int)a.kind;
		label_row("PROP_TYPE"); ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::Combo("##kind", &kind, kinds, 24)) a.kind = (Kind)kind, _host.touch();
		auto field = [&](const char* label, std::string& value) {
			label_row(label); ImGui::PushID(label);
			if (w::input("##value", value)) _host.touch();
			ImGui::PopID();
		};
		field("ALGO_PROGRAM", a.program); field("SCRIPT_NAME", a.name);
		if (a.flow_outputs()) field((a.kind == Kind::LoopEnd || a.kind == Kind::Break || a.kind == Kind::Continue) ? "ALGO_LOOP" : a.kind == Kind::Controller ? "ALGO_START" : a.flow_label(0), a.next);
		if (a.flow_outputs() == 2) field(a.flow_label(1), a.otherwise);
		if (a.kind == Kind::Function) field("ALGO_PARAMETER", a.parameter);
		if (a.kind == Kind::Call) { field("ALGO_ARGUMENT", a.argument); field("ALGO_RESULT", a.result_variable); }
		if (a.kind == Kind::Return) field("ALGO_RETURN_VALUE", a.return_value);
		if (a.kind != Kind::Controller) { label_row("ALGO_BREAKPOINT"); if (ImGui::Checkbox("##breakpoint", &a.breakpoint)) _host.touch(); }
		if (a.kind == Kind::Input || a.kind == Kind::Output)
		{
			if (a.kind == Kind::Input) field("ALGO_VARIABLE", a.variable);
			field("SCRIPT_VALUE", a.left);
			if (_host.channel_rows(a.left_channel, false, "ALGO_LEFT_CHANNEL", { Expected::Number })) _host.touch();
			if (a.kind == Kind::Output && _host.channel_rows(a.output, true, "PROP_BLOCK_OUTPUT", { Expected::Number })) _host.touch();
		}
		if (a.grafcet())
		{
			if (a.kind == Kind::GrafcetStep)
			{
				bool initial = a.operation == 1;
				label_row("GRAFCET_INITIAL"); if (ImGui::Checkbox("##initial", &initial)) a.operation = initial, _host.touch();
			}
			if (a.kind == Kind::GrafcetTransition) { field("GRAFCET_RECEPTIVITY", a.left); field("ALGO_SECONDS", a.right); }
			if (a.kind == Kind::GrafcetAction)
			{
				const char* modes[] = { TR("GRAFCET_WHILE"), TR("GRAFCET_SET"), TR("GRAFCET_RESET") };
				label_row("ALGO_OPERATOR"); ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::Combo("##mode", &a.operation, modes, 3)) _host.touch();
				if (_host.channel_rows(a.output, true, "PROP_BLOCK_OUTPUT", { Expected::Switch })) _host.touch();
			}
			return;
		}
		label_row("ALGO_FLOWCHART"); if (ImGui::Checkbox("##flowchart", &a.flowchart)) _host.touch();
		if (a.kind == Kind::Delay || a.kind == Kind::Append) field(a.kind == Kind::Delay ? "ALGO_SECONDS" : "SCRIPT_VALUE", a.left);
		if (a.kind == Kind::List || a.kind == Kind::Append || a.kind == Kind::ListSet) field("ALGO_LIST_NAME", a.variable);
		if (a.kind == Kind::ListSet) { field("ALGO_INDEX", a.left); field("SCRIPT_VALUE", a.right); }
		if (a.kind == Kind::For) { field("ALGO_VARIABLE", a.variable); field("ALGO_FROM", a.left); field("ALGO_TO", a.right); field("ALGO_INCREMENT", a.increment); }
		if (a.kind == Kind::Delay || a.kind == Kind::Append || a.kind == Kind::For || a.kind == Kind::ListSet)
			if (_host.channel_rows(a.left_channel, false, "ALGO_LEFT_CHANNEL", { Expected::Number })) _host.touch();
		if (a.kind == Kind::For || a.kind == Kind::ListSet)
			if (_host.channel_rows(a.right_channel, false, "ALGO_RIGHT_CHANNEL", { Expected::Number })) _host.touch();
		if (a.kind == Kind::Assign || a.kind == Kind::Condition || a.kind == Kind::Loop || a.kind == Kind::Repeat || a.kind == Kind::Wait)
		{
			const char* arithmetic[] = { "=", "+", "-", "*", "/", "%" };
			const char* comparisons[] = { "==", "!=", "<", "<=", ">", ">=" };
			field("ALGO_LEFT", a.left); field("ALGO_RIGHT", a.right);
			if (_host.channel_rows(a.left_channel, false, "ALGO_LEFT_CHANNEL", { Expected::Number })) _host.touch();
			if (_host.channel_rows(a.right_channel, false, "ALGO_RIGHT_CHANNEL", { Expected::Number })) _host.touch();
			label_row("ALGO_OPERATOR"); ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::Combo("##op", &a.operation, a.kind == Kind::Assign ? arithmetic : comparisons, 6)) _host.touch();
			if (a.kind == Kind::Assign) { field("ALGO_VARIABLE", a.variable); if (_host.channel_rows(a.output, true, "PROP_BLOCK_OUTPUT", { Expected::Number })) _host.touch(); }
		}
		if (a.kind == Kind::Start || a.kind == Kind::Controller) { label_row("PROP_TEST"); _host.algorithm_test(a); }
	}
}
