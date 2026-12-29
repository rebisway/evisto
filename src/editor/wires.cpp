// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "common/route.h"
#include "editor/wires.h"
#include "app/fields.h"
#include "model/presentation.h"
#include "devices/media/sound.h"
#include "script/pyscript.h"
#include "settings/preferences.h"
#include "app/camera_controller.h"
#include "app/runtime/channel_manager.h"
#include "common/i18n.h"
#include "model/fields.h"
#include "imgui_widgets.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/audio.h"
#include "model/widgets/form.h"
#include "model/widgets/generative.h"
#include "model/widgets/clock.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
#include "model/widgets/connection.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <map>
#include <set>
#include <utility>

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
				return c.kind == model::ControlWidget::Kind::Joystick || c.kind == model::ControlWidget::Kind::Range || c.kind == model::ControlWidget::Kind::Piano ? 2 : c.kind == model::ControlWidget::Kind::Mixer ? (int)c.options.size() + 2 : 1;
			}
			case model::WidgetType::Block: return static_cast<const model::BlockWidget&>(w).output_count();
			case model::WidgetType::Algorithm: return static_cast<const model::AlgorithmWidget&>(w).kind == model::AlgorithmWidget::Kind::Assign || static_cast<const model::AlgorithmWidget&>(w).kind == model::AlgorithmWidget::Kind::Output
				|| static_cast<const model::AlgorithmWidget&>(w).kind == model::AlgorithmWidget::Kind::GrafcetAction ? 1 : 0;
			case model::WidgetType::Gear: return 1;
			case model::WidgetType::Physics: return (int)static_cast<const model::PhysicsWidget&>(w).outputs.size();
			case model::WidgetType::Generative: return 2;
			case model::WidgetType::Clock: return static_cast<const model::ClockWidget&>(w).kind == model::ClockWidget::Kind::FrameRate ? 1 : 0;
			case model::WidgetType::TruthTable: return (int)static_cast<const model::TruthTableWidget&>(w).outputs.size();
			case model::WidgetType::Form: return (int)fields_of(const_cast<model::Widget&>(w)).size();
			case model::WidgetType::Script: return (int)script_channels(w).outputs.size();
			case model::WidgetType::Speaker: return static_cast<const model::SpeakerWidget&>(w).source == model::SpeakerWidget::Source::Bus ? 1 : 0;
			case model::WidgetType::Audio: return 1;
			case model::WidgetType::Connection: return (int)rows_of(const_cast<model::Widget&>(w), false).size() + (static_cast<const model::ConnectionWidget&>(w).protocol == model::ConnectionWidget::Protocol::Midi ? 1 : 0);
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
					return slot < (int)c.options.size() ? &c.options[slot] : slot == (int)c.options.size() ? &c.channel : &c.audio_out;
				if (c.kind == model::ControlWidget::Kind::Piano && slot == 1) return &c.midi_out_bus;
				return slot == 1 ? &c.channel_y : &c.channel;
			}
			case model::WidgetType::Block: return &static_cast<model::BlockWidget&>(w).output_channel(slot);
			case model::WidgetType::Algorithm: return &static_cast<model::AlgorithmWidget&>(w).output;
			case model::WidgetType::Gear: return &static_cast<model::GearWidget&>(w).output;
			case model::WidgetType::Physics: return &static_cast<model::PhysicsWidget&>(w).outputs[slot].channel;
			case model::WidgetType::Clock: return &static_cast<model::ClockWidget&>(w).channel;
			case model::WidgetType::Generative: { auto& g = static_cast<model::GenerativeWidget&>(w); return slot == 0 ? &g.channel_out : &g.channel_data; }
			case model::WidgetType::TruthTable: return &static_cast<model::TruthTableWidget&>(w).outputs[slot];
			case model::WidgetType::Form: return &fields_of(w)[slot]->name;
			case model::WidgetType::Speaker: return &static_cast<model::SpeakerWidget&>(w).audio_out;
			case model::WidgetType::Audio: return &static_cast<model::AudioWidget&>(w).audio_out;
			case model::WidgetType::Connection:
			{
				auto rows = rows_of(w, false);
				return slot < (int)rows.size() ? &rows[slot]->channel : &static_cast<model::ConnectionWidget&>(w).midi_out_bus;
			}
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
				if (kind == model::InstrumentWidget::Kind::File)		// its channels are chosen in its properties
					return 0;
				if (kind == model::InstrumentWidget::Kind::Table || kind == model::InstrumentWidget::Kind::Chronogram || kind == model::InstrumentWidget::Kind::AlarmMap)		// its channels are listed by name
					return 0;
				return kind == model::InstrumentWidget::Kind::Xy || kind == model::InstrumentWidget::Kind::Alarms || kind == model::InstrumentWidget::Kind::Plot || kind == model::InstrumentWidget::Kind::Kpi || kind == model::InstrumentWidget::Kind::Horizon ? 2 : 1;
			}
			case model::WidgetType::Generative: return static_cast<const model::GenerativeWidget&>(w).kind == model::GenerativeWidget::Kind::Terrain ? 11 : 8;
			case model::WidgetType::Block: return static_cast<const model::BlockWidget&>(w).input_count();
			case model::WidgetType::Algorithm:
			{
				using Kind = model::AlgorithmWidget::Kind;
				const auto kind = static_cast<const model::AlgorithmWidget&>(w).kind;
				if (kind == Kind::Delay || kind == Kind::Append || kind == Kind::Input || kind == Kind::Output) return 1;
				return kind == Kind::Assign || kind == Kind::Condition || kind == Kind::Loop || kind == Kind::Repeat || kind == Kind::Wait || kind == Kind::For || kind == Kind::ListSet ? 2 : 0;
			}
			case model::WidgetType::Gear: return static_cast<const model::GearWidget&>(w).mesh.empty() ? 1 : 0;
			case model::WidgetType::Physics: return (int)static_cast<const model::PhysicsWidget&>(w).inputs.size() + 1;
			case model::WidgetType::TruthTable: return (int)static_cast<const model::TruthTableWidget&>(w).inputs.size();
			case model::WidgetType::Speaker: return static_cast<const model::SpeakerWidget&>(w).input_count();
			case model::WidgetType::Audio: return static_cast<const model::AudioWidget&>(w).input_count();
			case model::WidgetType::Control:
			{
				const auto& c = static_cast<const model::ControlWidget&>(w);
				return c.kind == model::ControlWidget::Kind::Piano ? 1 : c.kind == model::ControlWidget::Kind::Mixer ? (int)c.audio_inputs.size() : 0;
			}
			case model::WidgetType::Script: return (int)script_channels(w).inputs.size();
			case model::WidgetType::Connection:
				return static_cast<const model::ConnectionWidget&>(w).protocol != model::ConnectionWidget::Protocol::Gamepad ? (int)rows_of(const_cast<model::Widget&>(w), true).size() + (static_cast<const model::ConnectionWidget&>(w).protocol == model::ConnectionWidget::Protocol::Midi ? 1 : 0) : 0;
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
				if (m.listens())
					return &m.bus;
				return slot == 1 ? &m.channel_y : &m.channel;
			}
			case model::WidgetType::Block:
			{
				auto& b = static_cast<model::BlockWidget&>(w);
				return b.kind == model::BlockWidget::Kind::Generator ? &b.enabled_if : &b.inputs[slot].channel;
			}
			case model::WidgetType::Generative:
			{
				auto& g = static_cast<model::GenerativeWidget&>(w);
				std::string* const channels[] = { &g.channel_a, &g.channel_b, &g.channel_detail, &g.channel_speed, &g.channel_seed, &g.channel_color, &g.channel_accent, &g.channel_background, &g.channel_altitude, &g.channel_heading, &g.channel_fog, &g.channel_distance, &g.channel_path_at, &g.channel_amount };
				return channels[slot];
			}
			case model::WidgetType::Algorithm: { auto& a = static_cast<model::AlgorithmWidget&>(w); return slot == 0 ? &a.left_channel : &a.right_channel; }
			case model::WidgetType::Gear: return &static_cast<model::GearWidget&>(w).channel;
			case model::WidgetType::Physics:
			{
				auto& physics = static_cast<model::PhysicsWidget&>(w);
				return slot < (int)physics.inputs.size() ? &physics.inputs[slot].channel : &physics.reset;
			}
			case model::WidgetType::TruthTable: return &static_cast<model::TruthTableWidget&>(w).inputs[slot];
			case model::WidgetType::Speaker: return &static_cast<model::SpeakerWidget&>(w).input_channel(slot);
			case model::WidgetType::Audio: return &static_cast<model::AudioWidget&>(w).input_channel(slot);
			case model::WidgetType::Control:
			{
				auto& c = static_cast<model::ControlWidget&>(w);
				return c.kind == model::ControlWidget::Kind::Piano ? &c.midi_in_bus : &c.audio_inputs[slot];
			}
			case model::WidgetType::Connection:
			{
				auto rows = rows_of(w, true);
				return slot < (int)rows.size() ? &rows[slot]->channel : &static_cast<model::ConnectionWidget&>(w).midi_in_bus;
			}
			default: return nullptr;
			}
		}

		const std::string& channel_in(const model::Widget& w, int slot)
		{
			return w.type() == model::WidgetType::Script ? script_channels(w).inputs[slot] : *input_of(const_cast<model::Widget&>(w), slot);
		}

		model::PortType port_type(const model::Widget& w, int slot, bool output)
		{
			using P = model::PortType;
			if (w.type() == model::WidgetType::Instrument && !output && static_cast<const model::InstrumentWidget&>(w).listens())
				return P::Audio;
			if (w.type() == model::WidgetType::Audio) return output ? P::Audio : static_cast<const model::AudioWidget&>(w).input_type(slot);
			if (w.type() == model::WidgetType::Speaker && static_cast<const model::SpeakerWidget&>(w).source == model::SpeakerWidget::Source::Bus && (output || slot == 0)) return P::Audio;
			if (w.type() == model::WidgetType::Control)
			{
				const auto& c = static_cast<const model::ControlWidget&>(w);
				if (c.kind == model::ControlWidget::Kind::Piano && (!output || slot == 1)) return P::Midi;
				if (c.kind == model::ControlWidget::Kind::Mixer && (!output || slot > (int)c.options.size())) return P::Audio;
			}
			if (w.type() == model::WidgetType::Connection && static_cast<const model::ConnectionWidget&>(w).protocol == model::ConnectionWidget::Protocol::Midi
				&& slot == (output ? output_count(w) : input_count(w)) - 1) return P::Midi;
			return P::Control;
		}

		bool feedback_allowed(const model::Widget& w)
		{
			return w.type() == model::WidgetType::Block && static_cast<const model::BlockWidget&>(w).sequential();
		}

		// The line of a wire through its waypoints, in the chosen style; `segment` tells which part each point belongs to
		void trace(const std::vector<ImVec2>& through, int style, bool from_right, bool to_right,
			std::vector<ImVec2>& line, std::vector<int>& segment)
		{
			auto put = [&](ImVec2 p, int part) { line.push_back(p); segment.push_back(part); };
			const int last = (int)through.size() - 1;
			put(through[0], 0);
			for (int i = 0; i < last; i++)
			{
				const ImVec2 a = through[i], b = through[i + 1];
				if (style >= 2)			// around the widgets with waypoints of its own: right angles
				{
					if (last == 1)
					{
						const float middle = (a.x + b.x) * 0.5f;
						put({ middle, a.y }, i);
						put({ middle, b.y }, i);
					}
					else
						// one corner by part: a waypoint is on the line, without going back and forth to it
						put(i + 1 == last ? ImVec2(a.x, b.y) : ImVec2(b.x, a.y), i);
					put(b, i);
				}
				else if (style == 1)
					put(b, i);
				else
				{
					// a cubic curve which leaves and reaches the ports sideways and goes smoothly through the waypoints
					const float pull = std::max(std::fabs(b.x - a.x) * 0.5f, 40.0f);
					const ImVec2 c1 = i == 0 ? ImVec2(a.x + (from_right ? pull : -pull), a.y)
						: ImVec2(a.x + (b.x - through[i - 1].x) / 6.0f, a.y + (b.y - through[i - 1].y) / 6.0f);
					const ImVec2 c2 = i + 1 == last ? ImVec2(b.x + (to_right ? pull : -pull), b.y)
						: ImVec2(b.x - (through[i + 2].x - a.x) / 6.0f, b.y - (through[i + 2].y - a.y) / 6.0f);
					for (int k = 1; k <= 24; k++)
					{
						const float t = k / 24.0f, u = 1.0f - t;
						const float wa = u * u * u, w1 = 3.0f * u * u * t, w2 = 3.0f * u * t * t, wb = t * t * t;
						put({ wa * a.x + w1 * c1.x + w2 * c2.x + wb * b.x, wa * a.y + w1 * c1.y + w2 * c2.y + wb * b.y }, i);
					}
				}
			}
		}

		// The wire of `style` 3 between two ports of the slide `s`, around its widgets. It is computed relative to the
		// slide, so that it is kept while the view moves
		std::vector<ImVec2> routed(const std::vector<route::Rect>& rects, ImVec2 origin, float size, ImVec2 a, ImVec2 b, bool a_right, bool b_right)
		{
			static std::map<std::vector<float>, std::vector<route::Point>> known;
			auto local = [&](ImVec2 p) { return route::Point{ std::round((p.x - origin.x) / size * 2000.0f) / 2000.0f, std::round((p.y - origin.y) / size * 2000.0f) / 2000.0f }; };
			const route::Point from = local(a), to = local(b);
			std::vector<float> key{ from.x, from.y, to.x, to.y, a_right ? 1.0f : 0.0f, b_right ? 1.0f : 0.0f };
			for (const route::Rect& r : rects)
				key.insert(key.end(), { r.x0, r.y0, r.x1, r.y1 });
			auto found = known.find(key);
			if (found == known.end())
			{
				if (known.size() > 512)
					known.clear();
				found = known.emplace(key, route::around(from, to, a_right, b_right, rects, 0.012f)).first;
			}
			std::vector<ImVec2> line;
			for (const route::Point& p : found->second)
				line.push_back({ origin.x + p.x * size, origin.y + p.y * size });
			// the ends exactly on the ports
			if (!line.empty())
				line.front() = a, line.back() = b;
			return line;
		}

		void bezier(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color, float thickness, bool from_right, bool to_right)
		{
			const float pull = std::max(std::fabs(b.x - a.x) * 0.5f, 40.0f);
			dl->AddBezierCubic(a, ImVec2(a.x + (from_right ? pull : -pull), a.y), ImVec2(b.x + (to_right ? pull : -pull), b.y), b, color, thickness);
		}
	}

	static std::set<std::string> typed_names(const model::Presentation& presentation, model::PortType type)
	{
		std::set<std::string> names;
		for (const auto& slide : presentation.slides)
			for (const auto& w : slide.widgets)
			{
				for (int i = 0; i < input_count(*w); i++) if (port_type(*w, i, false) == type) names.insert(channel_in(*w, i));
				for (int i = 0; i < output_count(*w); i++) if (port_type(*w, i, true) == type) names.insert(channel_out(*w, i));
			}
		return names;
	}
	std::string new_typed_channel(const model::Presentation& presentation, model::PortType type, const std::string& stem)
	{
		const auto names = typed_names(presentation, type);
		for (int i = 1;; i++) { const std::string name = stem + std::to_string(i); if (!names.count(name)) return name; }
	}

	std::vector<ChannelPort> channel_ports(const model::Presentation& presentation)
	{
		std::vector<ChannelPort> ports;
		for (int s = 0; s < (int)presentation.slides.size(); s++)
		{
			const auto& widgets = presentation.slides[s].widgets;
			for (int i = 0; i < (int)widgets.size(); i++)
			{
				for (int k = 0; k < input_count(*widgets[i]); k++)
					ports.push_back({ s, i, channel_in(*widgets[i], k), port_type(*widgets[i], k, false), false });
				for (int k = 0; k < output_count(*widgets[i]); k++)
					ports.push_back({ s, i, channel_out(*widgets[i], k), port_type(*widgets[i], k, true), true });
			}
		}
		return ports;
	}

	bool typed_channel_row(const model::Presentation& presentation, const std::string& label, std::string& name, model::PortType type)
	{
		ImGui::PushID(label.c_str());
		imgui_widgets::row(label.c_str());
		ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
		bool changed = imgui_widgets::input("##typed_channel", name, TR("PROP_CHANNEL_HINT"));
		ImGui::SameLine();
		if (ImGui::ArrowButton("##typed_channels", ImGuiDir_Down)) ImGui::OpenPopup("##typed_list");
		if (ImGui::BeginPopup("##typed_list"))
		{
			for (const auto& n : typed_names(presentation, type)) if (!n.empty() && ImGui::Selectable(n.c_str(), n == name)) name = n, changed = true;
			ImGui::EndPopup();
		}
		ImGui::PopID();
		return changed;
	}

	// A port on the left or right edge of a widget, in the view of its own slide.
	ImVec2 Wires::port_position(WirePort port, bool output) const
	{
		const model::Widget& w = *_presentation.slides[port.slide].widgets[port.widget];
		ImVec2 k[4];
		_layout.widget_corners(port.slide, w, k);
		const view::Camera cam = slide_camera(port.slide);
		// On a block the ports share the part under its band.
		const float body = w.type() == model::WidgetType::Block ? 0.3f : 0.0f;
		const float f = body + (1.0f - body) * (port.slot + 1.0f) / ((output ? output_count(w) : input_count(w)) + 1.0f);
		const ImVec2 p = (output != w.mirror_ports) ? ImVec2(k[1].x + (k[2].x - k[1].x) * f, k[1].y + (k[2].y - k[1].y) * f)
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

	Wires::Wires(const Context& context, ChannelManager& channels, std::function<std::string(const std::string&)> new_channel_name)
		: EditPart(context), _channels(channels), _new_channel_name(std::move(new_channel_name))
	{
	}

	model::WireMode Wires::mode() const
	{
		return _editing ? _prefs.show_wires : _talk_mode.value_or(_presentation.talk_wires);
	}

	const char* Wires::mode_label(model::WireMode mode)
	{
		static const char* keys[] = { "WIRE_MODE_HIDDEN", "WIRE_MODE_PERMANENT", "WIRE_MODE_ACTIVITY" };
		return TR(keys[(int)mode]);
	}

	void Wires::set_mode(model::WireMode mode)
	{
		if (this->mode() == mode)
			return;
		_from = {};
		_channels.clear_wire_activity();
		if (_editing)
		{
			_prefs.show_wires = mode;
			save_preferences();
		}
		else
			_talk_mode = mode;
	}

	void Wires::toggle()
	{
		set_mode((model::WireMode)(((int)mode() + 1) % 3));
	}

	bool Wires::shown() const
	{
		return mode() != model::WireMode::Hidden;
	}

	bool Wires::slide_shown(int slide) const
	{
		return slide >= 0 && slide < (int)_presentation.slides.size() && slide < (int)_layout.centers.size()
			&& !_presentation.slides[slide].hidden && (slide >= (int)_layout.shown.size() || _layout.shown[slide] > 0.0f);
	}

	// Find the closest port on any slide; small ports remain visible in the overview but cannot be dragged there.
	Wires::WirePort Wires::port_at(ImVec2 screen, bool output) const
	{
		WirePort found;
		float best = FLT_MAX;
		if (!shown())
			return found;
		for (int s = (int)_presentation.slides.size() - 1; s >= 0; s--)
		{
			if (!slide_shown(s))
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

	ImVec2 Wires::flow_position(WirePort port, bool output) const
	{
		const auto& node = static_cast<const model::AlgorithmWidget&>(*_presentation.slides[port.slide].widgets[port.widget]);
		ImVec2 corners[4];
		_layout.widget_corners(port.slide, node, corners);
		float x, y;
		int side_x, side_y;
		node.flow_port(output, port.slot, x, y, side_x, side_y);
		const ImVec2 top(corners[0].x + (corners[1].x - corners[0].x) * x, corners[0].y + (corners[1].y - corners[0].y) * x);
		const ImVec2 bottom(corners[3].x + (corners[2].x - corners[3].x) * x, corners[3].y + (corners[2].y - corners[3].y) * x);
		return slide_camera(port.slide).to_screen(ImVec2(top.x + (bottom.x - top.x) * y, top.y + (bottom.y - top.y) * y));
	}

	Wires::WirePort Wires::flow_port_at(ImVec2 screen, bool output) const
	{
		WirePort found;
		float best = 100.0f;
		for (int s = 0; s < (int)_presentation.slides.size(); ++s)
		{
			if (!slide_shown(s) || _layout.diameter * slide_camera(s).scale() < 100.0f) continue;
			const auto& widgets = _presentation.slides[s].widgets;
			for (int i = 0; i < (int)widgets.size(); ++i)
			{
				if (widgets[i]->type() != model::WidgetType::Algorithm || widgets[i]->hidden || widgets[i]->unbuilt) continue;
				const auto& node = static_cast<const model::AlgorithmWidget&>(*widgets[i]);
				const int count = output ? node.flow_outputs() : (int)node.flow_input();
				for (int k = 0; k < count; ++k)
				{
					const ImVec2 p = flow_position({s,i,k}, output);
					const float dx = p.x-screen.x, dy = p.y-screen.y, distance = dx*dx+dy*dy;
					if (distance < best) found = {s,i,k}, best = distance;
				}
			}
		}
		return found;
	}

	bool Wires::flow_input()
	{
		using Node = model::AlgorithmWidget;
		const auto& io = ImGui::GetIO();
		if (!_editing || ImGui::IsKeyPressed(ImGuiKey_Escape)) { _flow_from = {}; return false; }
		if (_flow_from)
		{
			const WirePort from = _flow_from;
			if (!slide_shown(from.slide) || from.widget >= (int)_presentation.slides[from.slide].widgets.size()) { _flow_from = {}; return false; }
			auto& source = *_presentation.slides[from.slide].widgets[from.widget];
			if (source.type() != model::WidgetType::Algorithm || is_locked(from.slide,from.widget)) { _flow_from = {}; return false; }
			auto& node = static_cast<Node&>(source);
			if (from.slot >= node.flow_outputs()) { _flow_from = {}; return false; }
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) return true;
			const WirePort target = io.WantCaptureMouse ? WirePort{} : flow_port_at(io.MousePos, false);
			if (target && target.slide == from.slide && !from.same_widget(target))
			{
				const auto& to = static_cast<const Node&>(*_presentation.slides[target.slide].widgets[target.widget]);
				if (to.program == node.program && !to.name.empty() && node.accepts_flow(from.slot, to.kind))
				{
					node.flow_target(from.slot) = to.name;
					touch();
				}
			}
			_flow_from = {};
			_camera_controller.pressed = _camera_controller.dragged = false;
			return true;
		}
		if (io.WantCaptureMouse) return false;
		const WirePort out = flow_port_at(io.MousePos, true), in = out ? WirePort{} : flow_port_at(io.MousePos, false);
		if (!out && !in) return false;
		const WirePort hovered = out ? out : in;
		// Both kinds of connector may sit on the same edge. Give the closest one the click.
		if (shown() && mode() == model::WireMode::Permanent)
		{
			const WirePort data_out = port_at(io.MousePos,true), data_in = port_at(io.MousePos,false);
			const ImVec2 flow = flow_position(hovered,(bool)out);
			const float flow_distance = std::hypot(flow.x-io.MousePos.x,flow.y-io.MousePos.y);
			for (bool output : {true,false})
			{
				const WirePort data = output ? data_out : data_in;
				if (!data) continue;
				const ImVec2 p = port_position(data,output);
				if (std::hypot(p.x-io.MousePos.x,p.y-io.MousePos.y) < flow_distance) return false;
			}
		}
		const auto& node = static_cast<const Node&>(*_presentation.slides[hovered.slide].widgets[hovered.widget]);
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetTooltip("%s", TR(out ? node.flow_label(out.slot) : "ALGO_FLOW_IN"));
		if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left)) return true;
		if (out && !is_locked(out.slide,out.widget)) _flow_from = out;
		else if (in)
		{
			auto& widgets = _presentation.slides[in.slide].widgets;
			for (int i = 0; i < (int)widgets.size() && !_flow_from; ++i)
			{
				if (widgets[i]->type() != model::WidgetType::Algorithm || is_locked(in.slide,i)) continue;
				auto& source = static_cast<Node&>(*widgets[i]);
				if (source.program != node.program) continue;
				for (int k = 0; k < source.flow_outputs(); ++k)
					if (!node.name.empty() && source.flow_has(k, node.name))
					{
						_flow_from = {in.slide,i,k}; source.flow_remove(k, node.name); touch(); break;
					}
			}
		}
		_camera_controller.pressed = _camera_controller.dragged = false;
		return true;
	}

	void Wires::draw_flow_ports(ImDrawList* dl)
	{
		if (!_editing) return;
		for (int s = 0; s < (int)_presentation.slides.size(); ++s)
		{
			if (!slide_shown(s)) continue;
			const float size = _layout.diameter * slide_camera(s).scale();
			if (size < 100.0f) continue;
			const float radius = std::clamp(size / 65.0f, 3.0f, 6.0f);
			const auto& widgets = _presentation.slides[s].widgets;
			for (int i = 0; i < (int)widgets.size(); ++i)
			{
				if (widgets[i]->type() != model::WidgetType::Algorithm || widgets[i]->hidden || widgets[i]->unbuilt) continue;
				const auto& node = static_cast<const model::AlgorithmWidget&>(*widgets[i]);
				auto draw = [&](int slot, bool output) {
					const ImVec2 p = flow_position({s,i,slot},output);
					const ImU32 color = output && slot == 1 ? IM_COL32(239,177,82,255) : IM_COL32(92,192,235,255);
					dl->AddRectFilled(ImVec2(p.x-radius,p.y-radius),ImVec2(p.x+radius,p.y+radius),color,2.0f);
					dl->AddRect(ImVec2(p.x-radius,p.y-radius),ImVec2(p.x+radius,p.y+radius),IM_COL32_WHITE,2.0f);
					if (output && node.flow_outputs() == 2 && size >= 300.0f)
					{
						const char* label = TR(node.flow_label(slot));
						const ImVec2 text = ImGui::CalcTextSize(label);
						// a flowchart draws its own answers on the slide
						if (!node.flowchart)
							dl->AddText(ImVec2(node.mirror_ports ? p.x-radius-4-text.x : p.x+radius+4,p.y-text.y*0.5f),color,label);
					}
				};
				if (node.flow_input()) draw(0,false);
				for (int k=0;k<node.flow_outputs();++k) draw(k,true);
			}
		}
		if (_flow_from && slide_shown(_flow_from.slide) && _flow_from.widget < (int)_presentation.slides[_flow_from.slide].widgets.size())
		{
			const auto& widget = *_presentation.slides[_flow_from.slide].widgets[_flow_from.widget];
			if (widget.type() == model::WidgetType::Algorithm && _flow_from.slot < static_cast<const model::AlgorithmWidget&>(widget).flow_outputs())
				bezier(dl, flow_position(_flow_from,true), ImGui::GetIO().MousePos, IM_COL32(92,192,235,255), 2.0f, !widget.mirror_ports, widget.mirror_ports);
		}
	}

	// Double click on a wire: a new waypoint; on a waypoint: removes it; a waypoint is dragged
	bool Wires::points_input()
	{
		const ImGuiIO& io = ImGui::GetIO();
		auto widget_of = [&](const WirePort& at) -> model::Widget* {
			if (at.slide < 0 || at.slide >= (int)_presentation.slides.size() || at.widget >= (int)_presentation.slides[at.slide].widgets.size())
				return nullptr;
			return _presentation.slides[at.slide].widgets[at.widget].get();
		};
		auto relative = [&](int slide) {
			const ImVec2 world = slide_camera(slide).to_world(io.MousePos), center = _layout.centers[slide];
			return ImVec2((world.x - center.x) / _layout.diameter, (world.y - center.y) / _layout.diameter);
		};
		auto taken = [&] { _camera_controller.pressed = _camera_controller.dragged = false; return true; };

		if (_point >= 0)
		{
			model::Widget* to = widget_of(_point_of);
			std::vector<float>* points = to ? &to->wire_points[_point_of.slot] : nullptr;
			if (!points || (size_t)(2 * _point + 1) >= points->size())
				return _point = -1, false;
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
				return _point = -1, touch(), taken();
			const ImVec2 at = relative(_point_of.slide);
			(*points)[2 * _point] = at.x;
			(*points)[2 * _point + 1] = at.y;
			return taken();
		}
		if (io.WantCaptureMouse)
			return false;
		// a wire ends on its ports: a press there draws a new one or unplugs it
		const bool on_port = port_at(io.MousePos, true) || port_at(io.MousePos, false);
		for (const WirePath& path : _paths)
		{
			model::Widget* to = widget_of(path.to);
			if (!to || is_locked(path.to.slide, path.to.widget))
				continue;
			const view::Camera cam = slide_camera(path.to.slide);
			const ImVec2 center = _layout.centers[path.to.slide];
			const auto found = to->wire_points.find(path.to.slot);
			for (size_t i = 0; found != to->wire_points.end() && i + 1 < found->second.size(); i += 2)
			{
				const ImVec2 p = cam.to_screen({ center.x + found->second[i] * _layout.diameter, center.y + found->second[i + 1] * _layout.diameter });
				if (std::fabs(p.x - io.MousePos.x) > 8.0f || std::fabs(p.y - io.MousePos.y) > 8.0f)
					continue;
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					found->second.erase(found->second.begin() + i, found->second.begin() + i + 2);
					touch();
				}
				else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
					_point_of = path.to, _point = (int)i / 2;
				return taken();
			}
			// a click on a wire stays with the wire, not with what lies under it
			if (on_port || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				continue;
			for (size_t i = 0; i + 1 < path.line.size(); i++)
			{
				// distance from the mouse to the segment
				const ImVec2 a = path.line[i], b = path.line[i + 1];
				const float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
				const float t = length > 0.0f ? std::clamp(((io.MousePos.x - a.x) * dx + (io.MousePos.y - a.y) * dy) / length, 0.0f, 1.0f) : 0.0f;
				if (std::hypot(a.x + t * dx - io.MousePos.x, a.y + t * dy - io.MousePos.y) > 6.0f)
					continue;
				if (!ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					select(path.to.slide, { path.to.widget });
					_selected = path.to;
					return taken();
				}
				std::vector<float>& points = to->wire_points[path.to.slot];
				const size_t where = std::min(points.size(), (size_t)path.segment[i + 1] * 2);
				const ImVec2 at = relative(path.to.slide);
				points.insert(points.begin() + where, { at.x, at.y });
				touch();
				return taken();
			}
		}
		return false;
	}

	bool Wires::input()
	{
		if (!_from && flow_input()) return true;
		const ImGuiIO& io = ImGui::GetIO();
		if (!_editing || !shown() || mode() != model::WireMode::Permanent)
			return _from = {}, _point = -1, false;
		if (!_from && points_input())
			return true;
		if (_from)
		{
			const WirePort from = _from;
			if (!slide_shown(from.slide) || from.widget >= (int)_presentation.slides[from.slide].widgets.size())
				return _from = {}, false;
			model::Widget& source = *_presentation.slides[from.slide].widgets[from.widget];
			if (from.slot >= output_count(source) || source.hidden)
				return _from = {}, false;
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
				return true;
			const auto source_type = port_type(source, from.slot, true);
			WirePort target = io.WantCaptureMouse ? WirePort{} : port_at(io.MousePos, false);
			if (target && port_type(*_presentation.slides[target.slide].widgets[target.widget], target.slot, false) != source_type)
			{
				_from = {};
				_camera_controller.pressed = _camera_controller.dragged = false;
				return true;
			}
			if (!target && !io.WantCaptureMouse)
			{
				// Let go on a widget: its first free input, else its first one.
				const int s = _layout.slide_at(_camera.to_world(io.MousePos));
				if (slide_shown(s))
				{
					const int under = _layout.widget_at(_presentation, s, slide_camera(s).to_world(io.MousePos));
					if (under >= 0)
					{
						const model::Widget& w = *_presentation.slides[s].widgets[under];
						for (int k = input_count(w) - 1; k >= 0; k--)
							if (port_type(w, k, false) == source_type && (!target || channel_in(w, k).empty())) target = { s, under, k };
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
						*out = source_type != model::PortType::Control ? new_typed_channel(_presentation, source_type, source_type == model::PortType::Audio ? "audio" : "midi") : _new_channel_name(kind == model::WidgetType::Block ? "block" : kind == model::WidgetType::TruthTable ? "logic" : kind == model::WidgetType::Connection ? "mqtt"
							: kind == model::WidgetType::Gear ? "gear" : kind == model::WidgetType::Physics ? "body" : kind == model::WidgetType::Form ? "field" : "switch");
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
			_from = {};
			_camera_controller.pressed = _camera_controller.dragged = false;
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
			_from = out;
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
						if (port_type(*widgets[i], k, true) == port_type(w, in.slot, false) && channel_out(*widgets[i], k) == *channel && (!in.same_widget({ s, i, k }) || feedback_allowed(w)))
							_from = { s, i, k };
			}
			channel->clear();
			touch();
		}
		_camera_controller.pressed = _camera_controller.dragged = false;
		return true;
	}

	void Wires::draw(ImDrawList* dl, bool tool)
	{
		if (!tool)
			draw_flow_ports(dl);
		// a wire set to show stays when the presentation hides them, unless the speaker hid them
		if ((_editing && tool) || (!_editing && _talk_mode == model::WireMode::Hidden))
			return;
		const model::WireMode global = mode();
		struct Port
		{
			WirePort at;
			ImVec2 screen;
			std::string name;
			float size, scale;
			bool output, right;
			model::PortType type;
		};
		using Channel = std::pair<model::PortType, std::string>;
		std::vector<Port> ports;
		std::map<Channel, std::vector<size_t>> outputs;
		// Collect all ports once, using each slide's own camera.
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			if (!slide_shown(s))
				continue;
			const float scale = slide_camera(s).scale(), size = _layout.diameter * scale;
			const auto& widgets = _presentation.slides[s].widgets;
			for (int i = 0; i < (int)widgets.size(); i++)
			{
				const auto& w = *widgets[i];
				if (w.hidden)
					continue;
				for (int k = 0; k < input_count(w); k++)
					ports.push_back({ { s, i, k }, port_position({ s, i, k }, false), channel_in(w, k), size, scale, false, w.mirror_ports, port_type(w, k, false) });
				for (int k = 0; k < output_count(w); k++)
				{
					const std::string& name = channel_out(w, k);
					const auto type = port_type(w, k, true);
					if (!name.empty() && (type != model::PortType::Control || !model::Fields::constant(name))) outputs[{ type, name }].push_back(ports.size());
					ports.push_back({ { s, i, k }, port_position({ s, i, k }, true), name, size, scale, true, !w.mirror_ports, type });
				}
			}
		}
		// live: how recently the channel changed; shade: less than 1 when another channel is isolated
		struct ChannelStyle { ImU32 color; float opacity, live, shade; };
		std::map<Channel, ChannelStyle> styles;
		const double now = ImGui::GetTime(), duration = _prefs.wire_fade_ms / 1000.0;
		for (const Port& port : ports)
		{
			const Channel key{ port.type, port.name };
			if (styles.count(key)) continue;
			const float live = port.name.empty() ? 0.0f : port.type == model::PortType::Midi ? _channels.midi_activity(port.name, now, duration)
					: port.type == model::PortType::Audio ? _channels.audio_activity(port.name, media::sound::audio_level(port.name), now, duration) : _channels.wire_activity(port.name, now, duration);
			const std::string color_name = port.type == model::PortType::Control ? port.name : std::to_string((int)port.type) + port.name;
			// an isolated channel leaves the others barely visible
			const float shade = !filter.empty() && port.name != filter ? 0.12f : 1.0f;
			const float opacity = global == model::WireMode::Activity ? live * shade : shade;
			styles.emplace(key, ChannelStyle{ channel_color(color_name, _prefs.light()), opacity, live, shade });
		}
		// a port shows as much as the most visible of its wires
		std::vector<float> port_opacity;
		for (const Port& port : ports)
			port_opacity.push_back(global == model::WireMode::Hidden ? 0.0f : styles.at({ port.type, port.name }).opacity);
		// dots which run from the source to the input while the channel changes
		auto flow = [&](const ImVec2* line, int count, float scale, ImU32 color) {
			const float spacing = 34.0f * scale;
			float next = (float)std::fmod(now * 70.0 * scale, (double)spacing);
			for (int i = 0; i + 1 < count; i++)
			{
				const ImVec2 a = line[i], b = line[i + 1];
				const float length = std::hypot(b.x - a.x, b.y - a.y);
				for (; next < length; next += spacing)
					dl->AddCircleFilled({ a.x + (b.x - a.x) * next / length, a.y + (b.y - a.y) * next / length }, 3.2f * scale, color, 10);
				next -= length;
			}
		};
		// Each input receives a wire from every output of the same name, including on other slides.
		_paths.clear();
		for (const Port& in : ports)
		{
			if (in.output)
				continue;
			const Channel key{ in.type, in.name };
			const auto found = outputs.find(key);
			const auto& style = styles.at(key);
			if (found == outputs.end())
				continue;
			const auto& modes = _presentation.slides[in.at.slide].widgets[in.at.widget]->wire_modes;
			const auto own = modes.find(in.at.slot);
			const model::WireMode mode = own != modes.end() ? own->second : global;
			float opacity = mode == model::WireMode::Activity ? style.live * style.shade : mode == model::WireMode::Permanent ? style.shade : 0.0f;
			// in the creation mode a hidden wire stays faint, so that it can be shown again
			if (mode == model::WireMode::Hidden && _editing && global != model::WireMode::Hidden)
				opacity = 0.2f * style.shade;
			if (opacity <= 0.0f)
				continue;
			for (size_t index : found->second)
			{
				const Port& out = ports[index];
				for (const size_t end : { index, (size_t)(&in - ports.data()) })
					port_opacity[end] = std::max(port_opacity[end], opacity);
				const bool running = _prefs.wire_flow && style.live > 0.0f && mode != model::WireMode::Hidden;
				const ImU32 dots = faded(IM_COL32(255, 255, 255, 230), opacity * style.live);
				const float scale = std::clamp(std::min(out.scale, in.scale) * 1.5f, 0.5f, 1.6f);
				const ImU32 shadow = faded(IM_COL32(0, 0, 0, 90), opacity), color = faded(style.color, opacity);
				if (out.at.same_widget(in.at))
				{
					const auto& w = *_presentation.slides[out.at.slide].widgets[out.at.widget];
					if (!feedback_allowed(w)) continue;
					const float gap = 18.0f * scale;
					const float bottom = std::max(out.screen.y, in.screen.y) + w.frame.h * out.scale * 0.5f + gap;
					const ImVec2 points[] = { out.screen, { out.screen.x + (out.right ? gap : -gap), out.screen.y }, { out.screen.x + (out.right ? gap : -gap), bottom },
						{ in.screen.x + (in.right ? gap : -gap), bottom }, { in.screen.x + (in.right ? gap : -gap), in.screen.y }, in.screen };
					dl->AddPolyline(points, 6, shadow, ImDrawFlags_None, 4.0f * scale);
					dl->AddPolyline(points, 6, color, ImDrawFlags_None, 2.0f * scale);
					if (running)
						flow(points, 6, scale, dots);
				}
				else
				{
					const auto& to = *_presentation.slides[in.at.slide].widgets[in.at.widget];
					std::vector<ImVec2> through{ out.screen };
					if (const auto points = to.wire_points.find(in.at.slot); points != to.wire_points.end())
					{
						const view::Camera cam = slide_camera(in.at.slide);
						const ImVec2 center = _layout.centers[in.at.slide];
						for (size_t i = 0; i + 1 < points->second.size(); i += 2)
							through.push_back(cam.to_screen({ center.x + points->second[i] * _layout.diameter, center.y + points->second[i + 1] * _layout.diameter }));
					}
					through.push_back(in.screen);
					WirePath path{ in.at, {}, {} };
					// the slide which the wire reaches may override the preferences
					const model::Slide& reached = _presentation.slides[in.at.slide];
					const int shape = reached.wire_style >= 0 ? reached.wire_style : _prefs.wire_style;
					if (shape == 3 && through.size() == 2 && out.at.slide == in.at.slide)
					{
						// the widgets of the slide, relative to its centre as the waypoints
						const view::Camera cam = slide_camera(in.at.slide);
						const ImVec2 origin = cam.to_screen(_layout.centers[in.at.slide]);
						const float size = _layout.diameter * cam.scale();
						std::vector<route::Rect> rects;
						for (const auto& w : reached.widgets)
						{
							if (w->hidden)
								continue;
							ImVec2 corners[4];
							_layout.widget_corners(in.at.slide, *w, corners);
							route::Rect r{ FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX };
							for (const ImVec2& corner : corners)
							{
								const ImVec2 q = cam.to_screen(corner);
								const float x = std::round((q.x - origin.x) / size * 2000.0f) / 2000.0f, y = std::round((q.y - origin.y) / size * 2000.0f) / 2000.0f;
								r = { std::min(r.x0, x), std::min(r.y0, y), std::max(r.x1, x), std::max(r.y1, y) };
							}
							rects.push_back(r);
						}
						path.line = routed(rects, origin, size, out.screen, in.screen, out.right, in.right);
						path.segment.assign(path.line.size(), 0);
					}
					if (path.line.empty())
						trace(through, shape, out.right, in.right, path.line, path.segment);
					dl->AddPolyline(path.line.data(), (int)path.line.size(), shadow, ImDrawFlags_None, 4.0f * scale);
					// the selected wire glows: wide faint strokes, narrower and stronger towards the line
					if (_editing && _selected.same_widget(in.at) && _selected.slot == in.at.slot && _slide == in.at.slide && _widget == in.at.widget)
						for (const float width : { 14.0f, 10.0f, 7.0f })
							dl->AddPolyline(path.line.data(), (int)path.line.size(), faded(style.color, 0.13f), ImDrawFlags_None, width * scale);
					dl->AddPolyline(path.line.data(), (int)path.line.size(), color, ImDrawFlags_None, 2.0f * scale);
					if (running)
						flow(path.line.data(), (int)path.line.size(), scale, dots);
					// the waypoints are handles in the creation mode
					if (_editing)
						for (size_t i = 1; i + 1 < through.size(); i++)
							dl->AddRectFilled({ through[i].x - 4.0f, through[i].y - 4.0f }, { through[i].x + 4.0f, through[i].y + 4.0f }, color);
					if (reached.wire_labels >= 0 ? reached.wire_labels != 0 : _prefs.wire_labels)
					{
						const ImVec2 middle = path.line.size() > 2 ? path.line[path.line.size() / 2]
							: ImVec2((out.screen.x + in.screen.x) * 0.5f, (out.screen.y + in.screen.y) * 0.5f);
						const ImVec2 text = ImGui::CalcTextSize(in.name.c_str());
						const ImVec2 at(middle.x - text.x * 0.5f, middle.y - text.y - 5.0f);	// above the line and its handles
						dl->AddRectFilled({ at.x - 3.0f, at.y - 1.0f }, { at.x + text.x + 3.0f, at.y + text.y + 1.0f }, faded(IM_COL32(20, 24, 32, 220), opacity), 3.0f);
						dl->AddText(at, faded(IM_COL32(200, 220, 255, 255), opacity), in.name.c_str());
					}
					_paths.push_back(std::move(path));
				}
			}
		}
		if (_editing && _from && slide_shown(_from.slide)
			&& _from.widget < (int)_presentation.slides[_from.slide].widgets.size()
			&& _from.slot < output_count(*_presentation.slides[_from.slide].widgets[_from.widget]))
		{
			const auto& source = *_presentation.slides[_from.slide].widgets[_from.widget];
			bezier(dl, port_position(_from, true), ImGui::GetIO().MousePos, channel_color(channel_out(source, _from.slot), _prefs.light()), 2.0f, !source.mirror_ports, source.mirror_ports);
		}

		// In the overview keep the dots small and omit the labels; names are readable when the slide is larger.
		ImFont* font = ImGui::GetFont();
		const float px = ImGui::GetFontSize() * 0.85f;
		for (const Port& port : ports)
		{
			const ImVec2 p = port.screen;
			const auto& style = styles.at({ port.type, port.name });
			const float opacity = port_opacity[&port - ports.data()];
			if (opacity <= 0.0f || (port.name.empty() && (!_editing || port.size < 100.0f)))
				continue;
			const float radius = std::clamp(port.size / 55.0f, 2.0f, port_radius);
			const ImU32 fill = faded(port.name.empty() ? IM_COL32(28, 34, 48, 255) : style.color, opacity), edge = faded(IM_COL32(255, 255, 255, 220), opacity);
			if (port.type == model::PortType::Audio)
			{
				dl->AddRectFilled(ImVec2(p.x-radius,p.y-radius), ImVec2(p.x+radius,p.y+radius), fill);
				dl->AddRect(ImVec2(p.x-radius,p.y-radius), ImVec2(p.x+radius,p.y+radius), edge);
			}
			else if (port.type == model::PortType::Midi)
			{
				const ImVec2 points[] = { {p.x,p.y-radius}, {p.x+radius,p.y}, {p.x,p.y+radius}, {p.x-radius,p.y} };
				dl->AddConvexPolyFilled(points, 4, fill); dl->AddPolyline(points, 4, edge, ImDrawFlags_Closed, 1.0f);
			}
			else
			{
				dl->AddCircleFilled(p, radius, fill, 20);
				dl->AddCircle(p, radius, edge, 20, std::min(radius * 0.5f, 1.5f));
			}
			const auto& widget = *_presentation.slides[port.at.slide].widgets[port.at.widget];
			if (port.name.empty() || !_editing || port.size < 300.0f
				|| (!port.output && widget.type() != model::WidgetType::Script && outputs.count({ port.type, port.name })))
				continue;
			const ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.0f, port.name.c_str());
			const ImVec2 at(port.right ? p.x + radius + 4.0f : p.x - radius - 4.0f - size.x, p.y - size.y - radius * 0.5f);
			dl->AddRectFilled(ImVec2(at.x - 3.0f, at.y - 1.0f), ImVec2(at.x + size.x + 3.0f, at.y + size.y + 1.0f), faded(IM_COL32(20, 24, 32, 200), opacity), 3.0f);
			dl->AddText(font, px, at, faded(IM_COL32(200, 220, 255, 255), opacity), port.name.c_str());
		}
	}

	bool Wires::selected()
	{
		// the wire clicked, as long as the widget which it reaches stays selected alone
		if (_selected && (_selected.slide != _slide || _selected.widget != _widget || selection().size() != 1))
			_selected = {};
		return (bool)_selected;
	}

	std::string Wires::selected_channel()
	{
		if (!selected())
			return {};
		int slot = 0;
		for (const ChannelPort& port : channel_ports(_presentation))
			if (!port.output && port.slide == _slide && port.widget == _widget && slot++ == _selected.slot)
				return port.name;
		return {};
	}

	void Wires::draw_properties(model::Widget& widget)
	{
		if (!imgui_widgets::begin_form("##wire", label_column()))
			return;
		imgui_widgets::row(TR("PROP_WIRE_SHOWN"));
		// as the presentation, then the three modes
		static const char* const keys[] = { "WIRE_DEFAULT", "WIRE_ALWAYS", "WIRE_ACTIVITY", "WIRE_HIDDEN" };
		static const model::WireMode modes[] = { model::WireMode::Permanent, model::WireMode::Activity, model::WireMode::Hidden };
		const auto own = widget.wire_modes.find(_selected.slot);
		int choice = 0;
		for (int i = 0; own != widget.wire_modes.end() && i < 3; i++)
			if (modes[i] == own->second)
				choice = i + 1;
		if (imgui_widgets::combo("##wire_mode", 4, [](int i) { return TR(keys[i]); }, choice))
		{
			if (choice == 0)
				widget.wire_modes.erase(_selected.slot);
			else
				widget.wire_modes[_selected.slot] = modes[choice - 1];
			touch();
		}
		imgui_widgets::end_form();
	}
}
