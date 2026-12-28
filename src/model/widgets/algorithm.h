// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Algorithm nodes

#pragma once
#include "model/widget.h"

namespace model
{
	// A node of a visual program. Runtime state is held by its Start node and never saved.
	class AlgorithmWidget : public Widget
	{
	public:
		 enum class Kind { Start, End, Assign, Condition, Loop, LoopEnd, Controller, Function, Call, Return, Delay, Wait, For, Repeat, Break, Continue, List, Append, ListSet, Input, Output, GrafcetStep, GrafcetTransition, GrafcetAction };
		 WidgetType type() const override { return WidgetType::Algorithm; }
		 std::unique_ptr<Widget> clone() const override;
		 static const char* kind_key(Kind kind);
		 bool grafcet() const { return kind >= Kind::GrafcetStep; }
		 // Is `name` wired to the connector; in a grafcet a connector holds several names, "a, b"
		 bool flow_has(int slot, const std::string& name) const;
		 void flow_add(int slot, const std::string& name);
		 void flow_remove(int slot, const std::string& name);
		 bool flow_input() const { return kind != Kind::Controller; }
		 int flow_outputs() const { return kind == Kind::End || kind == Kind::Return || kind == Kind::GrafcetAction ? 0 : kind == Kind::Condition || kind == Kind::Loop || kind == Kind::Call || kind == Kind::For || kind == Kind::Repeat ? 2 : 1; }
		 std::string& flow_target(int slot) { return slot == 0 ? next : otherwise; }
		 const std::string& flow_target(int slot) const { return slot == 0 ? next : otherwise; }
		 bool accepts_flow(int slot, Kind target) const;
		 const char* flow_label(int slot) const;
		 // Place of a flow connector in the box (0 to 1) and the side the wire leaves or arrives by
		 void flow_port(bool output, int slot, float& x, float& y, int& side_x, int& side_y) const;
		 Kind kind = Kind::Start;
		 std::string program = "main", name = "start", next, otherwise;
		 std::string variable = "x", left = "0", right = "1", output;
		 std::string left_channel, right_channel;
		 std::string parameter, argument, result_variable, return_value;
		 std::string increment = "1";
		 bool breakpoint = false;
		 bool flowchart = false;	// drawn with the shapes of a flowchart, ports above, below and beside
		 int speed = 2;	// step, slow, normal, instant
		 int operation = 0;
		 // of the run, as the view shows it
		 int trace_index = -1;
		 bool running = false, highlighted = false;
	 protected:
		 void read(const json::Value& value) override;
		 void write(json::Value& value) const override;
	};
}
