// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/core_simulation.h"
#include "ui/channel_manager.h"
#include "ui/core_services.h"
#include "common/json.h"
#include <numbers>

namespace ui
{
	CoreSimulation::CoreSimulation(ChannelManager& channels, CoreDevices& devices) : _app(channels), _devices(devices) { reset(); }
	CoreSimulation::~CoreSimulation() = default;

	void CoreSimulation::reset()
	{
		_thread.reset();
		_loaded.reset();
		_source.clear();
		_running.clear();
		_algorithms.reset();
		_algorithm_source.clear();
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
		if (!json::parse(text, values))
			return;
		// the variables of an algorithm ("program/name") stay in the core
		std::erase_if(values.members, [](const auto& m) { return m.first.find('/') != std::string::npos; });
		if (!values.members.empty())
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
				const bool mixer = type == model::WidgetType::Control && !static_cast<const model::ControlWidget&>(*list[w]).audio_out.empty()
					&& static_cast<const model::ControlWidget&>(*list[w]).kind == model::ControlWidget::Kind::Mixer;
				const bool simulated = mixer || type == model::WidgetType::Block || type == model::WidgetType::TruthTable || type == model::WidgetType::Gear
					|| type == model::WidgetType::Speaker || type == model::WidgetType::Audio || type == model::WidgetType::Connection;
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
		loaded->devices = &_devices;
		_devices.silence();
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
		const std::string before = _source;
		build(presentation);
		// made again: one tick at once, so that no sound is missing
		if (steps <= 0 && before != _source)
			steps = 1;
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

	// The programs are made again when a node changes, but not its frame or its speed, which is a channel
	void CoreSimulation::build_algorithms(const model::Presentation& presentation)
	{
		json::Value slides = json::Value::array();
		for (const auto& slide : presentation.slides)
		{
			json::Value widgets = json::Value::array();
			for (const auto& widget : slide.widgets)
			{
				json::Value node = json::Value::object();
				if (widget->type() == model::WidgetType::Algorithm)
				{
					node = widget->to_json();
					std::erase_if(node.members, [](const auto& m) { return m.first == "frame" || m.first == "speed"; });
				}
				widgets.add(std::move(node));
			}
			slides.add(json::Value::object().set("widgets", std::move(widgets)));
		}
		std::string source = json::dump(json::Value::object().set("slides", std::move(slides)), false);
		if (source == _algorithm_source)
			return;
		_algorithm_source = std::move(source);
		_running.clear();
		_algorithms = std::make_unique<core::Loaded>();
		core::load(_algorithm_source, *_algorithms);
		for (const core::Program& program : _algorithms->programs)
			_running.push_back({ &program, std::make_unique<core::Thread>(*program.sequence, *_channels, program.control) });
	}

	CoreSimulation::Running* CoreSimulation::find(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control)
	{
		build_algorithms(presentation);
		const auto& widgets = presentation.slides[slide].widgets;
		for (size_t i = 0; i < widgets.size(); i++)
			if (widgets[i].get() == &control)
				for (Running& running : _running)
					for (const core::Place& place : running.program->places)
						if (place == core::Place{ slide, (int)i })
							return &running;
		return nullptr;
	}

	CoreSimulation::Algorithm CoreSimulation::advance(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control,
		bool reset, bool step, bool run, bool live, double now)
	{
		Algorithm out;
		Running* running = find(presentation, slide, control);
		if (!running)
			return out;
		const std::string at = "@" + running->program->control.name + "/";
		std::vector<core::Write> commands{ { at + "speed", double(control.speed) } };
		for (const auto& [pressed, name] : { std::pair{ reset, "reset" }, std::pair{ step, "step" }, std::pair{ run, "run" } })
			if (pressed)
				commands.push_back({ at + name, true, core::Write::Operation::Emit });
		if (live)
		{
			_mirror->sync();
			_channels->post(std::move(commands));
			_channels->apply();
			running->thread->tick(now);
			_channels->apply();
			_mirror->sync();
		}

		const auto snapshot = _channels->snapshot();
		auto text = [&](const std::string& name) {
			const core::Value value = snapshot->get(name);
			const std::string* s = std::get_if<std::string>(&value);
			return s ? *s : std::string();
		};
		out.found = true;
		out.state = text(at + "state");
		out.node = text(at + "node");
		out.error = text(at + "error");
		const std::string prefix = running->program->control.name + "/";
		for (const auto& [name, value] : snapshot->values)
		{
			if (!name.starts_with(prefix) || std::holds_alternative<std::monostate>(value))
				continue;
			const std::string local = name.substr(prefix.size());
			if (local.ends_with("[]"))
				out.lists.emplace_back(local.substr(0, local.size() - 2), text(name));
			else
				out.variables.emplace_back(local, core::number_of(value));
		}
		for (const core::Thread::Step& done : running->thread->history())
		{
			Algorithm::Step past{ done.node, {} };
			for (const auto& [name, value] : done.values)
				if (!name.ends_with("[]"))
					past.variables.emplace_back(name, core::number_of(value));
			out.history.push_back(std::move(past));
		}
		return out;
	}

	void CoreSimulation::stop(int slide, const model::AlgorithmWidget& control, const model::Presentation& presentation)
	{
		Running* running = find(presentation, slide, control);
		if (!running)
			return;
		const auto state = _channels->snapshot()->get("@" + running->program->control.name + "/state");
		if (const std::string* s = std::get_if<std::string>(&state); s && *s == "running")
		{
			_channels->post({ { "@" + running->program->control.name + "/run", true, core::Write::Operation::Emit } });
			_channels->apply();
			running->thread->tick(0.0);
			_channels->apply();
		}
	}

	double CoreSimulation::probe(const void* widget) const
	{
		const auto it = _probes.find(widget);
		return it == _probes.end() ? 0.0 : core::number_of(_channels->snapshot()->get(it->second));
	}

	double CoreSimulation::block_output(const model::BlockWidget& block) const { return probe(&block); }

	double CoreSimulation::gear_angle(const model::GearWidget& gear) const { return probe(&gear) * std::numbers::pi / 180.0; }
}
