// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Instruments: the channels they read and their properties. A channel is a name of the values the scripts write
// (ui.shared, ui.data) and the forms fill in; the same name in two widgets connects them.

#include "model/formula.h"
#include "app/app.h"
#include "view/renderer.h"
#include "app/runtime/channel_manager.h"
#include "core/widgets/initial.h"
#include "app/runtime/core_simulation.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "app/fields.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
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

	double App::block_output(const model::BlockWidget& b) { return _simulation->block_output(b); }

	bool App::pick_channel(std::string& channel) { return channel_picker(_channels->fields(), channel); }

	// The rows of the channel: the name, typed or picked among the names the scripts, the forms and the controls have
	// written, then what it holds now. `writes`: the channel of a control, which it fills itself
	void App::channel_tip(const std::string& channel, const Expected& expected)
	{
		if (model::Fields::constant(channel))
		{
			ImGui::SetItemTooltip("%s", TR("PROP_CHANNEL_CONSTANT_TIP"));
			return;
		}
		const char* kinds[] = { "VALUE_ANY", "VALUE_SWITCH", "VALUE_NUMBER", "VALUE_INDEX", "VALUE_NOTE" };
		std::string tip = TR(kinds[expected.kind]);
		if (!expected.unit.empty())
			tip = i18n::fmt(TR("VALUE_IN_UNIT"), tip.c_str(), expected.unit.c_str());
		if (expected.min != expected.max)
		{
			char low[32], high[32];
			std::snprintf(low, sizeof(low), "%g", expected.min);
			std::snprintf(high, sizeof(high), "%g", expected.max);
			tip = i18n::fmt(TR("VALUE_RANGE"), tip.c_str(), low, high);
		}
		if (!expected.quantity.empty())
		{
			// "Gain (dB)" reads "Gain in dB"
			std::string what = expected.quantity;
			if (const size_t open = what.find(" ("); open != std::string::npos && what.back() == ')')
				what = i18n::fmt(TR("VALUE_IN_UNIT"), what.substr(0, open).c_str(), what.substr(open + 2, what.size() - open - 3).c_str());
			tip = what + TR("VALUE_SEPARATOR") + tip;
		}
		ImGui::SetItemTooltip("%s", tip.c_str());
	}

	bool App::channel_rows(std::string& channel, bool writes, const char* label, Expected expected)
	{
		bool changed = false;
		ImGui::PushID(label);
		label_row(label);
		ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 2.2f);
		changed |= w::input("##channel", channel, TR("PROP_CHANNEL_HINT"));
		channel_tip(channel, expected);
		ImGui::SameLine();
		changed |= channel_picker(_channels->fields(), channel);
		double now = 0.0;
		const bool present = !channel.empty() && _channels->number(channel, now);
		w::row("");
		char figure[48];
		std::snprintf(figure, sizeof(figure), "%g", now);
		if (present)
			ImGui::TextDisabled("%s", i18n::fmt(TR(model::Fields::constant(channel) ? "PROP_CHANNEL_CONSTANT" : "PROP_CHANNEL_NOW"), figure).c_str());
		// every kind is read as a number: a text or a list there is worth a warning
		else if (expected.kind != Expected::Any && !channel.empty() && _channels->fields().value(channel))
			ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", TR("PROP_CHANNEL_NOT_NUMBER"));
		else
			ImGui::TextDisabled("%s", TR(channel.empty() ? (writes ? "PROP_CHANNEL_NEEDED" : "PROP_CHANNEL_EMPTY") : "PROP_CHANNEL_MISSING"));
		ImGui::PopID();
		return changed;
	}

}

