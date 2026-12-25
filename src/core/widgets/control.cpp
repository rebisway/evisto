// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/control.h"
#include "core/widgets/initial.h"
#include "core/widgets/sound.h"
#include "common/json.h"
#include <algorithm>
#include <cmath>

namespace core
{
	namespace
	{
		// The first value within what the kind of control can show
		double bounded(const json::Value& w, const std::string& kind, double v)
		{
			const double min = w.num("min", 0.0), max = w.num("max", 100.0), step = w.num("step", 0.0);
			const double lo = std::min(min, max), hi = std::max(min, max);
			if (kind == "switch" || kind == "button" || kind == "stop" || kind == "lever")
				return v != 0.0 ? 1.0 : 0.0;
			if (kind == "selector" || kind == "radio")
				return std::clamp(std::round(v), 0.0, std::max((double)w.get("options").items.size(), 2.0) - 1.0);
			if (kind == "piano")
				return v < 0.5 ? 0.0 : std::clamp(std::round(v), lo, hi);
			if (step > 0.0)
				v = min + std::round((v - min) / step) * step;
			return std::clamp(v, lo, hi);
		}
	}

	// A control gives their first value to its channels; a mixer with an audio output also makes a sound node
	std::unique_ptr<Widget> create_control(const json::Value& w, const Source& source)
	{
		auto control = std::make_unique<InitialValues>();
		const std::string kind = w.str("kind", "switch"), channel = w.str("channel");
		if (channel.empty())
			return control;
		const double value = bounded(w, kind, w.num("value"));
		control->values.emplace_back(channel, value);
		if (kind == "mixer")
			for (const json::Value& strip : w.get("options").items)
				if (!strip.string.empty())
					control->values.emplace_back(strip.string, value);
		if (kind == "range" && !w.str("channel_y").empty())
			control->values.emplace_back(w.str("channel_y"), bounded(w, kind, w.num("high", 80.0)));
		if (kind == "joystick" && !w.str("channel_y").empty())
			control->values.emplace_back(w.str("channel_y"), (w.num("min", 0.0) + w.num("max", 100.0)) * 0.5);
		ChannelInfo info;
		if (kind == "switch" || kind == "button" || kind == "stop" || kind == "lever")
			info.type = ChannelInfo::Type::Switch;
		else
		{
			info.type = ChannelInfo::Type::Number;
			info.ranged = true;
			info.min = std::min(w.num("min", 0.0), w.num("max", 100.0));
			info.max = std::max(w.num("min", 0.0), w.num("max", 100.0));
			if (kind == "selector" || kind == "radio")
				info.min = 0.0, info.max = std::max((double)w.get("options").items.size(), 2.0) - 1.0;
			if (kind == "piano")
				info.min = 0.0;						// 0: no key
		}
		for (const auto& [name, first] : control->values)
			control->infos[name] = info;
		if (kind == "mixer" && source.devices && !w.str("audio_out").empty())
			return create_mixer(w, source, std::move(*control));
		return control;
	}
}
