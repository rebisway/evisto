// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/core_simulation.h"
#include "ui/channel_manager.h"
#include "common/json.h"
#include <numbers>

namespace ui
{
	CoreSimulation::CoreSimulation(ChannelManager& channels) : _app(channels) { reset(); }
	CoreSimulation::~CoreSimulation() = default;

	void CoreSimulation::reset()
	{
		_thread.reset();
		_loaded.reset();
		_source.clear();
		_probes.clear();
		_channels = std::make_unique<core::Channels>();
		_mirror = std::make_unique<core::Mirror>(*_channels, static_cast<core::Dictionaries&>(*this));
	}

	// The values of the application; the first values of the forms count while nothing else is written
	void CoreSimulation::read(std::string& data, std::string& shared)
	{
		const model::Fields& fields = _app.fields();
		json::Value values = fields.data();
		if (values.type != json::Value::Object)
			values = json::Value::object();
		for (const auto& [name, value] : fields.defaults().members)
			if (values.get(name.c_str()).type == json::Value::Null)
				values.set(name, value);
		data = json::dump(values, false);
		shared = json::dump(fields.shared(), false);
	}

	// What the blocks compute is never saved
	void CoreSimulation::write(const std::string& text, bool)
	{
		json::Value values;
		if (json::parse(text, values))
			_app.write(values, false);
	}

	// Reads the presentation again when a simulated widget changes; the others keep their place, empty
	void CoreSimulation::build(const model::Presentation& presentation)
	{
		json::Value slides = json::Value::array();
		std::vector<std::pair<const void*, std::string>> places;
		for (size_t s = 0; s < presentation.slides.size(); s++)
		{
			json::Value widgets = json::Value::array();
			const auto& list = presentation.slides[s].widgets;
			for (size_t w = 0; w < list.size(); w++)
			{
				const model::WidgetType type = list[w]->type();
				const bool simulated = type == model::WidgetType::Block || type == model::WidgetType::TruthTable || type == model::WidgetType::Gear;
				widgets.add(simulated ? list[w]->to_json() : json::Value::object());
				if (simulated)
					places.emplace_back(list[w].get(), "@" + std::to_string(s) + "." + std::to_string(w));
			}
			slides.add(json::Value::object().set("widgets", std::move(widgets)));
		}
		_probes = { places.begin(), places.end() };
		std::string source = json::dump(json::Value::object().set("slides", std::move(slides)), false);
		if (source == _source)
			return;
		_source = std::move(source);
		auto loaded = std::make_unique<core::Loaded>();
		loaded->single_group = true;
		core::load(_source, *loaded);
		std::unique_ptr<core::Thread> thread;
		if (!loaded->groups.empty())
		{
			thread = std::make_unique<core::Thread>(*loaded->groups[0].sequence, *_channels);
			if (_thread)
				thread->adopt(*_thread);
		}
		_thread = std::move(thread);
		_loaded = std::move(loaded);
	}

	void CoreSimulation::run(const model::Presentation& presentation, int steps, double dt, double now)
	{
		build(presentation);
		if (!_thread || steps <= 0)
			return;
		_mirror->sync();
		for (int i = steps - 1; i >= 0; i--)
		{
			_thread->tick(now - i * dt);
			_channels->apply();
		}
		_mirror->sync();
	}

	double CoreSimulation::probe(const void* widget) const
	{
		const auto it = _probes.find(widget);
		return it == _probes.end() ? 0.0 : core::number_of(_channels->snapshot()->get(it->second));
	}

	double CoreSimulation::block_output(const model::BlockWidget& block) const { return probe(&block); }

	double CoreSimulation::gear_angle(const model::GearWidget& gear) const { return probe(&gear) * std::numbers::pi / 180.0; }
}
