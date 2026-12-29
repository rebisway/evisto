// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Console tests of the core; the exit code is the number of failed checks

#include "common/route.h"
#include "core/clock.h"
#include "core/dsp.h"
#include "core/synth.h"
#include "core/midi_file.h"
#include <filesystem>
#include "data/summary.h"
#include "core/widgets/devices.h"
#include "core/load.h"
#include "core/mirror.h"
#include "common/json.h"
#include "core/widgets/flow.h"
#include "core/widgets/gear.h"
#include "core/widgets/oscillator.h"
#include "core/widgets/script.h"
#include "core/thread.h"
#include "physics/world.h"
#include "physics/worlds.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

using namespace core;
using Op = Write::Operation;

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) ++failures, std::printf("%s(%d): %s\n", __FILE__, __LINE__, #condition); } while (false)

static double value(const Channels& channels, const std::string& name)
{
	return number_of(channels.snapshot()->get(name));
}

// Synchronous mode: one tick, then the writes are applied
static void run(Thread& thread, Channels& channels, double now = 0.0)
{
	thread.tick(now);
	channels.apply();
}

static void test_channels()
{
	Channels channels;
	const auto before = channels.snapshot();
	channels.post({ { "a", 2.0 }, { "a", 3.0, Op::Add }, { "pi", 0.0 }, { "lamp", {}, Op::Toggle } });
	CHECK(value(channels, "a") == 0.0);			// nothing before apply()
	channels.apply();
	CHECK(value(channels, "a") == 5.0);
	CHECK(value(channels, "lamp") == 1.0);
	CHECK(value(channels, "pi") > 3.14);		// constants cannot be written
	CHECK(before->values.empty());				// a snapshot never changes
}

static void test_loop_and_jump()
{
	Channels channels;
	Sequence s;
	s.add(Assign({ "count", 0.0 }));
	s.add(Assign({ "count", 1.0, Op::Add }), "again");
	s.add(Assign({ "last", {} }, "count"));
	s.add(WaitFor("go"), "hold");
	s.add(Jump("again", "!stop"));
	Thread thread(s, channels);
	run(thread, channels);
	CHECK(value(channels, "last") == 1.0);		// a thread reads its own writes
	CHECK(thread.position() == 3);
	channels.post({ { "go", true } });
	channels.apply();
	run(thread, channels);						// endless loop: stopped by the budget
	CHECK(thread.state() == Thread::State::Running);
	CHECK(value(channels, "last") > 2.0);
	channels.post({ { "stop", true } });
	channels.apply();
	run(thread, channels);
	CHECK(thread.state() == Thread::State::Done);
}

static void test_call_delay_enabled()
{
	Channels channels;
	Sequence s;
	s.add(Jump("sub", "", true));
	s.add(Delay(1.0));
	s.add(Assign({ "after", true }));
	Assign& hidden = s.add(Assign({ "skipped", true }));
	hidden.enabled = "off";
	s.add(End());
	s.add(Assign({ "called", true }), "sub");
	s.add(Return());
	Thread thread(s, channels);
	run(thread, channels, 10.0);
	CHECK(value(channels, "called") == 1.0 && value(channels, "after") == 0.0);
	run(thread, channels, 10.5);
	CHECK(value(channels, "after") == 0.0);
	run(thread, channels, 11.0);
	CHECK(value(channels, "after") == 1.0 && value(channels, "skipped") == 0.0);
	CHECK(thread.state() == Thread::State::Done);
}

static void test_bad_target()
{
	Channels channels;
	Sequence s;
	s.add(Jump("nowhere"));
	Thread thread(s, channels);
	run(thread, channels);
	CHECK(thread.state() == Thread::State::Failed);
}

// A group has its own channels, ports to the outer ones, and rest values while it is not enabled
static void test_groups()
{
	Channels channels;
	Sequence s;
	for (const char* name : { "left", "right" })
	{
		Group group;
		group.enabled = "power";
		group.ports = { { "order", std::string(name) + "_order" } };
		group.rest = { { "order", false } };
		group.content.add(Assign({ "local", 1.0, Op::Add }));
		group.content.add(Assign({ "order", true }));
		group.content.add(WaitFor("go"));
		group.content.add(Jump("after"));		// a target of the enclosing level
		s.add(std::move(group), name);
	}
	s.add(End(), "after");
	channels.post({ { "power", true } });
	channels.apply();
	Thread thread(s, channels);
	run(thread, channels);
	CHECK(value(channels, "left/local") == 1.0 && value(channels, "left_order") == 1.0);
	CHECK(value(channels, "local") == 0.0);
	channels.post({ { "power", false } });
	channels.apply();
	run(thread, channels);						// suspended: the output goes to its rest value
	CHECK(value(channels, "left_order") == 0.0 && thread.state() == Thread::State::Running);
	channels.post({ { "power", true }, { "left/go", true } });
	channels.apply();
	run(thread, channels);
	CHECK(thread.state() == Thread::State::Done);
	CHECK(value(channels, "right/local") == 0.0);	// jumped over
}

// A thread which fails leaves the outputs of its groups at rest
static void test_rest_on_failure()
{
	Channels channels;
	Sequence s;
	Group group;
	group.rest = { { "heater", false } };
	group.content.add(Assign({ "heater", true }));
	group.content.add(Jump("nowhere"));
	s.add(std::move(group));
	Thread thread(s, channels);
	run(thread, channels);
	CHECK(thread.state() == Thread::State::Failed && value(channels, "heater") == 0.0);
}

// The outputs of a group go to rest when its thread ends, is stopped or is destroyed
static void test_rest_at_end()
{
	Channels channels;
	Sequence s;
	Group group;
	group.rest = { { "heater", false } };
	group.content.add(Assign({ "heater", true }));
	s.add(std::move(group));
	s.add(WaitFor("go"));
	Thread ending(s, channels), stopped(s, channels);
	run(ending, channels);
	CHECK(value(channels, "heater") == 1.0);		// left normally: the run goes on
	channels.post({ { "go", true } });
	channels.apply();
	run(ending, channels);
	CHECK(ending.state() == Thread::State::Done && value(channels, "heater") == 0.0);
	channels.post({ { "go", false } });
	channels.apply();
	run(stopped, channels);
	stopped.stop();
	channels.apply();
	CHECK(value(channels, "heater") == 0.0);
	{
		Thread closed(s, channels);
		run(closed, channels);
		CHECK(value(channels, "heater") == 1.0);
	}
	channels.apply();
	CHECK(value(channels, "heater") == 0.0);
}

// The driven gear is computed after its driver in the same tick, even when declared first
static void test_gears()
{
	Channels channels;
	Gear driven, driver;
	driven.mesh = "first";
	driven.output = "second";
	driver.speed = { "", 10.0 };				// 60 degrees per second
	driver.output = "first";
	Group group;
	group.enabled = "power";
	group.rest = { { "first", 0.0 } };
	group.content.add(driven);
	group.content.add(driver);
	Sequence s;
	s.add(std::move(group));
	channels.post({ { "power", true } });
	channels.apply();
	Thread thread(s, channels);
	run(thread, channels, 1.0);
	run(thread, channels, 1.1);
	CHECK(std::abs(value(channels, "first") - 6.0) < 1e-6);
	// pi - pi / 20 - 6 degrees
	CHECK(std::abs(value(channels, "second") - 165.0) < 1e-6);
	channels.post({ { "power", false } });
	channels.apply();
	run(thread, channels, 1.2);
	CHECK(value(channels, "first") == 0.0 && thread.state() == Thread::State::Running);
}

// A pendulum is a continuous widget like any other
static void test_pendulum()
{
	Channels channels;
	Oscillator pendulum;
	pendulum.first = { "", 1.0 };				// one metre
	pendulum.amplitude = 10.0;
	pendulum.output = "angle";
	Sequence s;
	s.add(pendulum);
	Thread thread(s, channels);
	for (int i = 0; i <= 60; i++)				// one second: about half a period
		run(thread, channels, i / 60.0);
	CHECK(value(channels, "angle") < -9.0 && value(channels, "angle") > -10.5);
	CHECK(thread.state() == Thread::State::Running);
}

// Forms and controls give their channels a first value, and leave what the user wrote
static void test_first_values()
{
	const char* text = R"({ "slides": [ { "widgets": [
		{ "type": "control", "kind": "slider", "channel": "level", "value": 140 },
		{ "type": "form", "fields": [ { "kind": "choice", "name": "city", "options": [ "Paris", "Lyon" ] },
			{ "kind": "check", "name": "news", "value": 1 } ] } ] } ] })";
	Loaded loaded;
	CHECK(load(text, loaded) && loaded.groups.size() == 1 && loaded.ignored.empty());
	if (loaded.groups.size() != 1)
		return;
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	channels.post({ { "news", false } });		// written by the user before the first tick is applied
	run(thread, channels);
	CHECK(value(channels, "level") == 100.0 && value(channels, "news") == 0.0);
	CHECK(channels.snapshot()->get("city") == Value(std::string("Paris")));
	channels.post({ { "level", 30.0 } });
	channels.apply();
	run(thread, channels);
	CHECK(value(channels, "level") == 30.0);
}

// Stands for Python: the code names one input and one output, the step doubles the input
struct Doubler : ScriptRuntime
{
	void channels(const std::string&, std::vector<std::string>& inputs, std::vector<std::string>& outputs) override
	{
		inputs = { "level" }, outputs = { "twice" };
	}
	bool step(const std::string& code, const std::string&, std::any&, Context& context, double) override
	{
		context.write({ "twice", 2.0 * number_of(context.read("level")) });
		return code != "broken";
	}
};

