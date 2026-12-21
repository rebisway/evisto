// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Wires between widgets of the presentation, including widgets on different slides. A control or a block has an output on its right edge; an
// instrument has an input on its left edge, a block one per value it reads. A wire drawn from an output to an input
// gives the input the channel of the output. The wires are only a picture of the channels: two widgets that share a
// name are connected, whoever gave it.

#include "ui/app.h"
#include "ui/camera_controller.h"
#include "ui/channel_manager.h"
#include "common/i18n.h"
#include "model/fields.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <map>

namespace ui
{
	namespace
	{
		constexpr float port_radius = 6.0f;					// pixels
		const ImU32 unnamed_wire = IM_COL32(90, 160, 255, 255);

		// A channel keeps the same hue wherever it is drawn. Mix the hash so similar names get different hues.
		ImU32 channel_color(const std::string& name, bool light)
		{
			if (name.empty())
				return unnamed_wire;
			uint32_t hash = 2166136261u;
			for (unsigned char c : name)
				hash = (hash ^ c) * 16777619u;
			hash ^= hash >> 16;
			hash *= 0x7feb352du;
			hash ^= hash >> 15;
			float r, g, b;
			ImGui::ColorConvertHSVtoRGB((hash % 3600u) / 3600.0f, light ? 0.85f : 0.65f, light ? 0.75f : 1.0f, r, g, b);
			return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, 1.0f));
		}

		ImU32 faded(ImU32 color, float opacity)
		{
			return (color & ~IM_COL32_A_MASK) | (ImU32)((color >> IM_COL32_A_SHIFT) * opacity) << IM_COL32_A_SHIFT;
		}

		// The rows of a connection that write a channel (outputs: `send` false) or read one (inputs: `send` true)
		std::vector<model::ConnectionWidget::Row*> rows_of(model::Widget& w, bool send)
		{
			std::vector<model::ConnectionWidget::Row*> rows;
			for (auto& row : static_cast<model::ConnectionWidget&>(w).rows)
				if (row.send == send)
					rows.push_back(&row);
			return rows;
		}

		// A form publishes each field except the clipboard button.
		std::vector<model::FormWidget::Field*> fields_of(model::Widget& w)
		{
			std::vector<model::FormWidget::Field*> fields;
			for (auto& field : static_cast<model::FormWidget&>(w).fields)
				if (field.kind != model::FormWidget::Field::Kind::Copy)
					fields.push_back(&field);
			return fields;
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
			case model::WidgetType::Block: return static_cast<const model::BlockWidget&>(w).output_count();
			case model::WidgetType::Gear: return 1;
			case model::WidgetType::TruthTable: return (int)static_cast<const model::TruthTableWidget&>(w).outputs.size();
			case model::WidgetType::Form: return (int)fields_of(const_cast<model::Widget&>(w)).size();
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
			case model::WidgetType::Block: return &static_cast<model::BlockWidget&>(w).output_channel(slot);
			case model::WidgetType::Gear: return &static_cast<model::GearWidget&>(w).output;
			case model::WidgetType::TruthTable: return &static_cast<model::TruthTableWidget&>(w).outputs[slot];
			case model::WidgetType::Form: return &fields_of(w)[slot]->name;
			case model::WidgetType::Connection: return &rows_of(w, false)[slot]->channel;
			default: return nullptr;
			}
		}

		// Fixed script inputs may rename an output. A form field must keep a valid, unique name.
		bool name_output(model::Widget& w, std::string& out, const std::string& name)
		{
			if (w.type() == model::WidgetType::Form)
			{
				if (name.empty() || name.find_first_of(" .{}") != std::string::npos)
					return false;
				for (const auto& field : static_cast<const model::FormWidget&>(w).fields)
					if (&field.name != &out && field.name == name)
						return false;
			}
			out = name;
			return true;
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
			case model::WidgetType::Gear: return static_cast<const model::GearWidget&>(w).mesh.empty() ? 1 : 0;
			case model::WidgetType::TruthTable: return (int)static_cast<const model::TruthTableWidget&>(w).inputs.size();
			case model::WidgetType::Speaker: return static_cast<const model::SpeakerWidget&>(w).input_count();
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
			case model::WidgetType::Gear: return &static_cast<model::GearWidget&>(w).channel;
			case model::WidgetType::TruthTable: return &static_cast<model::TruthTableWidget&>(w).inputs[slot];
			case model::WidgetType::Speaker: return &static_cast<model::SpeakerWidget&>(w).input_channel(slot);
			case model::WidgetType::Connection: return &rows_of(w, true)[slot]->channel;
			default: return nullptr;
			}
		}

		const std::string& channel_in(const model::Widget& w, int slot)
		{
			return w.type() == model::WidgetType::Script ? script_channels(w).inputs[slot] : *input_of(const_cast<model::Widget&>(w), slot);
		}

		bool feedback_allowed(const model::Widget& w)
		{
			return w.type() == model::WidgetType::Block && static_cast<const model::BlockWidget&>(w).sequential();
		}

		void bezier(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color, float thickness)
		{
			const float pull = std::max(std::fabs(b.x - a.x) * 0.5f, 40.0f);
			dl->AddBezierCubic(a, ImVec2(a.x + pull, a.y), ImVec2(b.x - pull, b.y), b, color, thickness);
		}
	}

	// A port on the left or right edge of a widget, in the view of its own slide.
	ImVec2 App::port_position(WirePort port, bool output) const
	{
		const model::Widget& w = *_presentation.slides[port.slide].widgets[port.widget];
		ImVec2 k[4];
		_layout.widget_corners(port.slide, w, k);
		const view::Camera cam = slide_camera(port.slide);
		// On a block the ports share the part under its band.
		const float body = w.type() == model::WidgetType::Block ? 0.3f : 0.0f;
		const float f = body + (1.0f - body) * (port.slot + 1.0f) / ((output ? output_count(w) : input_count(w)) + 1.0f);
		const ImVec2 p = output ? ImVec2(k[1].x + (k[2].x - k[1].x) * f, k[1].y + (k[2].y - k[1].y) * f)
			: ImVec2(k[0].x + (k[3].x - k[0].x) * f, k[0].y + (k[3].y - k[0].y) * f);
		ImVec2 screen = cam.to_screen(p);
		if (port.slide < (int)_layout.shown.size() && _layout.shown[port.slide] < 1.0f)
		{
			const ImVec2 center = _camera.to_screen(_layout.centers[port.slide]);
			const float shown = _layout.shown[port.slide];
			screen = ImVec2(center.x + (screen.x - center.x) * shown, center.y + (screen.y - center.y) * shown);
		}
		return screen;
	}

	model::WireMode App::wire_display() const
	{
		return _editing ? _prefs.show_wires : _talk_wire_override.value_or(_presentation.talk_wires);
	}

	const char* App::wire_mode_label(model::WireMode mode)
	{
		static const char* keys[] = { "WIRE_MODE_HIDDEN", "WIRE_MODE_PERMANENT", "WIRE_MODE_ACTIVITY" };
		return TR(keys[(int)mode]);
	}

	void App::set_wire_mode(model::WireMode mode)
	{
		if (wire_display() == mode)
			return;
		_wire_from = {};
		_channels->clear_wire_activity();
		if (_editing)
		{
			_prefs.show_wires = mode;
			save_preferences();
		}
		else
			_talk_wire_override = mode;
	}

	void App::toggle_wires()
	{
		set_wire_mode((model::WireMode)(((int)wire_display() + 1) % 3));
	}

	bool App::wires_shown() const
	{
		return wire_display() != model::WireMode::Hidden && (!_editing || _tool == Tool::None);
	}

	bool App::wire_slide_shown(int slide) const
	{
		return slide >= 0 && slide < (int)_presentation.slides.size() && slide < (int)_layout.centers.size()
			&& !_presentation.slides[slide].hidden && (slide >= (int)_layout.shown.size() || _layout.shown[slide] > 0.0f);
	}

	// Find the closest port on any slide; small ports remain visible in the overview but cannot be dragged there.
	App::WirePort App::port_at(ImVec2 screen, bool output) const
	{
		WirePort found;
		float best = FLT_MAX;
		if (!wires_shown())
			return found;
		for (int s = (int)_presentation.slides.size() - 1; s >= 0; s--)
		{
			if (!wire_slide_shown(s))
				continue;
			const float size = _layout.diameter * slide_camera(s).scale();
			if (size < 100.0f)
				continue;
			const float r = std::clamp(size / 55.0f, 2.0f, port_radius) + 4.0f;
			const auto& widgets = _presentation.slides[s].widgets;
			for (int i = (int)widgets.size() - 1; i >= 0; i--)
			{
				if (widgets[i]->hidden)
					continue;
				const int count = output ? output_count(*widgets[i]) : input_count(*widgets[i]);
				for (int k = 0; k < count; k++)
				{
					const ImVec2 p = port_position({ s, i, k }, output);
					const float dx = screen.x - p.x, dy = screen.y - p.y, distance = dx * dx + dy * dy;
					if (distance <= r * r && distance < best)
						found = { s, i, k }, best = distance;
				}
			}
		}
		return found;
	}

	bool App::wires_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		if (!_editing || !wires_shown() || wire_display() != model::WireMode::Permanent)
			return _wire_from = {}, false;
		if (_wire_from)
		{
			const WirePort from = _wire_from;
			if (!wire_slide_shown(from.slide) || from.widget >= (int)_presentation.slides[from.slide].widgets.size())
				return _wire_from = {}, false;
			model::Widget& source = *_presentation.slides[from.slide].widgets[from.widget];
			if (from.slot >= output_count(source) || source.hidden)
				return _wire_from = {}, false;
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
				return true;
			WirePort target = io.WantCaptureMouse ? WirePort{} : port_at(io.MousePos, false);
			if (!target && !io.WantCaptureMouse)
			{
				// Let go on a widget: its first free input, else its first one.
				const int s = _layout.slide_at(_camera.to_world(io.MousePos));
				if (wire_slide_shown(s))
				{
					const int under = _layout.widget_at(_presentation, s, slide_camera(s).to_world(io.MousePos));
					if (under >= 0)
					{
						const model::Widget& w = *_presentation.slides[s].widgets[under];
						if (input_count(w) > 0)
						{
							target = { s, under, 0 };
							for (int k = input_count(w) - 1; k >= 0; k--)
								if (channel_in(w, k).empty())
									target.slot = k;
						}
					}
				}
			}
			if (target && (!target.same_widget(from) || feedback_allowed(source)) && !is_locked(target.slide, target.widget))
			{
				model::Widget& to = *_presentation.slides[target.slide].widgets[target.widget];
				std::string* out = output_of(source, from.slot);
				std::string* in = input_of(to, target.slot);
				bool changed = false;
				if (!to.hidden && in)
				{
					if (out && out->empty())
					{
						const auto kind = source.type();
						*out = new_channel_name(kind == model::WidgetType::Block ? "block" : kind == model::WidgetType::TruthTable ? "logic" : kind == model::WidgetType::Connection ? "mqtt"
							: kind == model::WidgetType::Gear ? "gear" : kind == model::WidgetType::Form ? "field" : "switch");
					}
					*in = channel_out(source, from.slot);
					changed = true;
				}
				else if (!to.hidden && out && !is_locked(from.slide, from.widget) && !model::Fields::constant(channel_in(to, target.slot)))
				{
					// A fixed script input gives its channel name to an editable output.
					changed = name_output(source, *out, channel_in(to, target.slot));
				}
				if (changed)
				{
					select(target.slide, { target.widget });
					touch();
				}
			}
			_wire_from = {};
			_camera_controller->pressed = _camera_controller->dragged = false;
			return true;
		}
		if (io.WantCaptureMouse)
			return false;
		const WirePort out = port_at(io.MousePos, true), in = out ? WirePort{} : port_at(io.MousePos, false);
		if (!out && !in)
			return false;
		const WirePort hovered = out ? out : in;
		auto& w = *_presentation.slides[hovered.slide].widgets[hovered.widget];
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetTooltip("%s", TR(w.type() == model::WidgetType::Script ? (out ? "SCRIPT_WIRE_OUT_TIP" : "SCRIPT_WIRE_IN_TIP") : (out ? "WIRE_OUT_TIP" : "WIRE_IN_TIP")));
		if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			return true;
		if (out)
			_wire_from = out;
		else
		{
			// Pick up a connected input, wherever the source is in the presentation.
			std::string* channel = input_of(w, in.slot);
			if (!channel || channel->empty() || is_locked(in.slide, in.widget))
				return true;
			for (int s = 0; s < (int)_presentation.slides.size(); s++)
			{
				const auto& widgets = _presentation.slides[s].widgets;
				for (int i = 0; i < (int)widgets.size(); i++)
					for (int k = 0; k < output_count(*widgets[i]); k++)
						if (channel_out(*widgets[i], k) == *channel && (!in.same_widget({ s, i, k }) || feedback_allowed(w)))
							_wire_from = { s, i, k };
			}
			channel->clear();
			touch();
		}
		_pending_grab = 0;
		_camera_controller->pressed = _camera_controller->dragged = false;
		return true;
	}

	void App::draw_wires(ImDrawList* dl)
	{
		if (!wires_shown())
			return;
		struct Port
		{
			WirePort at;
			ImVec2 screen;
			std::string name;
			float size, scale;
			bool output;
		};
		std::vector<Port> ports;
		std::map<std::string, std::vector<size_t>> outputs;
		// Collect all ports once, using each slide's own camera.
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			if (!wire_slide_shown(s))
				continue;
			const float scale = slide_camera(s).scale(), size = _layout.diameter * scale;
			const auto& widgets = _presentation.slides[s].widgets;
			for (int i = 0; i < (int)widgets.size(); i++)
			{
				const auto& w = *widgets[i];
				if (w.hidden)
					continue;
				for (int k = 0; k < input_count(w); k++)
					ports.push_back({ { s, i, k }, port_position({ s, i, k }, false), channel_in(w, k), size, scale, false });
				for (int k = 0; k < output_count(w); k++)
				{
					const std::string& name = channel_out(w, k);
					if (!name.empty() && !model::Fields::constant(name))
						outputs[name].push_back(ports.size());
					ports.push_back({ { s, i, k }, port_position({ s, i, k }, true), name, size, scale, true });
				}
			}
		}
		struct ChannelStyle { ImU32 color; float opacity; };
		std::map<std::string, ChannelStyle> styles;
		const bool activity = wire_display() == model::WireMode::Activity;
		const double now = ImGui::GetTime(), duration = _prefs.wire_fade_ms / 1000.0;
		for (const Port& port : ports)
			if (!styles.count(port.name))
			{
				const float opacity = activity ? (port.name.empty() ? 0.0f : _channels->wire_activity(port.name, now, duration)) : 1.0f;
				styles.emplace(port.name, ChannelStyle{ channel_color(port.name, _prefs.light()), opacity });
			}
		// Each input receives a wire from every output of the same name, including on other slides.
		for (const Port& in : ports)
		{
			if (in.output)
				continue;
			const auto found = outputs.find(in.name);
			const auto& style = styles.at(in.name);
			if (found == outputs.end() || style.opacity <= 0.0f)
				continue;
			for (size_t index : found->second)
			{
				const Port& out = ports[index];
				const float scale = std::clamp(std::min(out.scale, in.scale) * 1.5f, 0.5f, 1.6f);
				const ImU32 shadow = faded(IM_COL32(0, 0, 0, 90), style.opacity), color = faded(style.color, style.opacity);
				if (out.at.same_widget(in.at))
				{
					const auto& w = *_presentation.slides[out.at.slide].widgets[out.at.widget];
					if (!feedback_allowed(w)) continue;
					const float gap = 18.0f * scale;
					const float bottom = std::max(out.screen.y, in.screen.y) + w.frame.h * out.scale * 0.5f + gap;
					const ImVec2 points[] = { out.screen, { out.screen.x + gap, out.screen.y }, { out.screen.x + gap, bottom },
						{ in.screen.x - gap, bottom }, { in.screen.x - gap, in.screen.y }, in.screen };
					dl->AddPolyline(points, 6, shadow, ImDrawFlags_None, 4.0f * scale);
					dl->AddPolyline(points, 6, color, ImDrawFlags_None, 2.0f * scale);
				}
				else
				{
					bezier(dl, out.screen, in.screen, shadow, 4.0f * scale);
					bezier(dl, out.screen, in.screen, color, 2.0f * scale);
				}
			}
		}
		if (_editing && _wire_from && wire_slide_shown(_wire_from.slide)
			&& _wire_from.widget < (int)_presentation.slides[_wire_from.slide].widgets.size()
			&& _wire_from.slot < output_count(*_presentation.slides[_wire_from.slide].widgets[_wire_from.widget]))
		{
			const auto& source = *_presentation.slides[_wire_from.slide].widgets[_wire_from.widget];
			bezier(dl, port_position(_wire_from, true), ImGui::GetIO().MousePos, channel_color(channel_out(source, _wire_from.slot), _prefs.light()), 2.0f);
		}

		// In the overview keep the dots small and omit the labels; names are readable when the slide is larger.
		ImFont* font = ImGui::GetFont();
		const float px = ImGui::GetFontSize() * 0.85f;
		for (const Port& port : ports)
		{
			const ImVec2 p = port.screen;
			const auto& style = styles.at(port.name);
			if (style.opacity <= 0.0f || (port.name.empty() && (!_editing || port.size < 100.0f)))
				continue;
			const float radius = std::clamp(port.size / 55.0f, 2.0f, port_radius);
			dl->AddCircleFilled(p, radius, faded(port.name.empty() ? IM_COL32(28, 34, 48, 255) : style.color, style.opacity), 20);
			dl->AddCircle(p, radius, faded(IM_COL32(255, 255, 255, 220), style.opacity), 20, std::min(radius * 0.5f, 1.5f));
			const auto& widget = *_presentation.slides[port.at.slide].widgets[port.at.widget];
			if (port.name.empty() || !_editing || port.size < 300.0f
				|| (!port.output && widget.type() != model::WidgetType::Script && outputs.count(port.name)))
				continue;
			const ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.0f, port.name.c_str());
			const ImVec2 at(port.output ? p.x + radius + 4.0f : p.x - radius - 4.0f - size.x, p.y - size.y - radius * 0.5f);
			dl->AddRectFilled(ImVec2(at.x - 3.0f, at.y - 1.0f), ImVec2(at.x + size.x + 3.0f, at.y + size.y + 1.0f), faded(IM_COL32(20, 24, 32, 200), style.opacity), 3.0f);
			dl->AddText(font, px, at, faded(IM_COL32(200, 220, 255, 255), style.opacity), port.name.c_str());
		}
	}
}
