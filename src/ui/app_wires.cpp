// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Wires between the widgets of a slide, in the creation mode. A control has an output on its right edge, an instrument
// an input on its left edge; a wire drawn from one to the other gives the instrument the channel of the control. The
// wires are only a picture of the channels: two widgets that share a name are connected, whoever gave it.

#include "ui/app.h"
#include "common/i18n.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace ui
{
	namespace
	{
		constexpr float port_radius = 6.0f;					// pixels
		const ImU32 wire_color = IM_COL32(90, 160, 255, 255);

		bool is_output(const model::Widget& w) { return w.type() == model::WidgetType::Control; }
		bool is_input(const model::Widget& w) { return w.type() == model::WidgetType::Instrument; }

		const std::string& channel_of(const model::Widget& w)
		{
			static const std::string none;
			if (w.type() == model::WidgetType::Control)
				return static_cast<const model::ControlWidget&>(w).channel;
			if (w.type() == model::WidgetType::Instrument)
				return static_cast<const model::InstrumentWidget&>(w).channel;
			return none;
		}

		void bezier(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color, float thickness)
		{
			const float pull = std::max(std::fabs(b.x - a.x) * 0.5f, 40.0f);
			dl->AddBezierCubic(a, ImVec2(a.x + pull, a.y), ImVec2(b.x - pull, b.y), b, color, thickness);
		}
	}

	// The port of a widget on the screen: the middle of its right edge for an output, of its left edge for an input
	ImVec2 App::port_position(int widget, bool output) const
	{
		ImVec2 k[4];
		_layout.widget_corners(_slide, *_presentation.slides[_slide].widgets[widget], k);
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 p = output ? ImVec2((k[1].x + k[2].x) * 0.5f, (k[1].y + k[2].y) * 0.5f) : ImVec2((k[0].x + k[3].x) * 0.5f, (k[0].y + k[3].y) * 0.5f);
		return cam.to_screen(p);
	}

	// The widget whose port is under the mouse, of the kind asked; -1 when none
	int App::port_at(ImVec2 screen, bool output) const
	{
		if (!wires_shown())
			return -1;
		const auto& widgets = _presentation.slides[_slide].widgets;
		for (int i = (int)widgets.size() - 1; i >= 0; i--)
		{
			if (widgets[i]->hidden || (output ? !is_output(*widgets[i]) : !is_input(*widgets[i])))
				continue;
			const ImVec2 p = port_position(i, output);
			const float dx = screen.x - p.x, dy = screen.y - p.y, r = port_radius + 4.0f;
			if (dx * dx + dy * dy <= r * r)
				return i;
		}
		return -1;
	}

	// Ports and wires are drawn when the current slide is large enough on the screen to aim at them
	bool App::wires_shown() const
	{
		return _editing && _tool == Tool::None && _slide >= 0 && _slide < (int)_presentation.slides.size() && _slide < (int)_layout.centers.size()
			&& _layout.diameter * slide_camera(_slide).scale() >= 300.0f;
	}

	bool App::wires_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (_wire_from >= 0)
		{
			// a wire follows the mouse until it is let go; over an input it gives that widget the channel of the control
			if (!wires_shown() || _wire_from >= (int)_presentation.slides[_slide].widgets.size())
				return _wire_from = -1, false;
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
				return true;
			auto& widgets = _presentation.slides[_slide].widgets;
			int target = port_at(io.MousePos, false);
			if (target < 0)
			{
				const int under = _layout.widget_at(_presentation, _slide, slide_camera(_slide).to_world(io.MousePos));
				if (under >= 0 && is_input(*widgets[under]))
					target = under;
			}
			if (target >= 0 && !widgets[target]->hidden && !is_locked(_slide, target))
			{
				auto& control = static_cast<model::ControlWidget&>(*widgets[_wire_from]);
				if (control.channel.empty())
					control.channel = new_channel_name("switch");
				static_cast<model::InstrumentWidget&>(*widgets[target]).channel = control.channel;
				select(_slide, { target });
				touch();
			}
			_wire_from = -1;
			_pressed = _dragged = false;
			return true;
		}
		if (io.WantCaptureMouse || !wires_shown())
			return false;
		const int out = port_at(io.MousePos, true), in = out < 0 ? port_at(io.MousePos, false) : -1;
		if (out < 0 && in < 0)
			return false;
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetTooltip("%s", TR(out >= 0 ? "WIRE_OUT_TIP" : "WIRE_IN_TIP"));
		if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			return true;
		auto& widgets = _presentation.slides[_slide].widgets;
		if (out >= 0)
			_wire_from = out;
		else
		{
			// a press on a connected input picks its wire up: let go elsewhere, the instrument is disconnected
			auto& instrument = static_cast<model::InstrumentWidget&>(*widgets[in]);
			if (instrument.channel.empty() || is_locked(_slide, in))
				return true;
			for (int i = 0; i < (int)widgets.size(); i++)
				if (is_output(*widgets[i]) && channel_of(*widgets[i]) == instrument.channel)
					_wire_from = i;
			instrument.channel.clear();
			touch();
		}
		_pending_grab = 0;
		_pressed = _dragged = false;
		return true;
	}

	void App::draw_wires(ImDrawList* dl)
	{
		if (!wires_shown())
			return;
		const auto& widgets = _presentation.slides[_slide].widgets;
		const float scale = std::clamp(slide_camera(_slide).scale() * 1.5f, 0.6f, 1.6f);
		// the wires: from each control to each instrument that reads its channel
		for (int i = 0; i < (int)widgets.size(); i++)
		{
			if (widgets[i]->hidden || !is_output(*widgets[i]) || channel_of(*widgets[i]).empty())
				continue;
			for (int j = 0; j < (int)widgets.size(); j++)
				if (!widgets[j]->hidden && is_input(*widgets[j]) && channel_of(*widgets[j]) == channel_of(*widgets[i]))
				{
					bezier(dl, port_position(i, true), port_position(j, false), IM_COL32(0, 0, 0, 90), 4.0f * scale);
					bezier(dl, port_position(i, true), port_position(j, false), wire_color, 2.0f * scale);
				}
		}
		if (_wire_from >= 0 && _wire_from < (int)widgets.size())
			bezier(dl, port_position(_wire_from, true), ImGui::GetIO().MousePos, wire_color, 2.0f * scale);

		// an input whose channel comes from no control of the slide (a script, a form) shows its name
		auto fed = [&](int j) {
			for (int i = 0; i < (int)widgets.size(); i++)
				if (!widgets[i]->hidden && is_output(*widgets[i]) && channel_of(*widgets[i]) == channel_of(*widgets[j]))
					return true;
			return false;
		};
		// the ports, filled once connected, with the name of their channel
		ImFont* font = ImGui::GetFont();
		const float px = ImGui::GetFontSize() * 0.85f;
		for (int i = 0; i < (int)widgets.size(); i++)
		{
			const bool out = is_output(*widgets[i]);
			if (widgets[i]->hidden || (!out && !is_input(*widgets[i])))
				continue;
			const ImVec2 p = port_position(i, out);
			const std::string& name = channel_of(*widgets[i]);
			dl->AddCircleFilled(p, port_radius, name.empty() ? IM_COL32(28, 34, 48, 255) : wire_color, 20);
			dl->AddCircle(p, port_radius, IM_COL32(255, 255, 255, 220), 20, 1.5f);
			if (!name.empty() && (out || !fed(i)))
			{
				const ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.0f, name.c_str());
				const ImVec2 at(out ? p.x + port_radius + 4.0f : p.x - port_radius - 4.0f - size.x, p.y - size.y - port_radius * 0.5f);
				dl->AddRectFilled(ImVec2(at.x - 3.0f, at.y - 1.0f), ImVec2(at.x + size.x + 3.0f, at.y + size.y + 1.0f), IM_COL32(20, 24, 32, 200), 3.0f);
				dl->AddText(font, px, at, IM_COL32(200, 220, 255, 255), name.c_str());
			}
		}
	}
}