// A script is computed after the widget it reads; without a runtime it does not run
static void test_scripts()
{
	const char* text = R"({ "slides": [ { "widgets": [ { "type": "script", "code": "x" },
		{ "type": "control", "kind": "slider", "channel": "level", "value": 21 } ] } ] })";
	Doubler doubler;
	Loaded loaded, refused;
	loaded.scripts = &doubler;
	CHECK(load(text, loaded) && loaded.groups.size() == 1);
	CHECK(load(text, refused) && refused.ignored["script"] == 1);
	if (loaded.groups.size() != 1)
		return;
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	run(thread, channels);
	CHECK(value(channels, "twice") == 42.0);
}

// Two flip-flops which read each other swap on their common clock; blocks and views load without being ignored
static void test_blocks()
{
	const char* text = R"({ "projects": [ { "id": 1, "channel_prefix": "site" } ], "slides": [ { "widgets": [
		{ "type": "block", "kind": "flip_flop", "op": 1, "inputs": [ "q2", "clock", 0 ], "output": "q1", "initial_q": true },
		{ "type": "block", "kind": "flip_flop", "op": 1, "inputs": [ "q1", "clock", 0 ], "output": "q2" },
		{ "type": "block", "kind": "math", "op": 2, "inputs": [ "level", 3 ], "output": "triple" },
		{ "type": "block", "kind": "formula", "formula": "a + 1", "inputs": [ "triple" ], "output": "next" },
		{ "type": "block", "kind": "counter", "inputs": [ "clock", 0 ], "output": "rises" },
		{ "type": "text" }, { "type": "gantt" } ] } ] })";
	Loaded loaded;
	CHECK(load(text, loaded) && loaded.groups.size() == 2 && loaded.ignored.empty());
	if (loaded.groups.size() != 2)
		return;
	Channels channels;
	channels.post({ { "level", 4.0 }, { "clock", 0.0 } });
	channels.apply();
	Thread project(*loaded.groups[0].sequence, channels), slide(*loaded.groups[1].sequence, channels);
	run(project, channels);
	run(slide, channels);
	CHECK(value(channels, "site_progress") == 0.0 && value(channels, "triple") == 12.0 && value(channels, "next") == 13.0);
	CHECK(value(channels, "q1") == 1.0 && value(channels, "q2") == 0.0);
	channels.post({ { "clock", 1.0 } });
	channels.apply();
	run(slide, channels, 0.1);
	CHECK(value(channels, "q1") == 0.0 && value(channels, "q2") == 1.0 && value(channels, "rises") == 1.0);
}

// A function, a For loop and a list
static void test_algorithm_nodes()
{
	const char* text = R"J({ "slides": [ { "widgets": [
		{ "type": "algorithm", "kind": 0, "name": "start", "next": "list" },
		{ "type": "algorithm", "kind": 16, "name": "list", "variable": "l", "next": "for" },
		{ "type": "algorithm", "kind": 12, "name": "for", "variable": "i", "left": "1", "right": "4", "next": "call", "otherwise": "size" },
		{ "type": "algorithm", "kind": 8, "name": "call", "otherwise": "square", "parameter": "x", "argument": "i", "result_variable": "y", "next": "append" },
		{ "type": "algorithm", "kind": 17, "name": "append", "variable": "l", "left": "y", "next": "end_for" },
		{ "type": "algorithm", "kind": 5, "name": "end_for", "next": "for" },
		{ "type": "algorithm", "kind": 2, "name": "size", "variable": "n", "left": "len(l)", "output": "count", "next": "last" },
		{ "type": "algorithm", "kind": 2, "name": "last", "variable": "n", "left": "l[3]", "output": "last", "next": "end" },
		{ "type": "algorithm", "kind": 1, "name": "end" },
		{ "type": "algorithm", "kind": 7, "name": "square", "next": "return" },
		{ "type": "algorithm", "kind": 9, "name": "return", "return_value": "x * x" } ] } ] })J";
	Loaded loaded;
	CHECK(load(text, loaded) && loaded.programs.size() == 1 && loaded.ignored.empty());
	if (loaded.programs.size() != 1)
		return;
	Channels channels;
	Thread thread(*loaded.programs[0].sequence, channels);
	run(thread, channels);
	CHECK(thread.state() == Thread::State::Done);
	CHECK(value(channels, "count") == 4.0 && value(channels, "last") == 16.0);
}

// The input and output boxes of a flowchart
static void test_flowchart()
{
	const char* text = R"J({ "slides": [ { "widgets": [
		{ "type": "algorithm", "kind": 0, "name": "start", "next": "read" },
		{ "type": "algorithm", "kind": 19, "name": "read", "variable": "n", "left": "5", "next": "print" },
		{ "type": "algorithm", "kind": 20, "name": "print", "left": "n * 3", "output": "total", "next": "end" },
		{ "type": "algorithm", "kind": 1, "name": "end" } ] } ] })J";
	Loaded loaded;
	CHECK(load(text, loaded) && loaded.programs.size() == 1);
	if (loaded.programs.size() != 1)
		return;
	Channels channels;
	Thread thread(*loaded.programs[0].sequence, channels);
	run(thread, channels);
	CHECK(thread.state() == Thread::State::Done);
	CHECK(value(channels, "total") == 15.0);
}

// The reference run of the application, replayed on the core: every channel of its expected values is compared. The gears
// are left out, their angle depends on the time of the run.
// Two branches opened and closed by their transitions, an action and a delay
static void test_grafcet()
{
	const char* text = R"J({ "slides": [ { "widgets": [
		{ "type": "algorithm", "kind": 21, "program": "g", "name": "s0", "operation": 1, "next": "t0" },
		{ "type": "algorithm", "kind": 22, "program": "g", "name": "t0", "left": "start && !stop", "next": "s1, s2" },
		{ "type": "algorithm", "kind": 21, "program": "g", "name": "s1", "next": "t1, a" },
		{ "type": "algorithm", "kind": 21, "program": "g", "name": "s2", "next": "t1" },
		{ "type": "algorithm", "kind": 23, "program": "g", "name": "a", "output": "motor" },
		{ "type": "algorithm", "kind": 22, "program": "g", "name": "t1", "left": "1", "next": "s0" } ] } ] })J";
	Loaded loaded;
	CHECK(load(text, loaded) && loaded.programs.size() == 1);
	if (loaded.programs.size() != 1)
		return;
	Channels channels;
	Thread thread(*loaded.programs[0].sequence, channels);
	auto tick = [&](double now) { thread.tick(now); channels.apply(); };
	tick(0.0), tick(0.1);
	CHECK(value(channels, "g.s0") == 1.0 && value(channels, "motor") == 0.0);
	channels.post({ { "start", 1.0 } });
	channels.apply();
	tick(0.2);
	CHECK(value(channels, "g.s1") == 1.0 && value(channels, "g.s2") == 1.0 && value(channels, "motor") == 1.0);
	tick(0.3);
	CHECK(value(channels, "g.s0") == 1.0 && value(channels, "g.s1") == 0.0 && value(channels, "motor") == 0.0);
}

static void test_reference()
{
	const auto read = [](const char* name) {
		std::ifstream file(std::string(EVISTO_TESTS_DIR "/channels/") + name, std::ios::binary);
		std::stringstream text;
		text << file.rdbuf();
		return text.str();
	};
	std::map<std::string, std::map<std::string, double>> expected;
	std::istringstream values(read("expected.txt"));
	std::string line, section;
	while (std::getline(values, line))
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.starts_with("["))
			section = line.substr(1, line.size() - 2);
		else if (const size_t equal = line.find('='); equal != std::string::npos)
			expected[section][line.substr(0, equal)] = std::atof(line.c_str() + equal + 1);
	}

	Loaded loaded;
	CHECK(load(read("presentation/presentation.json"), loaded));
	Channels channels;
	std::vector<std::unique_ptr<Thread>> threads;
	for (const Program& group : loaded.groups)
		threads.push_back(std::make_unique<Thread>(*group.sequence, channels));
	double now = 0.0;
	int compared = 0;
	std::istringstream script(read("run.txt"));
	while (std::getline(script, line))
	{
		std::istringstream words(line);
		std::string command, first, second;
		words >> command >> first >> second;
		if (command == "set")
			channels.post({ { first, std::atof(second.c_str()) } });
		else if (command == "wait")
			for (int i = std::atoi(first.c_str()); i > 0; i--)
			{
				channels.apply();
				for (auto& thread : threads)
					run(*thread, channels, now);
				now += 1.0 / 60.0;
			}
		else if (command == "algorithm" && line.find(" run") != std::string::npos)
			threads.push_back(std::make_unique<Thread>(*loaded.programs.at(0).sequence, channels));
		else if (command == "channels")
			for (const auto& [name, wanted] : expected[second])
			{
				if (name == "g1" || name == "g2" || name == "g3")
					continue;
				++compared;
				if (std::abs(value(channels, name.c_str()) - wanted) > 1e-4)
					std::printf("[%s] %s: %g instead of %g\n", second.c_str(), name.c_str(), value(channels, name.c_str()), wanted), ++failures;
			}
	}
	CHECK(compared > 200);
}

// Every subscriber receives every event once, in order, with the values written before it
static void test_events()
{
	Channels channels;
	Sequence s;
	s.add(WaitEvent("order", "got"), "again");
	s.add(Assign({ "sum", {} , Op::Add }, "got"));
	s.add(Assign({ "seen", {} }, "level"));
	s.add(Jump("again"));
	Thread first(s, channels), second(s, channels);
	channels.post({ { "level", 7.0 }, { "order", 1.0, Op::Emit }, { "order", 2.0, Op::Emit } });
	channels.apply();
	CHECK(channels.snapshot()->values.count("order") == 0);
	run(first, channels);
	CHECK(value(channels, "sum") == 3.0 && value(channels, "seen") == 7.0);
	run(second, channels);
	CHECK(value(channels, "sum") == 6.0);
	run(first, channels);						// nothing left
	CHECK(value(channels, "sum") == 6.0);
}

