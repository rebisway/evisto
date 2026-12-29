// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/runtime/core_simulation.h"
#include "app/runtime/channel_manager.h"
#include "devices/core_services.h"
#include "common/json.h"
#include "physics/world.h"
#include "physics/worlds.h"
#include "script/pyhost.h"
#include "script/python_runtime.h"
#include "script/pyscript.h"
#include "script/pyui_gpu.h"
#include "script/pyui_physics.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
#include <chrono>
#include <numbers>

namespace ui
{
	CoreSimulation::CoreSimulation(ChannelManager& channels, CoreDevices& devices) : _app(channels), _devices(devices), _worlds(std::make_unique<physics::Worlds>())
	{
		pyscript::set_worlds(_worlds.get());
		pyscript::share_gpu();
	}

	CoreSimulation::~CoreSimulation()
	{
		_thread.reset();							// its scripts release their worlds
		pyscript::set_worlds(nullptr);
		pyscript::set_gpu(nullptr);
	}

	void CoreSimulation::reset()
	{
		_thread.reset();
		_loaded.reset();
		_source.clear();
		_worlds->clear();
		_running.clear();
		_algorithms.reset();
		_algorithm_source.clear();
		_probes.clear();
	}

	// Reads the presentation again when a simulated widget changes; the others keep their place, empty
	void CoreSimulation::build(const model::Presentation& presentation, bool scripts)
	{
		json::Value slides = json::Value::array();
		std::vector<std::pair<const void*, std::string>> places;
		bool stepping = false;
		for (size_t s = 0; s < presentation.slides.size(); s++)
		{
			json::Value widgets = json::Value::array();
			const auto& list = presentation.slides[s].widgets;
			for (size_t w = 0; w < list.size(); w++)
			{
				const model::WidgetType type = list[w]->type();
				const bool mixer = type == model::WidgetType::Control && !static_cast<const model::ControlWidget&>(*list[w]).audio_out.empty()
					&& static_cast<const model::ControlWidget&>(*list[w]).kind == model::ControlWidget::Kind::Mixer;
				// a script which only draws is left to the view
				// only a top level step(io...): scripts which draw may have a step() of their own
				bool script = false;
				if (scripts && type == model::WidgetType::Script)
				{
					const std::string& code = static_cast<const model::ScriptWidget&>(*list[w]).code;
					script = code.rfind("def step(io", 0) == 0 || code.find("\ndef step(io") != std::string::npos;
				}
				stepping |= script;
				const bool simulated = script || mixer || type == model::WidgetType::Block || type == model::WidgetType::TruthTable || type == model::WidgetType::Gear || type == model::WidgetType::Physics
					|| type == model::WidgetType::Speaker || type == model::WidgetType::Audio || type == model::WidgetType::Connection;
				widgets.add(simulated ? list[w]->to_json() : json::Value::object());
				if (simulated)
					places.emplace_back(list[w].get(), "@" + std::to_string(s) + "." + std::to_string(w));
			}
			slides.add(json::Value::object().set("widgets", std::move(widgets)));
		}
		_probes = { places.begin(), places.end() };
		json::Value projects = json::Value::array();
		for (const auto& project : presentation.projects)
			projects.add(project.to_json());
		std::string source = json::dump(json::Value::object().set("slides", std::move(slides)).set("projects", std::move(projects)), false);
		if (source == _source)
			return;
		_source = std::move(source);
		auto loaded = std::make_unique<core::Loaded>();
		loaded->single_group = true;
		loaded->devices = &_devices;
		loaded->worlds = _worlds.get();
		loaded->folder = presentation.folder();
		if (stepping && !_runtime)
		{
			std::string error;
			if (pyhost::initialize(error))
				_runtime = std::make_unique<pyscript::CoreRuntime>(false);		// run by this thread
		}
		loaded->scripts = _runtime.get();
		_devices.silence();
		core::load(_source, *loaded);
		std::unique_ptr<core::Thread> thread;
		if (!loaded->groups.empty())
		{
			thread = std::make_unique<core::Thread>(*loaded->groups[0].sequence, _app.store());
			if (_thread)
				thread->adopt(*_thread);
		}
		_thread = std::move(thread);
		if (_thread && _profiling)
			_thread->profile(true);
		_loaded = std::move(loaded);
	}

