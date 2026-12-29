// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/registry.h"
#include "core/widgets/algorithm.h"
#include "core/widgets/grafcet.h"
#include "core/widgets/block.h"
#include "core/widgets/connection.h"
#include "core/widgets/sound.h"
#include "core/widgets/project.h"
#include "core/widgets/sequential.h"
#include "core/widgets/lab.h"
#include "core/widgets/view.h"
#include "core/widgets/control.h"
#include "core/widgets/form.h"
#include "core/widgets/gear.h"
#include "core/widgets/oscillator.h"
#include "core/widgets/physics.h"
#include "core/widgets/script.h"
#include "core/widgets/table.h"

namespace core
{
	std::unique_ptr<Widget> create(const json::Value& w, const json::Value& slide, Place place, Loaded& out)
	{
		// one line per kind: "type", or "block/kind"; no factory: see create_programs()
		using Factory = std::unique_ptr<Widget> (*)(const json::Value&, const Source&);
		static const std::map<std::string, Factory> registry = {
			{ "algorithm", nullptr },
			{ "audio", create_audio },
			{ "connection", create_connection },
			{ "media", create_view },
			{ "speaker", create_speaker },
			{ "camera", create_view },
			{ "clock", create_view },
			{ "code", create_view },
			{ "data", create_view },
			{ "drawing", create_view },
			{ "gantt", create_view },
			{ "generative", create_view },
			{ "image", create_view },
			{ "instrument", create_instrument },
			{ "kanban", create_view },
			{ "poll", create_view },
			{ "qr", create_view },
			{ "shape", create_view },
			{ "text", create_view },
			{ "block/saturation", create_signal },
			{ "block/dead_zone", create_signal },
			{ "block/ramp", create_signal },
			{ "block/derivative", create_signal },
			{ "block/average", create_signal },
			{ "block/extremum", create_signal },
			{ "block/edge", create_signal },
			{ "block/debounce", create_signal },
			{ "block/delay", create_signal },
			{ "block/rms", create_signal },
			{ "block/sample_hold", create_signal },
			{ "block/multiplexer", create_signal },
			{ "block/interpolation", create_signal },
			{ "block/window", create_signal },
			{ "block/noise", create_signal },
			{ "block/collect", create_signal },
			{ "block/array", create_signal },
			{ "block/convert", create_signal },
			{ "block/quality", create_signal },
			{ "block/compare", create_compare },
			{ "block/counter", create_counter },
			{ "block/formula", create_formula },
			{ "block/generator", create_generator },
			{ "block/integrator", create_integrator },
			{ "block/math", create_math },
			{ "block/pid", create_pid },
			{ "block/relay", create_relay },
			{ "block/smooth", create_smooth },
			{ "block/stopwatch", create_stopwatch },
			{ "block/timer", create_timer },
			{ "block/state_machine", create_arithmetic },
			{ "block/schedule", create_arithmetic },
			{ "block/midi_note", create_lab },
			{ "block/midi_player", create_lab },
			{ "block/midi_recorder", create_lab },
			{ "block/midi_clock", create_lab },
			{ "block/midi_quantize", create_lab },
			{ "block/midi_learn", create_lab },
			{ "block/crank", create_lab },
			{ "block/screw", create_lab },
			{ "block/cylinder", create_lab },
			{ "block/midi_monitor", create_lab },
			{ "block/midi_transpose", create_lab },
			{ "block/midi_filter", create_lab },
			{ "block/midi_scale", create_lab },
			{ "block/arpeggiator", create_lab },
			{ "block/drum_machine", create_lab },
			{ "block/circuit", create_lab },
			{ "block/motor", create_lab },
			{ "block/sensor", create_lab },
			{ "block/grafcet", create_lab },
			{ "block/cam", create_lab },
			{ "block/rack", create_lab },
			{ "block/belt", create_lab },
			{ "block/tristate", create_lab },
			{ "block/bus_resolve", create_lab },
			{ "block/totalizer", create_lab },
			{ "block/transfer", create_dynamics },
			{ "block/envelope", create_dynamics },
			{ "block/quartz", create_arithmetic },
			{ "block/preset_counter", create_arithmetic },
			{ "block/encoder", create_arithmetic },
			{ "block/decoder", create_arithmetic },
			{ "block/bus_merge", create_arithmetic },
			{ "block/bus_split", create_arithmetic },
			{ "block/adder", create_arithmetic },
			{ "block/comparator", create_arithmetic },
			{ "block/register", create_arithmetic },
			{ "block/ram", create_arithmetic },
			{ "block/rom", create_arithmetic },
			{ "block/alu", create_arithmetic },
			{ "block/binary_counter", create_sequential },
			{ "block/flip_flop", create_sequential },
			{ "block/shift_register", create_sequential },
			{ "block/logic", create_logic },
			{ "block/pendulum", create_oscillator },
			{ "block/spring", create_oscillator },
			{ "control", create_control },
			{ "form", create_form },
			{ "gear", create_gear },
			{ "physics", create_physics },
			{ "script", create_script },
			{ "truth_table", create_table } };
		const std::string type = w.str("type"), key = type == "block" ? type + "/" + w.str("kind") : type;
		const auto it = registry.find(key);
		if (it != registry.end() && !it->second)
			return nullptr;
		std::unique_ptr<Widget> widget = it == registry.end() ? nullptr : it->second(w, { slide, out.scripts, out.devices, place, out.folder, out.worlds });
		if (!widget)
		{
			// it keeps its place in the sequence, without behaviour
			++out.ignored[key];
			widget = std::make_unique<Widget>();
		}
		widget->probe = "@" + std::to_string(place.slide) + "." + std::to_string(place.widget);
		if (const std::string condition = w.str("enabled_if"); !condition.empty())
			widget->enabled = condition;
		return widget;
	}

	void create_programs(const json::Value& slide, int number, std::set<std::string>& names, Loaded& out)
	{
		add_algorithms(slide, number, names, out);
		add_grafcets(slide, number, names, out);
	}

	void create_shared(const json::Value& presentation, Loaded& out, Sequence& all)
	{
		add_projects(presentation, out, all);
	}
}