// A thread emits, another one in a group receives through a port
static void test_emit_to_group()
{
	Channels channels;
	Sequence sender, receiver;
	sender.add(Assign({ "bell", true, Op::Emit }));
	Group group;
	group.ports = { { "ring", "bell" } };
	group.content.add(WaitEvent("ring"));
	group.content.add(Assign({ "heard", true }));
	receiver.add(std::move(group), "door");
	Thread a(sender, channels), b(receiver, channels);
	run(a, channels);
	run(b, channels);
	CHECK(value(channels, "door/heard") == 1.0 && b.state() == Thread::State::Done);
}

// The algorithm of the reference presentation gives the same results as in the application
static void test_load()
{
	std::ifstream file(EVISTO_TESTS_DIR "/channels/presentation/presentation.json", std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();
	Loaded loaded;
	CHECK(load(text.str(), loaded));
	CHECK(loaded.programs.size() == 1 && loaded.groups.size() == 3 && loaded.ignored.empty());
	if (loaded.programs.size() != 1)
		return;
	Channels channels;
	channels.post({ { "limit", 10.0 } });
	channels.apply();
	Thread thread(*loaded.programs[0].sequence, channels);
	run(thread, channels);
	CHECK(thread.state() == Thread::State::Done);
	CHECK(value(channels, "total") == 55.0 && value(channels, "index") == 11.0);
	CHECK(value(channels, "sum/sum") == 55.0);
	// the values of the application for a = 1, b = 0
	channels.post({ { "a", 1.0 }, { "b", 0.0 } });
	channels.apply();
	for (const Program& group : loaded.groups)
	{
		Thread continuous(*group.sequence, channels);
		run(continuous, channels);
		CHECK(continuous.state() == Thread::State::Running);
		channels.apply();
	}
	CHECK(value(channels, "logic0") == 0.0 && value(channels, "logic1") == 1.0 && value(channels, "logic3") == 0.0);
	CHECK(value(channels, "tt0") == 0.0 && value(channels, "tt4") == 1.0 && value(channels, "tt6") == 0.0);
	CHECK(value(channels, "g1") == 0.0 && std::abs(value(channels, "g2") - 174.0) < 1e-6 && std::abs(value(channels, "g3") - 90.0) < 1e-6);
}

// Two system threads add to one channel while the owner applies: nothing is lost
static void test_concurrent_writers()
{
	Channels channels;
	Sequence s;
	s.add(Assign({ "mine", 1.0, Op::Add }), "again");
	s.add(Assign({ "total", 1.0, Op::Add }));
	s.add(Assign({ "done", true }, ""));
	s.add(End());
	Thread first(s, channels), second(s, channels);
	{
		Runner a(first, 0.001), b(second, 0.001);
		const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
		while (value(channels, "total") < 2.0 && std::chrono::steady_clock::now() < limit)
			channels.apply();
	}
	CHECK(value(channels, "total") == 2.0);
	CHECK(value(channels, "mine") == 2.0);
}

// Equipment which keeps what the widgets ask for
struct Bench : Devices
{
	std::map<core::Place, media::audio::Node> nodes;
	std::vector<core::Exchange> sent;
	int closed = 0;
	void sound(core::Place place, const media::audio::Node* node) override
	{
		if (node)
			nodes[place] = *node;
		else
			nodes.erase(place);
	}
	std::vector<core::Exchange> exchange(core::Place, const std::vector<core::Exchange>& values) override
	{
		sent = values;
		return { { 0, 21.5 } };
	}
	void close(core::Place) override { ++closed; }
};

static void test_devices()
{
	Bench bench;
	core::Loaded loaded;
	loaded.devices = &bench;
	CHECK(core::load(R"J({"slides":[{"widgets":[
		{"type":"speaker","source":"tone","gate":"run","pitch":"hz","volume":50},
		{"type":"audio","kind":4,"audio_in":"a","audio_out":"b","mix":80,"enabled_if":"fx"},
		{"type":"control","kind":"mixer","channel":"main","value":100,"options":["s1"],"audio_inputs":["b"],"audio_out":"m"},
		{"type":"connection","rows":[{"channel":"temp"},{"channel":"hz","direction":"send"}]}]}]})J", loaded));
	CHECK(loaded.ignored.empty() && loaded.groups.size() == 1);
	core::Channels channels;
	channels.post({ { "run", 1.0 }, { "hz", 220.0 }, { "fx", 1.0 } });
	channels.apply();
	core::Thread thread(*loaded.groups[0].sequence, channels);
	for (int i = 0; i < 3; i++)
		thread.tick(i * 0.02), channels.apply();
	CHECK((bench.nodes[Place{ 0, 0 }].gate && bench.nodes[Place{ 0, 0 }].frequency == 220.0f));
	CHECK((bench.nodes[Place{ 0, 1 }].wet == 0.8f));
	CHECK((bench.nodes[Place{ 0, 2 }].gain == 1.0f && bench.nodes[Place{ 0, 2 }].inputs.size() == 1));
	CHECK(number_of(channels.snapshot()->get("temp")) == 21.5);
	CHECK(bench.sent.size() == 1 && bench.sent[0].row == 1);
	channels.post({ { "fx", 0.0 } });
	channels.apply();
	thread.tick(0.1);
	CHECK((bench.nodes[Place{ 0, 1 }].wet == 0.0f));
}

// Commands, breakpoints and pace of an algorithm, and what the view reads
static void test_control()
{
	const char* text = R"J({ "slides": [ { "widgets": [
		{ "type": "algorithm", "kind": 0, "name": "start", "next": "a" },
		{ "type": "algorithm", "kind": 2, "name": "a", "variable": "n", "left": "1", "next": "b" },
		{ "type": "algorithm", "kind": 2, "name": "b", "variable": "n", "left": "2", "next": "end", "breakpoint": true },
		{ "type": "algorithm", "kind": 1, "name": "end" },
		{ "type": "algorithm", "kind": 6, "name": "panel" },
		{ "type": "block", "kind": "math", "inputs": [ { "constant": 3 } ] } ] } ] })J";
	Loaded loaded;
	CHECK(load(text, loaded) && loaded.programs.size() == 1 && loaded.groups.size() == 1);
	if (loaded.programs.size() != 1 || loaded.groups.size() != 1)
		return;
	CHECK(loaded.programs[0].places.size() == 2);
	Channels channels;
	Thread thread(*loaded.programs[0].sequence, channels, loaded.programs[0].control);
	double now = 0.0;
	const auto send = [&](const char* name) { channels.post({ { name, true, Op::Emit } }); channels.apply(); };
	const auto tick = [&] { run(thread, channels, now += 1.0); };
	const auto shown = [&](const char* name) { const Value v = channels.snapshot()->get(name); return std::holds_alternative<std::string>(v) ? std::get<std::string>(v) : std::string(); };
	tick();
	CHECK(shown("@main/state") == "idle" && value(channels, "main/n") == 0.0);
	send("@main/step");
	tick();
	CHECK(shown("@main/state") == "paused" && shown("@main/node") == "a");
	send("@main/run");
	tick();
	tick();
	CHECK(shown("@main/state") == "paused" && shown("@main/node") == "b" && value(channels, "main/n") == 1.0);
	send("@main/run");
	tick();
	tick();
	CHECK(shown("@main/state") == "done" && value(channels, "main/n") == 2.0 && thread.alive());
	send("@main/reset");
	tick();
	CHECK(shown("@main/state") == "paused" && shown("@main/node") == "start");
	CHECK(std::holds_alternative<std::monostate>(channels.snapshot()->get("main/n")));
	Thread blocks(*loaded.groups[0].sequence, channels);
	run(blocks, channels);
	CHECK(!std::holds_alternative<std::monostate>(channels.snapshot()->get("@0.5")));
}

// Dictionaries of scripts, as the application holds them
struct Ledger : Dictionaries
{
	json::Value data, shared;
	int writes = 0;
	void read(std::string& d, std::string& s) override { d = json::dump(data, false), s = json::dump(shared, false); }
	void write(const std::string& text, bool saved) override
	{
		json::Value values;
		json::parse(text, values);
		json::Value& target = saved ? data : shared;
		for (const auto& [name, value] : values.members)
		{
			std::erase_if(target.members, [&](const auto& m) { return m.first == name; });
			target.set(name, value);
		}
		++writes;
	}
};

