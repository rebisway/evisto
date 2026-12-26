// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// step() of real Python scripts in the core

#include "core/load.h"
#include "core/thread.h"
#include "script/pyhost.h"
#include "script/python_runtime.h"
#include <chrono>
#include <cstdio>
#include <thread>

using namespace core;

static int failures = 0;
#define CHECK(x) do { if (!(x)) std::printf("line %d: %s\n", __LINE__, #x), ++failures; } while (0)

int main()
{
	std::string error;
	if (!pyhost::initialize(error))
	{
		std::printf("Skipped: %s\n", error.c_str());
		return 0;
	}
	{
		pyscript::CoreRuntime runtime;
		// a script heats until the target is reached, another one fails
		const char* text = R"({ "slides": [ { "widgets": [
			{ "type": "script", "code": "count = 0\ndef step(io):\n    global count\n    count += 1\n    io.write('steps', count)\n    io.write('heater', io.read('temperature') < 20)\ndef draw(ui):\n    ui.register('temperature', 'in')\n    ui.register('heater', 'out')\n" },
			{ "type": "script", "code": "def step(io):\n    raise ValueError('boom')\n" } ] } ] })";
		Loaded loaded;
		loaded.scripts = &runtime;
		CHECK(load(text, loaded) && loaded.groups.size() == 1);
		if (loaded.groups.size() == 1)
		{
			Channels channels;
			channels.post({ { "temperature", 18.0 } });
			channels.apply();
			{
				Thread thread(*loaded.groups[0].sequence, channels);
				Runner runner(thread, 0.002);
				for (int i = 0; i < 500 && number_of(channels.snapshot()->get("steps")) < 3; i++)
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(2));
					channels.apply();
				}
			}
			CHECK(number_of(channels.snapshot()->get("steps")) >= 3);
			CHECK(channels.snapshot()->get("heater") == Value(true));
			CHECK(runtime.error().find("boom") != std::string::npos);
		}
	}
	{
		// an endless step is interrupted, and the next call runs normally
		pyscript::CoreRuntime runtime(false);
		runtime.budget = 0.2;
		Loaded loaded;
		loaded.scripts = &runtime;
		loaded.single_group = true;
		CHECK(load(R"({ "slides": [ { "widgets": [
			{ "type": "script", "code": "def step(io):\n    while True:\n        pass\n" },
			{ "type": "script", "code": "def step(io):\n    io.write('after', 1)\n" } ] } ] })", loaded));
		Channels channels;
		Thread thread(*loaded.groups[0].sequence, channels);
		thread.profile(true);
		thread.tick(0.0);
		channels.apply();
		CHECK(runtime.error().find("TimeoutError") != std::string::npos);
		CHECK(channels.snapshot()->get("after") == Value(1.0));
		double worst = 0.0;
		for (const Thread::Cost& cost : thread.costs())
			worst = std::max(worst, cost.worst);
		CHECK(thread.costs().size() == 2 && worst >= 0.2);
	}
	{
		// step() writes to the log without an error
		pyscript::CoreRuntime runtime(false);
		Loaded loaded;
		loaded.scripts = &runtime;
		loaded.single_group = true;
		CHECK(load(R"({ "slides": [ { "widgets": [
			{ "type": "script", "code": "def step(io):\n    io.log('a', 1)\n    print('b')\n    ui.log('c')\n    io.write('logged', 1)\n" } ] } ] })", loaded));
		Channels channels;
		Thread thread(*loaded.groups[0].sequence, channels);
		thread.tick(0.0);
		channels.apply();
		CHECK(runtime.error().empty() && channels.snapshot()->get("logged") == Value(1.0));
	}
	{
		// step() takes the events sent after its first call, and ui.property gives the value set in the panel
		pyscript::CoreRuntime runtime(false);
		Loaded loaded;
		loaded.scripts = &runtime;
		loaded.single_group = true;
		CHECK(load(R"({ "slides": [ { "widgets": [
			{ "type": "script", "properties": { "gain": 3 }, "code": "gain = ui.property('gain', 1)\ncount = 0\ndef step(io):\n    global count\n    value = io.take('ping')\n    if value is not None:\n        count += 1\n        io.write('got', value * gain)\n        io.write('events', count)\n" } ] } ] })", loaded));
		Channels channels;
		Thread thread(*loaded.groups[0].sequence, channels);
		thread.tick(0.0);									// listens from now on
		channels.apply();
		channels.post({ { "ping", 2.0, Write::Operation::Emit } });
		channels.apply();
		thread.tick(0.02);
		channels.apply();
		thread.tick(0.04);									// the event is taken once
		channels.apply();
		CHECK(runtime.error().empty() && channels.snapshot()->get("got") == Value(6.0) && channels.snapshot()->get("events") == Value(1.0));
	}
	std::printf("%s\n", failures ? "Python checks failed" : "Python checks passed");
	return failures ? 1 : 0;
}
