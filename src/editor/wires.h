// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Wires between widgets of the presentation, including widgets on different slides. A control or a block has an output on its
// right edge; an instrument has an input on its left edge, a block one per value it reads. A wire drawn from an output to an
// input gives the input the channel of the output. The wires are only a picture of the channels: two widgets that share a
// name are connected, whoever gave it. The links between the steps of an algorithm are drawn by their own ports.

#pragma once
#include "editor/edit_part.h"
#include "imgui.h"
#include "model/presentation.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ui
{
	class ChannelManager;

	struct ChannelPort { int slide, widget; std::string name; model::PortType type; bool output; };
	// Every port of the widgets, the inputs of a widget before its outputs
	std::vector<ChannelPort> channel_ports(const model::Presentation& presentation);
	// A name that no port of this type has: stem1, stem2...
	std::string new_typed_channel(const model::Presentation& presentation, model::PortType type, const std::string& stem);
	// The name of a channel of this type in a form, with the list of the existing ones
	bool typed_channel_row(const model::Presentation& presentation, const std::string& label, std::string& name, model::PortType type);

	class Wires : private EditPart
	{
	public:
		using EditPart::Context;
		Wires(const Context& context, ChannelManager& channels, std::function<std::string(const std::string& stem)> new_channel_name);
		model::WireMode mode() const;				// in creation mode the preference, else the choice of the talk
		void set_mode(model::WireMode mode);
		void toggle();
		void forget_talk_mode() { _talk_mode.reset(); }	// back to the one of the presentation
		static const char* mode_label(model::WireMode mode);
		std::string filter;							// only the wires of this channel stand out; empty: all

		// Creation mode, while no tool is taken; true when it took the mouse
		bool input();
		void draw(ImDrawList* dl, bool tool);		// tool: one of the creation mode is taken, which hides them

		// The wire clicked, whose properties are shown alone
		bool selected();
		std::string selected_channel();				// empty when no wire is
		void draw_properties(model::Widget& widget);

	private:
		struct WirePort
		{
			int slide = -1, widget = -1, slot = 0;
			explicit operator bool() const { return slide >= 0; }
			bool same_widget(const WirePort& other) const { return slide == other.slide && widget == other.widget; }
		};
		struct WirePath
		{
			WirePort to;							// the input reached
			std::vector<ImVec2> line;				// as drawn, screen
			std::vector<int> segment;				// for each point of the line, the waypoint which follows it
		};
		bool shown() const;
		bool slide_shown(int slide) const;
		ImVec2 port_position(WirePort port, bool output) const;
		WirePort port_at(ImVec2 screen, bool output) const;
		bool points_input();						// adds, moves and removes the waypoints of the wires under the mouse
		// The links between the steps of an algorithm
		ImVec2 flow_position(WirePort port, bool output) const;
		WirePort flow_port_at(ImVec2 screen, bool output) const;
		bool flow_input();
		void draw_flow_ports(ImDrawList* dl);

		ChannelManager& _channels;
		std::function<std::string(const std::string&)> _new_channel_name;
		std::optional<model::WireMode> _talk_mode;
		WirePort _selected;							// the input of the wire clicked
		WirePort _from, _flow_from;					// the output whose wire follows the mouse
		std::vector<WirePath> _paths;				// of the last frame
		WirePort _point_of;							// input whose waypoint is being dragged
		int _point = -1;
	};
}