static void test_mirror()
{
	Ledger ledger;
	json::parse(R"J({"age":"12","scores":[4,5]})J", ledger.data);
	json::parse(R"J({})J", ledger.shared);
	Channels channels;
	Mirror mirror(channels, ledger, { "name" });
	mirror.sync();
	CHECK(value(channels, "age") == 12.0 && value(channels, "scores.1") == 5.0 && ledger.writes == 0);
	channels.post({ { "total", 1.0 / 3.0 }, { "name", std::string("Ada") }, { "@t/state", true } });
	mirror.sync();
	CHECK(ledger.shared.num("total") > 0.33 && ledger.data.str("name") == "Ada" && ledger.shared.members.size() == 1);
	const int written = ledger.writes;
	mirror.sync();
	CHECK(ledger.writes == written && value(channels, "total") == 1.0 / 3.0);
	ledger.shared = json::Value::object().set("total", 7.0);
	channels.post({ { "total", 2.0 } });
	mirror.sync();
	CHECK(value(channels, "total") == 7.0);		// the script wins
	channels.post({ { "sum/i", 3.0 } });
	mirror.sync();
	mirror.sync();
	CHECK(value(channels, "sum/i") == 3.0 && ledger.shared.get("sum/i").type == json::Value::Null);
	mirror.put(R"J({"volume":3,"scores":[9]})J");
	CHECK(value(channels, "volume") == 3.0 && value(channels, "scores.0") == 9.0);

	// a vector goes to the scripts as a list and comes back as a vector, without channels for its items
	channels.post({ { "wave", std::vector<double>{ 1.0, 2.0 } } });
	mirror.sync();
	mirror.sync();
	CHECK(ledger.shared.get("wave").items.size() == 2 && std::holds_alternative<std::vector<double>>(channels.snapshot()->get("wave")));
	CHECK(std::holds_alternative<std::monostate>(channels.snapshot()->get("wave.0")));
	channels.post({ { "wave", std::vector<double>{ 3.0 } } });
	mirror.sync();
	CHECK(ledger.shared.get("wave").items.size() == 1);

	Sequence sequence;
	Thread thread(sequence, channels);
	struct Probe : Widget
	{
		mutable bool held = false;
		Flow run(Context& c) const override { held = c.holds("total >= 6") && c.holds("name == Ada") && !c.holds("total < 2"); return {}; }
	};
	Sequence conditions;
	const Probe& probe = conditions.add(Probe());
	Thread checker(conditions, channels);
	::run(checker, channels);
	CHECK(probe.held);
}

// Who wrote a channel, the changes kept and the writers which fight for it
void test_journal()
{
	Channels channels;
	Trace trace;
	CHECK(!channels.trace("x", trace));
	channels.post({ { "x", 1.0, Write::Operation::Set, "1/1" } });
	channels.apply();
	channels.post({ { "x", 1.0, Write::Operation::Set, "1/1" } });
	channels.apply();
	CHECK(channels.journal().size() == 1);		// the same value again is not a change
	channels.post({ { "x", 2.0, Write::Operation::Set, "1/1" }, { "x", 3.0, Write::Operation::Set, "1/2" } });
	channels.apply();
	CHECK(channels.trace("x", trace) && trace.author == "1/2" && trace.other == "1/1" && trace.conflicts == 1 && trace.writes == 4);
	for (int i = 0; i < 1100; i++)
		channels.post({ { "y", (double)i } });
	channels.apply();
	CHECK(channels.journal().size() == Channels::journal_size && channels.journal().back().value == Value(1099.0));
}

// Several sources of a channel, combined by its rule
static void test_arbitration()
{
	Channels channels;
	channels.set_rules({ { "x", "sum" } });
	channels.post({ { "x", 2.0, Write::Operation::Set, "1/1" }, { "x", 5.0, Write::Operation::Set, "1/2" }, { "x", 1.0, Write::Operation::Add, "1/1" } });
	channels.apply();
	CHECK(value(channels, "x") == 8.0 && channels.sources("x").size() == 2);
	channels.set_rules({ { "x", "min" } });
	channels.apply();
	CHECK(value(channels, "x") == 3.0);			// without a new write
	channels.set_rules({ { "x", "priority:1/2,1/1" } });
	channels.post({ { "x", 9.0, Write::Operation::Set, "1/1" } });
	channels.apply();
	CHECK(value(channels, "x") == 5.0);
	channels.post({ { "x", {}, Write::Operation::Set, "1/2" } });		// a source which leaves
	channels.apply();
	CHECK(value(channels, "x") == 9.0);
	channels.post({ { "x", 4.0, Write::Operation::Set, reset_author } });
	channels.apply();
	CHECK(value(channels, "x") == 4.0 && channels.sources("x").empty());
}

// A channel which changes less often than it is written
static void test_limits()
{
	Channels channels;
	channels.set_limits({ { "x", { 0.0, 1.0 } } });
	channels.post({ { "x", 10.0 } });
	channels.apply();
	channels.post({ { "x", 0.4, Write::Operation::Add } });
	channels.apply();
	CHECK(value(channels, "x") == 10.0);		// under the threshold
	channels.post({ { "x", 0.6, Write::Operation::Add } });
	channels.apply();
	CHECK(value(channels, "x") == 11.0);		// the small steps add up
	channels.set_limits({ { "x", { 0.001, 0.0 } } });
	channels.post({ { "x", 20.0 } });
	channels.apply();
	CHECK(value(channels, "x") == 11.0);		// too soon
	channels.set_limits({});
	channels.apply();
	CHECK(value(channels, "x") == 20.0);		// what waited is published
}

// Adder, comparator, ALU and memories on words
static void test_arithmetic()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "adder", "inputs": [200, 100, 0], "output": "s", "output_not": "co" },
		{ "type": "block", "kind": "comparator", "inputs": [-2, 1], "output": "gt", "output_not": "eq", "output_third": "lt" },
		{ "type": "block", "kind": "alu", "bits": 4, "inputs": [3, 5, 1], "output": "q", "output_not": "borrow" },
		{ "type": "block", "kind": "rom", "data": "7, 0x0C", "inputs": [1], "output": "rom" },
		{ "type": "block", "kind": "ram", "inputs": ["adr", "d", "we"], "output": "ram" },
		{ "type": "block", "kind": "register", "inputs": ["d", "we", 0], "output": "reg" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	channels.post({ { "adr", 3.0 }, { "d", 42.0 }, { "we", 0.0 } });
	channels.apply();
	::run(thread, channels, 0.0);
	CHECK(value(channels, "s") == 44.0 && value(channels, "co") == 1.0);
	CHECK(value(channels, "lt") == 1.0 && value(channels, "gt") == 0.0 && value(channels, "eq") == 0.0);
	CHECK(value(channels, "q") == 14.0 && value(channels, "borrow") == 1.0);
	CHECK(value(channels, "rom") == 12.0 && value(channels, "ram") == 0.0 && value(channels, "reg") == 0.0);
	channels.post({ { "we", 1.0 } });
	channels.apply();
	::run(thread, channels, 0.1);
	::run(thread, channels, 0.2);
	CHECK(value(channels, "ram") == 42.0 && value(channels, "reg") == 42.0);
}

// Encoder, decoder and buses of bits
static void test_buses()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "encoder", "inputs": [1, 0, 1, 0], "output": "code", "output_not": "valid" },
		{ "type": "block", "kind": "decoder", "bits": 4, "inputs": [2], "bit_outputs": ["d0", "d1", "d2", "d3"] },
		{ "type": "block", "kind": "bus_merge", "bits": 8, "inputs": [1, 0, 1, 0, 0, 0, 0, 1], "output": "bus" },
		{ "type": "block", "kind": "bus_split", "bits": 4, "inputs": [10], "bit_outputs": ["s0", "s1", "s2", "s3"] } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	::run(thread, channels, 0.0);
	CHECK(value(channels, "code") == 2.0 && value(channels, "valid") == 1.0);
	CHECK(value(channels, "d2") == 1.0 && value(channels, "d0") == 0.0 && value(channels, "d3") == 0.0);
	CHECK(value(channels, "bus") == 133.0);
	CHECK(value(channels, "s1") == 1.0 && value(channels, "s3") == 1.0 && value(channels, "s0") == 0.0);
}

// Quartz clock and programmable counter
static void test_quartz()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "quartz", "frequency": 1, "output": "clk" },
		{ "type": "block", "kind": "preset_counter", "op": 1, "inputs": ["step", 0, 2], "output": "n", "output_not": "tc" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	::run(thread, channels, 0.0);
	CHECK(value(channels, "clk") == 1.0 && value(channels, "n") == 2.0 && value(channels, "tc") == 0.0);
	for (int i = 1; i <= 15; i++)		// a long step is shortened: go there by small ones
		::run(thread, channels, i * 0.05);
	CHECK(value(channels, "clk") == 0.0);
	for (int i = 1; i <= 4; i++)
	{
		channels.post({ { "step", double(i & 1) } });
		channels.apply();
		::run(thread, channels, 0.75 + i * 0.01);
	}
	CHECK(value(channels, "n") == 0.0 && value(channels, "tc") == 1.0);
}

// State machine: conditions, delay and reset
static void test_machine()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "state_machine", "transitions": "0>1:A, 1>2:!A, 2>0:0.2s", "inputs": ["a", 0, 0, 0], "output": "s" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	double time = 0.0;
	auto step = [&](double a) {
		channels.post({ { "a", a } });
		channels.apply();
		::run(thread, channels, time += 0.05);
		return value(channels, "s");
	};
	CHECK(step(0) == 0.0);
	CHECK(step(1) == 1.0);
	CHECK(step(1) == 1.0);
	CHECK(step(0) == 2.0);
	for (int i = 0; i < 8; i++)
		step(0);
	CHECK(value(channels, "s") == 0.0);
}

// Daily schedule: the whole day, no range, disabled
static void test_schedule()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "schedule", "ranges": "00:00-24:00", "output": "on" },
		{ "type": "block", "kind": "schedule", "ranges": "", "output": "never" },
		{ "type": "block", "kind": "schedule", "ranges": "00:00-24:00", "inputs": [0], "output": "off" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	::run(thread, channels, 0.0);
	CHECK(value(channels, "on") == 1.0 && value(channels, "never") == 0.0 && value(channels, "off") == 0.0);
}

// Transfer function: a first order step reaches 63 % after its time constant
static void test_transfer()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "transfer", "coefficients": "2 / 1 1", "inputs": [1], "output": "y" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	for (int i = 0; i <= 20; i++)
		::run(thread, channels, i * 0.05);
	CHECK(std::fabs(value(channels, "y") - 1.264) < 0.02);
}

