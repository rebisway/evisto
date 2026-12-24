// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Console tests of the core; the exit code is the number of failed checks

#include "core/load.h"
#include "core/widgets/flow.h"
#include "core/widgets/gear.h"
#include "core/widgets/oscillator.h"
#include "core/widgets/script.h"
#include "core/thread.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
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
	bool step(const std::string& code, std::any&, Context& context, double) override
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
	CHECK(loaded.programs.size() == 1 && loaded.groups.size() == 2);	// logic and gears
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
	test_scripts();
	test_events();
	test_emit_to_group();
	test_load();
	test_concurrent_writers();
	std::printf(failures ? "%d checks failed\n" : "All checks passed\n", failures);
	return failures;
}