namespace ui
{
	void App::start_controls()
	{
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				const bool form = widget->type() == model::WidgetType::Form;
				if (!form && widget->type() != model::WidgetType::Control)
					continue;
				if (!_channels->active(*widget))
					continue;
				for (const auto& [name, value] : core::initial_values(widget->to_json()))
				{
					if (name.empty() || _channels->fields().value(name))
						continue;
					if (const bool* b = std::get_if<bool>(&value))
						form_set(name, json::Value::of(*b), false);
					else if (const double* d = std::get_if<double>(&value))
						form_set(name, json::Value::of(*d), false);
					else if (const std::string* text = std::get_if<std::string>(&value))
						form_set(name, json::Value::of(*text), false);
				}
			}
	}

	void App::use_control(const model::ControlWidget& c, ImVec2 lo, ImVec2 hi, bool live)
	{
		using Kind = model::ControlWidget::Kind;
		if (c.channel.empty() && c.kind != Kind::Piano)
			return;
		ImGui::SetCursorScreenPos(lo);
		ImGui::InvisibleButton("##control", ImVec2(std::max(hi.x - lo.x, 1.0f), std::max(hi.y - lo.y, 1.0f)));
		if (!live)
			return;
		if (ImGui::IsItemHovered())
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		const double current = _renderer->control_value(c);
		double next = current;
		if (c.kind == Kind::Radio && !c.style.empty())
		{
			use_choice(c, lo, hi);
			return;
		}
		switch (c.kind)
		{
		case Kind::Switch:
		case Kind::Stop:
		case Kind::Lever:
			if (ImGui::IsItemActivated())
				next = current != 0.0 ? 0.0 : 1.0;
			break;
		case Kind::Range:
		{
			// the grip nearer to the click stays the one moved, and never passes the other
			double top = c.high;
			if (!c.channel_y.empty())
				_channels->number(c.channel_y, top);
			top = c.clamp(top);
			if (!ImGui::IsItemActive())
				return;
			const double v = view::Renderer::control_value_at(c, lo, hi, ImGui::GetIO().MousePos, current);
			if (ImGui::IsItemActivated())
				_mixer_strip[&c] = std::fabs(c.place(v) - c.place(top)) < std::fabs(c.place(v) - c.place(current)) || v > top;
			const bool upper = _mixer_strip[&c] != 0;
			const std::string& name = upper ? c.channel_y : c.channel;
			const double to = upper ? std::max(v, current) : std::min(v, top);
			if (!name.empty() && to != (upper ? top : current))
				form_set(name, json::Value::of(to), true);
			return;
		}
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
			{
				const int grabbed = view::Renderer::mixer_strip(c, lo, hi, ImGui::GetIO().MousePos);
				_mixer_strip[&c] = grabbed;
				_mixer_part[&c] = view::Renderer::mixer_part(c, lo, hi, grabbed, ImGui::GetIO().MousePos);
				// mute and solo change at the click
				if (const int part = _mixer_part[&c]; (part == 1 || part == 2) && !c.options[grabbed].empty())
				{
					const std::string button = c.options[grabbed] + (part == 1 ? "_mute" : "_solo");
					double set = 0.0;
					_channels->number(button, set);
					form_set(button, json::Value::of(set != 0.0 ? 0.0 : 1.0), true);
				}
			}
			if (!ImGui::IsItemActive())
				break;
			const int strip = _mixer_strip[&c], part = _mixer_part[&c];
			const std::string& name = strip < (int)c.options.size() ? c.options[strip] : c.channel;
			if (part == 3 && !name.empty())
			{
				const double pan = view::Renderer::mixer_pan_at(c, lo, hi, strip, ImGui::GetIO().MousePos);
				double before = 0.0;
				if (!_channels->number(name + "_pan", before) || before != pan)
					form_set(name + "_pan", json::Value::of(pan), true);
			}
			if (part != 0)
				return;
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
						|| (w->type() == model::WidgetType::Block && (static_cast<const model::BlockWidget&>(*w).output == name || static_cast<const model::BlockWidget&>(*w).output_not == name
							|| static_cast<const model::BlockWidget&>(*w).output_third == name))
						|| (w->type() == model::WidgetType::Gear && static_cast<const model::GearWidget&>(*w).output == name))
						used = true;
					else if (w->type() == model::WidgetType::Physics)
						for (const auto& port : static_cast<const model::PhysicsWidget&>(*w).outputs)
							used |= port.channel == name;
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
}