// Envelope: up to 1, down to the sustain level, then to 0 once released
static void test_envelope()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "envelope", "envelope": "0.1 0.1 0.5 0.2", "inputs": ["gate"], "output": "env" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	double time = 0.0;
	auto run_gate = [&](double gate, int steps) {
		channels.post({ { "gate", gate } });
		channels.apply();
		for (int i = 0; i < steps; i++)
			::run(thread, channels, time += 0.05);
		return value(channels, "env");
	};
	CHECK(run_gate(0, 1) == 0.0);
	CHECK(run_gate(1, 2) > 0.99);
	CHECK(std::fabs(run_gate(1, 4) - 0.5) < 0.01);
	CHECK(run_gate(0, 6) == 0.0);
}

// Laboratory blocks: circuit, motor, Grafcet, mechanisms, three-state bus, totalizer
static void test_lab()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "circuit", "params": "V1 1 0 10; R1 1 2 1k; R2 2 0 1k", "output": "n1", "bit_outputs": ["n2"] },
		{ "type": "block", "kind": "circuit", "params": "V1 1 0 5; R1 1 2 1k; C1 2 0 100u", "output": "rc1", "bit_outputs": ["rc2"] },
		{ "type": "block", "kind": "circuit", "params": "V1 1 0 5; R1 1 2 1k; D1 2 0", "output": "d1", "bit_outputs": ["d2"] },
		{ "type": "block", "kind": "motor", "inputs": [12, 0], "output": "w", "bit_outputs": ["i", "ang"] },
		{ "type": "block", "kind": "grafcet", "params": "0>1+2:A, 1+2>3:B", "inputs": ["a", "b", 0, 0], "output": "m", "bit_outputs": ["x0", "x1", "x2", "x3"] },
		{ "type": "block", "kind": "cam", "inputs": [150], "output": "lift" },
		{ "type": "block", "kind": "rack", "inputs": [180], "output": "x" },
		{ "type": "block", "kind": "tristate", "inputs": [1, 0], "output": "t1" },
		{ "type": "block", "kind": "tristate", "inputs": [1, 1], "output": "t2" },
		{ "type": "block", "kind": "bus_resolve", "inputs": ["t1", "t2"], "output": "bus" },
		{ "type": "block", "kind": "totalizer", "params": "per=1", "inputs": [2, 0], "output": "sum", "bit_outputs": ["hours", "starts"] } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	double time = 0.0;
	auto run_for = [&](int steps) {
		for (int i = 0; i < steps; i++)
			::run(thread, channels, time += 0.05);
	};
	run_for(20);
	CHECK(std::fabs(value(channels, "n2") - 5.0) < 0.01);
	CHECK(value(channels, "rc2") > 4.9);		// ten time constants
	CHECK(value(channels, "d2") > 0.5 && value(channels, "d2") < 0.75);
	// at no load: speed = U k / (R f + k k)
	CHECK(value(channels, "w") > 205.0 && value(channels, "w") < 232.0);		// towards U k / (R f + k k)
	CHECK(value(channels, "m") == 1.0);
	CHECK(value(channels, "lift") == 20.0);
	CHECK(std::fabs(value(channels, "x") - 31.4159) < 0.01);
	CHECK(value(channels, "bus") == 1.0);
	CHECK(std::fabs(value(channels, "sum") - 2.0) < 0.2 && value(channels, "starts") == 1.0);
	channels.post({ { "a", 1.0 } });
	channels.apply();
	run_for(2);
	CHECK(value(channels, "m") == 6.0 && value(channels, "x1") == 1.0 && value(channels, "x2") == 1.0);
	channels.post({ { "a", 0.0 }, { "b", 1.0 } });
	channels.apply();
	run_for(2);
	CHECK(value(channels, "m") == 8.0);
}

// MIDI blocks: transpose then monitor, filter, scale, arpeggiator, drums
static void test_midi()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "midi_transpose", "params": "in=keys out=up semitones=2", "output": "tn" },
		{ "type": "block", "kind": "midi_scale", "params": "in=up out=sc scale=major root=0", "output": "sn" },
		{ "type": "block", "kind": "midi_monitor", "params": "in=sc", "output": "n", "bit_outputs": ["vel", "gate"] },
		{ "type": "block", "kind": "midi_filter", "params": "in=other out=f low=60 high=64", "output": "fn" },
		{ "type": "block", "kind": "arpeggiator", "params": "in=held out=arp rate=10", "output": "an", "bit_outputs": ["ag"] },
		{ "type": "block", "kind": "drum_machine", "params": "out=drums tempo=150 kick=x...", "output": "step" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	double time = 0.0;
	auto run_for = [&](int steps) {
		for (int i = 0; i < steps; i++)
			::run(thread, channels, time += 0.05);
	};
	auto midi = [&](const char* bus, double status, double note, double velocity) {
		channels.post({ { std::string(midi_prefix) + bus, std::vector<double>{ status, note, velocity }, Write::Operation::Emit } });
		channels.apply();
	};
	run_for(1);
	midi("keys", 0x90, 59, 90);		// B, transposed to C#, brought to C
	midi("other", 0x90, 70, 90);
	midi("held", 0x90, 64, 90);
	midi("held", 0x90, 60, 90);
	run_for(4);
	CHECK(value(channels, "tn") == 61.0 && value(channels, "sn") == 60.0);
		CHECK(value(channels, "n") == 60.0 && value(channels, "vel") == 90.0 && value(channels, "gate") == 1.0);
	CHECK(value(channels, "fn") == 0.0);
	std::set<double> played;
	for (int i = 0; i < 10; i++)
	{
		run_for(1);
		played.insert(value(channels, "an"));
	}
	CHECK(played.count(60.0) && played.count(64.0));
	CHECK(value(channels, "step") > 1.0);
	midi("keys", 0x80, 59, 0);
	run_for(3);
	CHECK(value(channels, "gate") == 0.0);
}

// Audio effects on a sine of 1 kHz at half scale
static double effect_level(core::dsp::Effect effect, core::dsp::Params params, double amplitude = 0.5, double hertz = 1000.0)
{
	core::dsp::State state;
	std::vector<float> samples(48000 * 2);
	for (int k = 0; k < 48000; k++)
		samples[k * 2] = samples[k * 2 + 1] = float(amplitude * std::sin(6.283185307 * hertz * k / 48000.0));
	core::dsp::process(effect, params, state, samples.data(), 48000, 48000.0f);
	double sum = 0.0;
	for (int k = 48000; k < 96000; k++)		// the second half, once settled
		sum += double(samples[k]) * samples[k];
	return std::sqrt(sum / 48000.0);
}

static void test_effects()
{
	using E = core::dsp::Effect;
	core::dsp::Params p;
	const double dry = 0.5 / std::sqrt(2.0);
	p.frequency = 100.0f;
	CHECK(effect_level(E::Filter, p) < dry * 0.05);					// low pass far below the tone
	p.type = 1;
	CHECK(effect_level(E::Filter, p) > dry * 0.95);					// high pass lets it through
	p = core::dsp::Params(), p.threshold = -20.0f, p.ratio = 4.0f;
	CHECK(effect_level(E::Compressor, p) < dry * 0.45);
	CHECK(std::fabs(effect_level(E::Compressor, p, 0.02) - 0.02 / std::sqrt(2.0)) < 0.001);
	p.threshold = -30.0f;
	CHECK(effect_level(E::Gate, p, 0.005) < 0.0002);
	CHECK(effect_level(E::Gate, p) > dry * 0.95);
	CHECK(effect_level(E::Tremolo, p) < dry * 0.75);
	CHECK(effect_level(E::Cabinet, p, 0.5, 12000.0) < dry * 0.2);
	p.ratio = 2.0f;
	CHECK(effect_level(E::Crusher, p, 0.2) < 0.001);				// under the first step of two bits
	p.mix = 0.0f;
	for (E effect : { E::Flanger, E::Wah, E::Crusher })
		CHECK(std::fabs(effect_level(effect, p) - dry) < 0.001);
}

// The voice of the synthesizer: its plain form is the oscillator, and each setting changes it
static void test_synth()
{
	auto play = [](const char* text, int wave) {
		const core::synth::Patch patch = core::synth::parse(text);
		core::synth::Tone tone;
		float envelope = 0.0f;
		uint32_t noise = 1;
		std::vector<float> samples(9600);
		core::synth::render(patch, tone, envelope, false, wave, 440.0, 0.25, 1.0f, noise, samples.data(), 4800, 48000.0f);
		return samples;
	};
	auto energy = [](const std::vector<float>& s) {
		double e = 0.0;
		for (size_t k = 4800; k < s.size(); k++)
			e += s[k] * s[k];
		return e / (s.size() - 4800);
	};
	const auto plain = play("", 0);
	CHECK(std::fabs(energy(plain) - 0.5) < 0.02);
	CHECK(energy(play("cutoff=100", 1)) < energy(play("", 1)) * 0.2);
	CHECK(play("fm=3 ratio=2", 0) != plain && play("vibrato=2", 0) != plain);
	CHECK(energy(play("attack=5000", 0)) < 0.05 && energy(play("tremolo=1 lfo=20", 0)) < energy(plain) * 0.9);
	CHECK(core::synth::parse("attack=abc release=1e9 nothing=1").release == 5000.0f);
}

