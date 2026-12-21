// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Wires between the widgets of a slide, in the creation mode. A control or a block has an output on its right edge; an
// instrument has an input on its left edge, a block one per value it reads. A wire drawn from an output to an input
// gives the input the channel of the output. The wires are only a picture of the channels: two widgets that share a
// name are connected, whoever gave it.

#include "ui/app.h"
#include "ui/camera_controller.h"
#include "common/i18n.h"
#include "model/fields.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace ui
{
	namespace
	{
		constexpr float port_radius = 6.0f;					// pixels
		const ImU32 wire_color = IM_COL32(90, 160, 255, 255);

		// The rows of a connection that write a channel (outputs: `send` false) or read one (inputs: `send` true)
		std::vector<model::ConnectionWidget::Row*> rows_of(model::Widget& w, bool send)
		{
			std::vector<model::ConnectionWidget::Row*> rows;
			for (auto& row : static_cast<model::ConnectionWidget&>(w).rows)
				if (row.send == send)
					rows.push_back(&row);
			return rows;
		}

		const pyscript::RegisteredChannels& script_channels(const model::Widget& w)
		{
			return pyscript::registered_channels(&w, static_cast<const model::ScriptWidget&>(w).code);
		}

		// The outputs of a widget: a control (a joystick has two), a block, the received rows of a connection
		int output_count(const model::Widget& w)
		{
			switch (w.type())
			{
			case model::WidgetType::Control:
			{
				const auto& c = static_cast<const model::ControlWidget&>(w);
				return c.kind == model::ControlWidget::Kind::Joystick ? 2 : c.kind == model::ControlWidget::Kind::Mixer ? (int)c.options.size() + 1 : 1;
			}
			case model::WidgetType::Block: return 1;
			case model::WidgetType::Script: return (int)script_channels(w).outputs.size();
			case model::WidgetType::Connection: return (int)rows_of(const_cast<model::Widget&>(w), false).size();
			default: return 0;
			}
		}

		std::string* output_of(model::Widget& w, int slot)
		{
			switch (w.type())
			{
			case model::WidgetType::Control:
			{
				auto& c = static_cast<model::ControlWidget&>(w);
				if (c.kind == model::ControlWidget::Kind::Mixer)
					return slot < (int)c.options.size() ? &c.options[slot] : &c.channel;
				return slot == 1 ? &c.channel_y : &c.channel;
			}
			case model::WidgetType::Block: return &static_cast<model::BlockWidget&>(w).output;
			case model::WidgetType::Connection: return &rows_of(w, false)[slot]->channel;
			default: return nullptr;
			}
		}

		const std::string& channel_out(const model::Widget& w, int slot)
		{
			return w.type() == model::WidgetType::Script ? script_channels(w).outputs[slot] : *output_of(const_cast<model::Widget&>(w), slot);
		}

		// The inputs: an instrument (an XY oscilloscope has two), the values a block reads, the sent rows of a connection
		int input_count(const model::Widget& w)
		{
			switch (w.type())
			{
			case model::WidgetType::Instrument:
			{
				const auto kind = static_cast<const model::InstrumentWidget&>(w).kind;
				return kind == model::InstrumentWidget::Kind::Xy || kind == model::InstrumentWidget::Kind::Alarms || kind == model::InstrumentWidget::Kind::Plot ? 2 : 1;
			}
			case model::WidgetType::Block: return static_cast<const model::BlockWidget&>(w).input_count();
			case model::WidgetType::Script: return (int)script_channels(w).inputs.size();
			case model::WidgetType::Connection:
				return static_cast<const model::ConnectionWidget&>(w).protocol != model::ConnectionWidget::Protocol::Gamepad ? (int)rows_of(const_cast<model::Widget&>(w), true).size() : 0;
			default: return 0;
			}
		}

		std::string* input_of(model::Widget& w, int slot)
		{
			switch (w.type())
			{
			case model::WidgetType::Instrument:
			{
				auto& m = static_cast<model::InstrumentWidget&>(w);
				return slot == 1 ? &m.channel_y : &m.channel;
			}
			case model::WidgetType::Block:
			{
				auto& b = static_cast<model::BlockWidget&>(w);
				return b.kind == model::BlockWidget::Kind::Generator ? &b.enabled_if : &b.inputs[slot].channel;
			}
			case model::WidgetType::Connection: return &rows_of(w, true)[slot]->channel;
			default: return nullptr;
			}
		}

		const std::string& channel_in(const model::Widget& w, int slot)
		{
			return w.type() == model::WidgetType::Script ? script_channels(w).inputs[slot] : *input_of(const_cast<model::Widget&>(w), slot);
		}

		void bezier(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color, float thickness)
		{
			const float pull = std::max(std::fabs(b.x - a.x) * 0.5f, 40.0f);
			dl->AddBezierCubic(a, ImVec2(a.x + pull, a.y), ImVec2(b.x - pull, b.y), b, color, thickness);
		}
	}

	// A port of a widget on the screen: the middle of its right edge for its output, its left edge for its inputs, spread
	// over the height
	ImVec2 App::port_position(int widget, bool output, int slot) const
	{
		const model::Widget& w = *_presentation.slides[wires_slide()].widgets[widget];
		ImVec2 k[4];
		_layout.widget_corners(wires_slide(), w, k);
		const view::Camera cam = slide_camera(wires_slide());
		// on a block the ports share the part under its band (view/controls.cpp draws the names of the inputs there)
		const float body = w.type() == model::WidgetType::Block ? 0.3f : 0.0f;
		const float f = body + (1.0f - body) * (slot + 1.0f) / ((output ? output_count(w) : input_count(w)) + 1.0f);
		const ImVec2 p = output ? ImVec2(k[1].x + (k[2].x - k[1].x) * f, k[1].y + (k[2].y - k[1].y) * f)
			: ImVec2(k[0].x + (k[3].x - k[0].x) * f, k[0].y + (k[3].y - k[0].y) * f);
		return cam.to_screen(p);
	}

	// The widget whose port is under the mouse, of the kind asked, and the slot of that port; -1 when none
	int App::port_at(ImVec2 screen, bool output, int* slot) const
	{
		if (!wires_shown())
			return -1;
		const auto& widgets = _presentation.slides[wires_slide()].widgets;
		for (int i = (int)widgets.size() - 1; i >= 0; i--)
		{
			if (widgets[i]->hidden)
				continue;
			const int count = output ? output_count(*widgets[i]) : input_count(*widgets[i]);
			for (int k = 0; k < count; k++)
			{
				const ImVec2 p = port_position(i, output, k);
				const float dx = screen.x - p.x, dy = screen.y - p.y, r = port_radius + 4.0f;
				if (dx * dx + dy * dy <= r * r)
				{
					if (slot)
						*slot = k;
					return i;
				}
			}
		}
		return -1;
	}

	// Ports and wires are drawn when the current slide is large enough on the screen to aim at them
	bool App::wires_shown() const
	{
		return (_editing ? _tool == Tool::None : _presentation.talk_wires) && wires_slide() >= 0 && wires_slide() < (int)_presentation.slides.size() && wires_slide() < (int)_layout.centers.size()
			&& _layout.diameter * slide_camera(wires_slide()).scale() >= 300.0f;
	}

	bool App::wires_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (!_editing)
			return _wire_from = -1, false;
		if (_wire_from >= 0)
		{
			// a wire follows the mouse until it is let go; over an input it gives that input the channel of the output
			if (!wires_shown() || _wire_from >= (int)_presentation.slides[wires_slide()].widgets.size()
				|| _wire_slot >= output_count(*_presentation.slides[wires_slide()].widgets[_wire_from]))
				return _wire_from = -1, false;
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
				return true;
			auto& widgets = _presentation.slides[wires_slide()].widgets;
			int slot = 0;
			int target = port_at(io.MousePos, false, &slot);
			if (target < 0)
			{
				// let go on the widget itself: its first free input, else its first one
				const int under = _layout.widget_at(_presentation, wires_slide(), slide_camera(wires_slide()).to_world(io.MousePos));
				if (under >= 0 && input_count(*widgets[under]) > 0)
				{
					target = under;
					for (int k = input_count(*widgets[under]) - 1; k >= 0; k--)
						if (channel_in(*widgets[under], k).empty())
							slot = k;
				}
			}
			if (target >= 0 && target != _wire_from && !widgets[target]->hidden && !is_locked(wires_slide(), target))
			{
				model::Widget& from = *widgets[_wire_from], &to = *widgets[target];
				std::string* out = output_of(from, _wire_slot);
				std::string* in = input_of(to, slot);
				// Script ports are declared in Python. A wire to one assigns its name to an editable output.
				if (in)
				{
					if (out && out->empty())
						*out = new_channel_name(from.type() == model::WidgetType::Block ? "block" : from.type() == model::WidgetType::Connection ? "mqtt" : "switch");
					*in = channel_out(from, _wire_slot);
					select(wires_slide(), { target });
					touch();
				}
				else if (out && !is_locked(wires_slide(), _wire_from) && !model::Fields::constant(channel_in(to, slot)))
				{
					*out = channel_in(to, slot);
					select(wires_slide(), { target });
					touch();
				}
			}
			_wire_from = -1;
			_camera_controller->pressed = _camera_controller->dragged = false;
			return true;
		}
		if (io.WantCaptureMouse || !wires_shown())
			return false;
		int slot = 0;
		const int out = port_at(io.MousePos, true, &slot), in = out < 0 ? port_at(io.MousePos, false, &slot) : -1;
		if (out < 0 && in < 0)
			return false;
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		const auto& hovered = *_presentation.slides[wires_slide()].widgets[out >= 0 ? out : in];
		if (hovered.type() == model::WidgetType::Script)
			ImGui::SetTooltip("%s", TR(out >= 0 ? "SCRIPT_WIRE_OUT_TIP" : "SCRIPT_WIRE_IN_TIP"));
		else
			ImGui::SetTooltip("%s", TR(out >= 0 ? "WIRE_OUT_TIP" : "WIRE_IN_TIP"));
		if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			return true;
		auto& widgets = _presentation.slides[wires_slide()].widgets;
		if (out >= 0)
			_wire_from = out, _wire_slot = slot;
		else
		{
			// a press on a connected input picks its wire up: let go elsewhere, the input is disconnected
			std::string* editable = input_of(*widgets[in], slot);
			if (!editable)
				return true;
			std::string& channel = *editable;
			if (channel.empty() || is_locked(wires_slide(), in))
				return true;
			for (int i = 0; i < (int)widgets.size(); i++)
				for (int k = 0; k < output_count(*widgets[i]); k++)
					if (channel_out(*widgets[i], k) == channel)
						_wire_from = i, _wire_slot = k;
			channel.clear();
			touch();
		}
		_pending_grab = 0;
		_camera_controller->pressed = _camera_controller->dragged = false;
		return true;
	}

	// In the creation mode the wires of the current slide; during the talk those of every slide large enough on the screen
	void App::draw_wires(ImDrawList* dl)
	{
		if (_editing)
		{
			draw_slide_wires(dl);
			return;
		}
		for (_wires_slide = 0; _wires_slide < (int)_presentation.slides.size(); _wires_slide++)
			if (_presentation.slides[_wires_slide].visible)
				draw_slide_wires(dl);
	}

	void App::draw_slide_wires(ImDrawList* dl)
	{
		if (!wires_shown())
			return;
		const auto& widgets = _presentation.slides[wires_slide()].widgets;
		// during the talk, only the widgets drawn: not the blocks nor the connections kept out of it
		auto gone = [&](int i) {
			const model::Widget& w = *widgets[i];
			return w.hidden;
		};
		const float scale = std::clamp(slide_camera(wires_slide()).scale() * 1.5f, 0.6f, 1.6f);
		auto source = [&](const std::string& channel) {
			for (int i = 0; i < (int)widgets.size(); i++)
				for (int k = 0; !gone(i) && k < output_count(*widgets[i]); k++)
					if (channel_out(*widgets[i], k) == channel)
						return i;
			return -1;
		};
		// the wires: from each output to each input that reads its channel
		for (int j = 0; j < (int)widgets.size(); j++)
			for (int k = 0; !gone(j) && k < input_count(*widgets[j]); k++)
			{
				const std::string& channel = channel_in(*widgets[j], k);
				for (int i = 0; i < (int)widgets.size() && !channel.empty(); i++)
					for (int o = 0; i != j && !gone(i) && o < output_count(*widgets[i]); o++)
						if (channel_out(*widgets[i], o) == channel)
						{
							bezier(dl, port_position(i, true, o), port_position(j, false, k), IM_COL32(0, 0, 0, 90), 4.0f * scale);
							bezier(dl, port_position(i, true, o), port_position(j, false, k), wire_color, 2.0f * scale);
						}
			}
		if (_wire_from >= 0 && _wire_from < (int)widgets.size() && _wire_slot < output_count(*widgets[_wire_from]))
			bezier(dl, port_position(_wire_from, true, _wire_slot), ImGui::GetIO().MousePos, wire_color, 2.0f * scale);

		// the ports, filled once connected; the name of the channel beside each output, and beside an input fed from elsewhere
		ImFont* font = ImGui::GetFont();
		const float px = ImGui::GetFontSize() * 0.85f;
		auto port = [&](ImVec2 p, const std::string& name, bool out, bool named) {
			if (name.empty() && !_editing)
				return;							// during the talk, only the ports in use
			dl->AddCircleFilled(p, port_radius, name.empty() ? IM_COL32(28, 34, 48, 255) : wire_color, 20);
			dl->AddCircle(p, port_radius, IM_COL32(255, 255, 255, 220), 20, 1.5f);
			if (name.empty() || !named || !_editing)
				return;
			const ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.0f, name.c_str());
			const ImVec2 at(out ? p.x + port_radius + 4.0f : p.x - port_radius - 4.0f - size.x, p.y - size.y - port_radius * 0.5f);
			dl->AddRectFilled(ImVec2(at.x - 3.0f, at.y - 1.0f), ImVec2(at.x + size.x + 3.0f, at.y + size.y + 1.0f), IM_COL32(20, 24, 32, 200), 3.0f);
			dl->AddText(font, px, at, IM_COL32(200, 220, 255, 255), name.c_str());
		};
		for (int i = 0; i < (int)widgets.size(); i++)
		{
			if (gone(i))
				continue;
			for (int k = 0; k < input_count(*widgets[i]); k++)
				port(port_position(i, false, k), channel_in(*widgets[i], k), false, widgets[i]->type() == model::WidgetType::Script || source(channel_in(*widgets[i], k)) < 0);
			for (int k = 0; k < output_count(*widgets[i]); k++)
				port(port_position(i, true, k), channel_out(*widgets[i], k), true, true);
		}
	}
}