	void CoreSimulation::run(const model::Presentation& presentation, int steps, double dt, double now, bool scripts)
	{
		const std::string before = _source;
		build(presentation, scripts);
		// made again: one tick at once, so that no sound is missing
		const bool forced = steps <= 0 && before != _source;
		if (forced)
			steps = 1;
		if (!_thread && _worlds->empty())
			_cost = 0.0;
		if ((!_thread && _worlds->empty()) || steps <= 0)
			return;
		const auto start = std::chrono::steady_clock::now();
		pyscript::freeze_hidden();
		_app.exchange();
		for (int i = steps - 1; i >= 0; i--)
		{
			if (_thread)
			{
				_thread->tick(now - i * dt);
				_app.store().apply();
			}
			// the widgets read the result at the next step; an edit does not move the bodies of a paused simulation
			if (!forced)
				_worlds->step(dt);
		}
		// smoothed: one slow step alone changes nothing
		_cost += 0.2 * (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / steps - _cost);
		_app.exchange();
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
			_running.push_back({ &program, std::make_unique<core::Thread>(*program.sequence, _app.store(), program.control) });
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

	void CoreSimulation::command(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control, const char* button)
	{
		Running* running = find(presentation, slide, control);
		if (!running)
			return;
		const std::string at = "@" + running->program->control.name + "/";
		std::vector<core::Write> commands{ { at + "speed", double(control.speed) } };
		const auto state = _app.store().snapshot()->get(at + "state");
		const std::string* s = std::get_if<std::string>(&state);
		// a new speed stops a running program
		if (!button && s && *s == "running")
			button = "run";
		if (button)
			commands.push_back({ at + button, true, core::Write::Operation::Emit });
		_app.exchange();
		for (core::Write& command : commands)
			command.author = "application";
		_app.store().post(std::move(commands));
		_app.store().apply();
		_app.exchange();
	}

	void CoreSimulation::run_programs(model::Presentation& presentation, double now)
	{
		const bool any = std::any_of(presentation.slides.begin(), presentation.slides.end(), [](const auto& slide) {
			return std::any_of(slide.widgets.begin(), slide.widgets.end(),
				[](const auto& w) { return w->type() == model::WidgetType::Algorithm; }); });
		if (!any && _running.empty())
			return;
		build_algorithms(presentation);
		if (_running.empty())
			return;
		_app.exchange();
		for (Running& running : _running)
		{
			// the last place is a controller when there is one, else the start node; inactive, it freezes the program
			const core::Place& control = running.program->places.back();
			if (!_app.active(*presentation.slides[control.slide].widgets[control.widget]))
				continue;
			running.thread->tick(now);
			_app.store().apply();
		}
		_app.exchange();

		const auto snapshot = _app.store().snapshot();
		for (auto& slide : presentation.slides)
			for (auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Algorithm)
					static_cast<model::AlgorithmWidget&>(*widget).highlighted = false;
		// the active steps of the grafcets
		for (auto& slide : presentation.slides)
			for (auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Algorithm)
					if (auto& step = static_cast<model::AlgorithmWidget&>(*widget); step.kind == model::AlgorithmWidget::Kind::GrafcetStep)
						step.highlighted = core::truth(snapshot->get(step.program + "." + step.name));
		for (const Running& running : _running)
		{
			const core::Place& start = running.program->places.front();
			const core::Value value = snapshot->get("@" + running.program->control.name + "/node");
			const std::string* node = std::get_if<std::string>(&value);
			if (!node || node->empty())
				continue;
			auto& slide = presentation.slides[start.slide];
			const std::string program = static_cast<const model::AlgorithmWidget&>(*slide.widgets[start.widget]).program;
			for (auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Algorithm)
				{
					auto& other = static_cast<model::AlgorithmWidget&>(*widget);
					if (other.program == program && other.kind != model::AlgorithmWidget::Kind::Controller && other.name == *node)
						other.highlighted = true;
				}
		}
	}

	CoreSimulation::Algorithm CoreSimulation::algorithm(const model::Presentation& presentation, int slide, const model::AlgorithmWidget& control)
	{
		Algorithm out;
		Running* running = find(presentation, slide, control);
		if (!running)
			return out;
		const std::string at = "@" + running->program->control.name + "/";
		const auto snapshot = _app.store().snapshot();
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

	double CoreSimulation::probe(const void* widget) const
	{
		const auto it = _probes.find(widget);
		return it == _probes.end() ? 0.0 : core::number_of(_app.store().snapshot()->get(it->second));
	}

	void CoreSimulation::record_step(const model::ScriptWidget& script)
	{
		pyscript::clear_steps(&script);
		if (_runtime)
			_runtime->record(script.code, [key = (const void*)&script](void* function, void* io) { return pyscript::record_call(key, function, io); });
	}

	void CoreSimulation::profile(bool on)
	{
		if (on != _profiling && _thread)
			_thread->profile(on);
		_profiling = on;
	}

	std::map<std::string, double> CoreSimulation::costs() const
	{
		std::map<std::string, double> list;
		if (_thread)
			for (const core::Thread::Cost& cost : _thread->costs())
				if (cost.calls)
					list[cost.author] += cost.total * 1000.0 / (double)cost.calls;
		return list;
	}

	double CoreSimulation::step_time(const std::string& code) const
	{
		return _runtime ? _runtime->time(code) : -1.0;
	}

	std::span<const Transform> CoreSimulation::bodies(const std::string& world, const std::string& body) const
	{
		const physics::World* found = _worlds->find(world);
		return found ? found->transforms(body) : std::span<const Transform>();
	}

	std::string CoreSimulation::physics_error(const model::PhysicsWidget& widget) const
	{
		const auto it = _probes.find(&widget);
		const core::Value value = it == _probes.end() ? core::Value() : _app.store().snapshot()->get(it->second);
		const std::string* text = std::get_if<std::string>(&value);
		return text ? *text : std::string();
	}

	double CoreSimulation::block_output(const model::BlockWidget& block) const { return probe(&block); }

	double CoreSimulation::gear_angle(const model::GearWidget& gear) const { return probe(&gear) * std::numbers::pi / 180.0; }
}