// A MIDI file written then read, with a change of tempo read from another one; a block records a bus and another plays it
static void test_midi_files()
{
	std::vector<core::midi::Message> read;
	CHECK(core::midi::read(core::midi::write({ { 0.0, 0x90, 60, 100 }, { 0.5, 0x80, 60, 0 } }), read));
	CHECK(read.size() == 2 && read[0].first == 60 && std::fabs(read[1].time - 0.5) < 0.002);
	// 96 ticks a quarter: one quarter at 120, then one at 60, the second note with a running status
	const char raw[] = "MThd\0\0\0\6\0\0\0\1\0\x60" "MTrk\0\0\0\x15" "\0\x90\x3C\x64" "\x60\xFF\x51\x03\x0F\x42\x40" "\0\x90\x3E\x64" "\x60\x3E\0" "\0\xFF\x2F\0";
	CHECK(core::midi::read(std::string(raw, sizeof(raw) - 1), read));
	CHECK(read.size() == 3 && std::fabs(read[1].time - 0.5) < 0.001 && std::fabs(read[2].time - 1.5) < 0.001);
	CHECK(!core::midi::read("not a file", read));

	const std::string folder = std::filesystem::temp_directory_path().generic_string();
	std::filesystem::remove(std::filesystem::temp_directory_path() / "evisto_take.mid");
	core::Loaded loaded;
	loaded.folder = folder;
	CHECK(core::load(R"J({"slides":[{"widgets":[
		{"type":"block","kind":"midi_recorder","params":"in=keys file=evisto_take.mid","inputs":["rec"],"output":"count"}
	]}]})J", loaded));
	Channels channels;
	{
		Thread thread(*loaded.groups[0].sequence, channels);
		double time = 0.0;
		auto step = [&](int times) { while (times--) ::run(thread, channels, time += 0.05); };
		channels.post({ { "rec", 1.0 } }); channels.apply(); step(2);
		channels.post({ { "midi:keys", std::vector<double>{ 144, 64, 90 }, Write::Operation::Emit } }); channels.apply(); step(4);
		channels.post({ { "midi:keys", std::vector<double>{ 128, 64, 0 }, Write::Operation::Emit } }); channels.apply(); step(2);
		channels.post({ { "rec", 0.0 } }); channels.apply(); step(2);
		CHECK(value(channels, "count") == 1.0);
	}
	std::ifstream file(std::filesystem::temp_directory_path() / "evisto_take.mid", std::ios::binary);
	CHECK(file && core::midi::read(std::string(std::istreambuf_iterator<char>(file), {}), read) && read.size() == 2 && read[0].first == 64);

	core::Loaded played;
	played.folder = folder;
	CHECK(core::load(R"J({"slides":[{"widgets":[
		{"type":"block","kind":"midi_player","params":"file=evisto_take.mid out=song","inputs":["run"],"output":"at","bit_outputs":["playing"]},
		{"type":"block","kind":"midi_monitor","params":"in=song","output":"heard","bit_outputs":["v","held"]},
		{"type":"block","kind":"midi_player","params":"file=../evisto_take.mid out=no","inputs":["run"],"output":"refused"}
	]}]})J", played));
	Channels after;
	Thread player(*played.groups[0].sequence, after);
	double clock = 0.0;
	after.post({ { "run", 1.0 } }); after.apply();
	for (int i = 0; i < 5; i++) ::run(player, after, clock += 0.05);
	CHECK(value(after, "heard") == 64.0 && value(after, "held") == 1.0 && value(after, "playing") == 1.0);
	for (int i = 0; i < 8; i++) ::run(player, after, clock += 0.05);
	CHECK(value(after, "held") == 0.0 && value(after, "playing") == 0.0);
}

// Soft clipping raises a quiet signal, bounds a loud one and leaves the dry signal alone
static void test_saturation()
{
	core::dsp::Params p;
	p.ratio = 8.0f, p.frequency = 8000.0f;
	auto peak = [&](float level, float mix) {
		core::dsp::State state;
		std::vector<float> samples(9600);
		for (int k = 0; k < 4800; k++)
			samples[k * 2] = samples[k * 2 + 1] = level * std::sin(k * 0.0576f);
		p.mix = mix;
		core::dsp::process(core::dsp::Effect::Saturation, p, state, samples.data(), 4800, 48000.0f);
		float highest = 0.0f;
		for (int k = 4000; k < 9600; k++)
			highest = std::max(highest, std::fabs(samples[k]));
		return highest;
	};
	CHECK(peak(0.1f, 1.0f) > 0.4f && peak(0.9f, 1.0f) < 1.5f && std::fabs(peak(0.5f, 0.0f) - 0.5f) < 0.001f);
}

// The convolver gives a single impulse back one block later; a de-esser lowers a loud high tone and leaves a low one
static void test_response_effects()
{
	const std::vector<int16_t> impulse{ 32767, 32767 };
	core::dsp::Params p;
	p.impulse = &impulse, p.mix = 1.0f;
	core::dsp::State state;
	std::vector<float> samples(4096);
	samples[0] = samples[1] = 0.5f;
	core::dsp::process(core::dsp::Effect::Convolution, p, state, samples.data(), 2048, 48000.0f);
	const size_t late = core::dsp::Convolver::block * 2;
	CHECK(std::fabs(samples[0]) < 0.001f && std::fabs(samples[late] - 0.5f) < 0.001f && std::fabs(samples[late + 2]) < 0.001f);

	p = core::dsp::Params();
	p.frequency = 5000.0f, p.threshold = -30.0f, p.mix = 1.0f;
	auto left = [&](float hertz) {
		core::dsp::State state;
		std::vector<float> tone(9600);
		for (int k = 0; k < 4800; k++)
			tone[k * 2] = tone[k * 2 + 1] = 0.5f * std::sin(k * 6.2831853f * hertz / 48000.0f);
		core::dsp::process(core::dsp::Effect::DeEsser, p, state, tone.data(), 4800, 48000.0f);
		float highest = 0.0f;
		for (int k = 4000; k < 9600; k++)
			highest = std::max(highest, std::fabs(tone[k]));
		return highest;
	};
	CHECK(left(200.0f) > 0.47f && left(10000.0f) < 0.3f);
}

// The first frame of the wavetable is a sine; a high note keeps only the harmonics it can carry
static void test_wavetable()
{
	const core::synth::Wavetable& table = core::synth::Wavetable::get();
	CHECK(std::fabs(table.at(0.25, 0.0f, 500.0f) - 0.6f) < 0.001f && std::fabs(table.at(0.5, 0.0f, 500.0f)) < 0.001f);
	// a sawtooth cut to its first harmonic crosses zero with the sine
	CHECK(std::fabs(table.at(0.5, 2.0f, 1.0f)) < 0.001f && std::fabs(table.at(0.1, 2.0f, 500.0f) - table.at(0.1, 2.0f, 1.0f)) > 0.05f);
}

// A note waits for the next step of the beat and keeps its length; the first controller moved is learnt
// The mechanisms move as their blocks say, and a route goes around what stands in its way
static void test_mechanisms()
{
	core::Loaded loaded;
	CHECK(core::load(R"J({"slides":[{"widgets":[
		{"type":"block","kind":"crank","inputs":[180],"output":"slider","params":"radius=20 length=60","bit_outputs":["rod"]},
		{"type":"block","kind":"screw","inputs":["turn"],"output":"nut","params":"pitch=5"},
		{"type":"block","kind":"cylinder","inputs":[1],"output":"out","params":"stroke=10 speed=50","bit_outputs":["s0","s1"]}
	]}]})J", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	channels.post({ { "turn", 90.0 } });
	channels.apply();
	for (int i = 1; i <= 5; i++)
		run(thread, channels, i * 0.1);
	CHECK(std::abs(value(channels, "slider")) < 1e-6);
	CHECK(std::abs(value(channels, "nut") - 1.25) < 1e-6);
	CHECK(value(channels, "out") == 10.0 && value(channels, "s1") == 1.0 && value(channels, "s0") == 0.0);

	const std::vector<route::Point> line = route::around({ 0, 0 }, { 10, 0 }, true, false, { { 4, -2, 6, 2 } }, 1.0f);
	CHECK(line.size() > 2);
	for (size_t i = 0; i + 1 < line.size(); i++)
		CHECK(!(std::max(line[i].x, line[i + 1].x) > 4 && std::min(line[i].x, line[i + 1].x) < 6
			&& std::max(line[i].y, line[i + 1].y) > -2 && std::min(line[i].y, line[i + 1].y) < 2));
}

static void test_midi_quantize_learn()
{
	core::Loaded loaded;
	CHECK(core::load(R"J({"slides":[{"widgets":[
		{"type":"block","kind":"midi_quantize","params":"in=keys out=late division=1 tempo=60","output":"note","bit_outputs":["v","held"]},
		{"type":"block","kind":"midi_learn","params":"in=knobs min=0 max=127","output":"level","bit_outputs":["cc"]}
	]}]})J", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	double time = 0.0;
	auto step = [&](int times) { while (times--) ::run(thread, channels, time += 0.1); };
	auto post = [&](const char* bus, double status, double data, double value) {
		channels.post({ { bus, std::vector<double>{ status, data, value }, Write::Operation::Emit } }); channels.apply();
	};
	step(3);
	post("midi:keys", 144, 60, 90); step(3);
	CHECK(value(channels, "held") == 0.0);
	step(8);
	CHECK(value(channels, "held") == 1.0 && value(channels, "note") == 60.0);
	post("midi:knobs", 176, 21, 64); post("midi:knobs", 176, 7, 5); step(2);
	CHECK(value(channels, "cc") == 21.0 && value(channels, "level") == 64.0);
}

// Grouping and pivot of a table
static void test_summary()
{
	data::Table source;
	std::string error;
	CHECK(data::read("region;year;sales\nNorth;2025;10\nSouth;2025;20\nNorth;2026;30\nNorth;2026;\n", {}, source, error));
	data::Table t = source;
	data::summarize(t, "by region: sum sales, mean sales, count");
	CHECK(t.size() == 2 && t.columns.size() == 4 && t.rows[0][0] == "North");
	CHECK(t.columns[1].values[0] == 40.0 && t.columns[2].values[0] == 20.0 && t.columns[3].values[0] == 3.0 && t.columns[1].values[1] == 20.0);
	t = source;
	data::summarize(t, "pivot region, year: sum sales");
	CHECK(t.size() == 2 && t.columns.size() == 3 && t.columns[1].name == "2025" && t.columns[2].values[0] == 30.0 && t.rows[1][2].empty());
	t = source;
	data::summarize(t, "by nothing: sum sales");
	CHECK(t.size() == 4 && !t.warning.empty());
}

// Columns of a second table added by a key
static void test_join()
{
	data::Table sales, cities;
	std::string error;
	CHECK(data::read("region;sales\nNorth;10\nSouth;20\nEast;30\n", {}, sales, error));
	CHECK(data::read("name,sales,people\nNorth,1,2.5\nSouth,2,4\nSouth,3,5\n", {}, cities, error));
	data::Join keys;
	CHECK(data::parse_join("cities.csv on region = name", keys) && keys.file == "cities.csv" && keys.left == "region" && keys.right == "name");
	CHECK(!data::parse_join("cities.csv", keys));
	CHECK(data::parse_join("cities.csv on region = name", keys));
	data::join(sales, cities, keys);
	// South matches twice, East not at all
	CHECK(sales.size() == 4 && sales.columns.size() == 4 && sales.columns[2].name == "sales 2");
	CHECK(sales.columns[3].values[0] == 2.5 && sales.columns[3].values[2] == 5.0 && sales.rows[3][3].empty());
	keys.left = "nothing";
	data::join(sales, cities, keys);
	CHECK(sales.size() == 4 && !sales.warning.empty());
}

// The beat of a MIDI clock, followed by a drum machine
static void test_midi_clock()
{
	core::Loaded loaded;
	CHECK(core::load(R"J({"slides":[{"widgets":[
		{"type":"block","kind":"midi_clock","params":"tempo=120 out=sync","inputs":["run"],"output":"beat","bit_outputs":["bpm"]},
		{"type":"block","kind":"drum_machine","params":"out=drums kick=x...","inputs":[1,0,"beat"],"output":"pad"}
	]}]})J", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	double time = 0.0;
	channels.post({ { "run", 1.0 } }); channels.apply();
	for (int i = 0; i < 41; i++) ::run(thread, channels, time += 0.05);
	// two seconds at 120: four beats, sixteen sixteenths
	CHECK(value(channels, "bpm") == 120.0 && std::fabs(value(channels, "beat") - 4.0) < 0.21);
	CHECK(value(channels, "pad") >= 1.0);
	channels.post({ { "run", 0.0 } }); channels.apply();
	for (int i = 0; i < 3; i++) ::run(thread, channels, time += 0.05);
	CHECK(value(channels, "beat") == -1.0 && value(channels, "pad") == 0.0);
}

// What the widgets declare of their channels, and the way back to the first values
void test_channel_infos()
{
	Loaded loaded;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "instrument", "channel": "speed", "unit": "km/h" },
		{ "type": "control", "kind": "slider", "channel": "level", "value": 30, "max": 50 },
		{ "type": "form", "fields": [ { "name": "who", "kind": "text", "text": "me" } ] } ] } ] })", loaded));
	CHECK(loaded.channels["speed"].unit == "km/h");
	const ChannelInfo& level = loaded.channels["level"];
	CHECK(level.fits(Value(50.0)) && !level.fits(Value(51.0)) && !level.fits(Value(std::string("a"))));
	CHECK(loaded.channels["who"].type == ChannelInfo::Type::Text);
	Channels channels;
	channels.post({ { "level", 45.0 }, { "other", 1.0 } });
	channels.apply();
	channels.post(reset_writes(loaded.channels));
	channels.apply();
	CHECK(channels.snapshot()->get("level") == Value(30.0) && channels.snapshot()->get("who") == Value(std::string("me")));
	CHECK(channels.snapshot()->get("other") == Value(1.0));
}

// Fixed steps, pause, step by step, speed and beats
void test_clock()
{
	Clock clock;
	CHECK(clock.advance(Clock::step) == 1 && clock.advance(1.0) == 6);		// a long frame counts 0.1 s
	{
		Clock slow;															// steps of 25 ms: one per frame; of 5 ms: three
		CHECK(slow.advance(0.1, 0.025) == 1 && slow.late() && slow.advance(Clock::step, 0.025) == 1 && !slow.late());
		CHECK(slow.advance(0.1, 0.005) == 3 && slow.late());
	}
	clock.pause(true);
	CHECK(clock.advance(0.05) == 0);
	clock.single_step();
	CHECK(clock.advance(0.0) == 1 && clock.advance(0.05) == 0);
	clock.pause(false);
	clock.set_speed(2.0);
	CHECK(clock.advance(3 * Clock::step) == 6);
	clock.set_tempo(60.0);
	const double beat = clock.beat();
	CHECK(clock.advance(3 * Clock::step) == 6 && std::abs(clock.beat() - beat - 0.1) < 1e-9);
}

// A thread comes back to a saved state, and tells the widgets which depend on themselves
void test_checkpoint_and_cycles()
{
	Loaded loaded;
	loaded.single_group = true;
	CHECK(load(R"({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "counter", "inputs": [ "pulse", 0 ], "output": "count" },
		{ "type": "block", "kind": "math", "inputs": [ "b" ], "output": "a" },
		{ "type": "block", "kind": "math", "inputs": [ "a" ], "output": "b" } ] } ] })", loaded));
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	CHECK(thread.cycles() == (std::vector<std::string>{ "1/2", "1/3" }));
	double now = 0.0;
	auto pulse = [&] {
		for (const double v : { 0.0, 1.0, 0.0 })
		{
			channels.post({ { "pulse", v } });
			channels.apply();
			thread.tick(now += 0.1);
			channels.apply();
		}
	};
	pulse();
	const Thread::Checkpoint saved = thread.checkpoint();
	pulse();
	pulse();
	CHECK(channels.snapshot()->get("count") == Value(3.0));
	thread.restore(saved);
	channels.apply();
	CHECK(channels.snapshot()->get("count") == Value(1.0));
	pulse();
	CHECK(channels.snapshot()->get("count") == Value(2.0));		// the counter has come back too
}

// Vectors of numbers and the states Z and X
void test_values()
{
	Channels channels;
	const std::vector<double> wave{ 0.0, 0.5, 1.0 };
	channels.post({ { "wave", wave }, { "wire", Level::HighZ } });
	channels.apply();
	CHECK(channels.snapshot()->get("wave") == Value(wave) && truth(channels.snapshot()->get("wave")));
	CHECK(!truth(channels.snapshot()->get("wire")) && number_of(Value(Level::Unknown)) == 0.0);
	CHECK(resolved(Level::HighZ, 1.0) == Value(1.0) && resolved(1.0, 1.0) == Value(1.0));
	CHECK(resolved(0.0, 1.0) == Value(Level::Unknown) && resolved(Value(), Level::HighZ) == Value(Level::HighZ));
	ChannelInfo info;
	info.type = ChannelInfo::Type::Number;
	CHECK(!info.fits(wave) && !info.fits(Level::Unknown));
}

// MIDI messages are events; the journal gives what is new and leaves out what is only drawn
void test_midi_events()
{
	Channels channels;
	uint64_t seen = 0;
	const std::vector<double> note{ 144.0, 60.0, 100.0 };
	channels.post({ { "midi:keys", note, Write::Operation::Emit, "1/1" }, { "@0.0/level", 0.5 } });
	channels.apply();
	const std::vector<Change> changes = channels.journal_since(seen);
	CHECK(changes.size() == 1 && changes[0].event && changes[0].value == Value(note));
	CHECK(channels.journal_since(seen).empty());
}

// A held channel keeps its value whatever is written, until it is released
void test_force()
{
	Channels channels;
	channels.post({ { "speed", 10.0 } });
	channels.apply();
	channels.force("speed", 99.0);
	channels.post({ { "speed", 20.0 } });
	channels.apply();
	CHECK(channels.held("speed") && channels.snapshot()->get("speed") == Value(99.0));
	CHECK(channels.journal().back().author == "forced");
	channels.release("speed");
	channels.post({ { "speed", 30.0 } });
	channels.apply();
	CHECK(!channels.held("speed") && channels.snapshot()->get("speed") == Value(30.0));
}

// The blocks of signal processing, run at ten steps a second
void test_signal_blocks()
{
	const std::string source = R"J({ "slides": [ { "widgets": [
		{ "type": "block", "kind": "saturation", "min": -1, "max": 2, "inputs": [ "a" ], "output": "sat" },
		{ "type": "block", "kind": "dead_zone", "threshold": 2, "inputs": [ "a" ], "output": "dead" },
		{ "type": "block", "kind": "ramp", "gain": 10, "inputs": [ "a" ], "output": "ramp" },
		{ "type": "block", "kind": "derivative", "inputs": [ "a" ], "output": "slope" },
		{ "type": "block", "kind": "average", "period": 0.2, "inputs": [ "a" ], "output": "mean" },
		{ "type": "block", "kind": "extremum", "inputs": [ "a", "reset" ], "output": "peak" },
		{ "type": "block", "kind": "edge", "inputs": [ "a" ], "output": "rise" },
		{ "type": "block", "kind": "debounce", "period": 0.2, "inputs": [ "a" ], "output": "stable" },
		{ "type": "block", "kind": "delay", "period": 0.2, "inputs": [ "a" ], "output": "late" },
		{ "type": "block", "kind": "rms", "period": 0.2, "inputs": [ "a" ], "output": "rms" },
		{ "type": "block", "kind": "sample_hold", "inputs": [ "a", "reset" ], "output": "held" },
		{ "type": "block", "kind": "multiplexer", "inputs": [ "a", 7, "reset" ], "output": "mux" },
		{ "type": "block", "kind": "interpolation", "points": "10:100, 0:0", "inputs": [ "a" ], "output": "curve" },
		{ "type": "block", "kind": "window", "op": 2, "period": 0.2, "inputs": [ "a" ], "output": "gap" },
		{ "type": "block", "kind": "noise", "amplitude": 0.5, "inputs": [ "a" ], "output": "noisy" } ] } ] })J";
	Loaded loaded;
	loaded.single_group = true;
	load(source, loaded);
	Channels channels;
	Thread thread(*loaded.groups[0].sequence, channels);
	double now = 0.0;
	auto step = [&](double a) {
		channels.post({ { "a", a } });
		channels.apply();
		thread.tick(now += 0.1);
		channels.apply();
	};
	auto is = [&](const char* name, double expected) { return std::fabs(number_of(channels.snapshot()->get(name)) - expected) < 1e-6; };
	step(0.0);
	CHECK(is("sat", 0) && is("ramp", 0) && is("rise", 0) && is("stable", 0) && is("late", 0));
	step(5.0);
	CHECK(is("sat", 2) && is("dead", 3) && is("ramp", 1) && is("slope", 50) && is("mean", 2.5));
	CHECK(is("peak", 5) && is("rise", 1) && is("stable", 0) && is("late", 0));
	CHECK(is("gap", 5) && std::fabs(number_of(channels.snapshot()->get("noisy")) - 5.0) <= 0.5);
	step(5.0);
	CHECK(is("ramp", 2) && is("slope", 0) && is("mean", 5) && is("rise", 0) && is("late", 0));
	step(5.0);
	CHECK(is("stable", 5) && is("late", 5));
	CHECK(is("rms", 5) && is("held", 0) && is("mux", 5) && is("curve", 50) && is("gap", 0));
	channels.post({ { "reset", 1.0 } });
	step(20.0);
	CHECK(is("held", 20) && is("mux", 7) && is("curve", 100));
	step(3.0);
	CHECK(is("held", 20));
}

// A scene of the physics widget: `more` holds its other members
static std::string physics_scene(const std::string& bodies, const std::string& more)
{
	return R"J({"slides":[{"widgets":[{"type":"physics","world":"w","enabled_if":"running","bodies":[)J" + bodies + "]" + more + "}]}]}";
}

static void test_physics()
{
	const std::string ground = R"J({"name":"ground","shape":"box","motion":"static","size":[20,1,20],"at":[0,-0.5,0],"color":"#112233"},)J";
	const std::string cubes = ground + R"J({"name":"cubes","shape":"box","motion":"dynamic","size":[1,1,1],"at":[0,3,0],"count":[2,1,3],"gap":[2,2,2]},
		{"name":"gate","shape":"box","motion":"sensor","size":[1,0.2,1],"at":[0,1.5,0]},
		{"name":"lift","shape":"box","motion":"kinematic","size":[1,1,1],"at":[8,1,0],"turn":[0,0,30]})J";
	const std::string ports = R"J(,"reset":"again","inputs":[{"what":"force","of":"cubes","axis":"x","channel":"wind"},{"what":"place","of":"lift","axis":"y","channel":"height"}],
		"outputs":[{"what":"position","of":"cubes","axis":"y","channel":"y"},{"what":"position","of":"cubes","axis":"x","channel":"x"},{"what":"speed","of":"cubes","axis":"y","channel":"vy"},
			{"what":"position","of":"lift","axis":"y","channel":"lift"},{"what":"angle","of":"lift","axis":"z","channel":"tilt"},
			{"what":"touch","of":"gate","with":"cubes","channel":"through"},{"what":"contact","of":"cubes","with":"ground","channel":"hit"}])J";
	physics::Worlds worlds;
	Channels channels;
	Loaded loaded;
	loaded.worlds = &worlds;
	CHECK(load(physics_scene(cubes, ports), loaded));
	auto thread = std::make_unique<Thread>(*loaded.groups[0].sequence, channels);
	double now = 0.0;
	bool through = false;
	auto play = [&](int steps) {
		for (int i = 0; i < steps; i++)
		{
			run(*thread, channels, now += 1.0 / 60.0);
			through |= value(channels, "through") != 0.0;
			worlds.step(1.0 / 60.0);
		}
	};
	channels.post({ { "running", true } });
	channels.apply();
	play(20);
	physics::World* world = worlds.find("w");
	CHECK(world && world->transforms("cubes").size() == 6 && world->transforms("cubes")[5].at[2] == 4.0f);
	CHECK(value(channels, "y") < 2.9 && value(channels, "vy") < -1.0);
	CHECK(std::abs(value(channels, "tilt") - 30.0) < 0.1);
	const double before = value(channels, "y");
	channels.post({ { "running", false } });
	channels.apply();
	play(30);
	CHECK(world->transforms("cubes")[0].at[1] < before + 0.01 && world->transforms("cubes")[0].at[1] > before - 0.2);	// frozen
	channels.post({ { "running", true }, { "height", 2.0 } });
	channels.apply();
	play(120);
	CHECK(std::abs(value(channels, "y") - 0.5) < 0.05 && through && value(channels, "through") == 0.0);
	CHECK(std::abs(value(channels, "lift") - 2.0) < 0.01);
	channels.post({ { "wind", 20.0 } });
	channels.apply();
	play(60);
	CHECK(value(channels, "x") > 0.5);
	channels.post({ { "wind", 0.0 }, { "again", true } });
	channels.apply();
	play(3);
	CHECK(value(channels, "y") > 2.9 && std::abs(value(channels, "x")) < 0.01);		// reset once, on the rise
	play(60);
	CHECK(value(channels, "y") < 1.0);

	// read again: another colour leaves the world as it runs, another size makes it anew
	auto reload = [&](const std::string& bodies) {
		Loaded next;
		next.worlds = &worlds;
		CHECK(load(physics_scene(bodies, ports), next));
		auto fresh = std::make_unique<Thread>(*next.groups[0].sequence, channels);
		fresh->adopt(*thread);
		thread = std::move(fresh);
		loaded = std::move(next);
		play(2);
	};
	std::string changed = cubes;
	changed.replace(changed.find("#112233"), 7, "#445566");
	reload(changed);
	CHECK(value(channels, "y") < 1.0);
	changed.replace(changed.find("[2,1,3]"), 7, "[2,1,4]");
	reload(changed);
	CHECK(value(channels, "y") > 2.9 && worlds.find("w")->transforms("cubes").size() == 8);
	thread.reset();
	CHECK(worlds.empty());							// gone with the widget

	// a cart held upright by a PID
	const std::string cart = R"J({"name":"cart","size":[1.2,0.5,0.8],"at":[0,0.5,0],"mass":5},{"name":"pole","size":[0.15,3,0.15],"at":[0,2,0],"mass":0.5})J";
	std::string scene = physics_scene(cart, R"J(,"plane":true,"joints":[{"name":"rail","kind":"slider","a":"cart","axis":[1,0,0],"at":[0,0.5,0],"limits":[-8,8],"motor":"speed","limit":2000},
		{"name":"axle","kind":"hinge","a":"pole","b":"cart","at":[0,0.5,0],"axis":[0,0,1]}],
		"inputs":[{"what":"motor","of":"rail","channel":"speed"},{"what":"torque","of":"pole","axis":"z","channel":"push"}],
		"outputs":[{"what":"joint","of":"axle","channel":"angle"},{"what":"position","of":"cart","axis":"x","channel":"cart"},{"what":"speed","of":"cart","axis":"x","channel":"cart_speed"}])J");
	scene.insert(scene.rfind("]}]}"), R"J(,{"type":"block","kind":"formula","formula":"(a - c) * 1.5 + b * 1.5","inputs":["cart","cart_speed","goal"],"output":"lean"},{"type":"block","kind":"pid","inputs":["lean","angle"],"output":"speed","kp":0.15,"ki":0.6,"kd":0,"min":-10,"max":10})J");
	Loaded balance;
	balance.worlds = &worlds;
	CHECK(load(scene, balance));
	thread = std::make_unique<Thread>(*balance.groups[0].sequence, channels);
	channels.post({ { "push", 2.0 } });
	channels.apply();
	play(10);
	channels.post({ { "push", 0.0 } });
	channels.apply();
	play(900);
	CHECK(std::abs(value(channels, "angle")) < 0.5 && std::abs(value(channels, "cart")) < 0.2);
	channels.post({ { "goal", 3.0 } });
	channels.apply();
	play(900);
	CHECK(std::abs(value(channels, "angle")) < 0.5 && std::abs(value(channels, "cart") - 3.0) < 0.2);
}

int main()
{
	test_channels();
	test_loop_and_jump();
	test_call_delay_enabled();
	test_bad_target();
	test_groups();
	test_rest_on_failure();
	test_rest_at_end();
	test_gears();
	test_pendulum();
	test_first_values();
	test_arbitration();
	test_limits();
	test_arithmetic();
	test_buses();
	test_quartz();
	test_machine();
	test_schedule();
	test_transfer();
	test_envelope();
	test_lab();
	test_midi();
	test_effects();
	test_summary();
	test_join();
	test_saturation();
	test_wavetable();
	test_mechanisms();
	test_physics();
	test_midi_quantize_learn();
	test_response_effects();
	test_synth();
	test_midi_files();
	test_midi_clock();
	test_scripts();
	test_devices();
	test_control();
	test_mirror();
	test_blocks();
	test_algorithm_nodes();
	test_flowchart();
	test_grafcet();
	test_reference();
	test_events();
	test_emit_to_group();
	test_load();
	test_concurrent_writers();
	test_journal();
	test_channel_infos();
	test_clock();
	test_values();
	test_midi_events();
	test_force();
	test_signal_blocks();
	test_checkpoint_and_cycles();
	std::printf(failures ? "%d checks failed\n" : "All checks passed\n", failures);
	return failures;
}
