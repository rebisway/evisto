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
	std::printf("%s\n", failures ? "Python checks failed" : "Python checks passed");
	return failures ? 1 : 0;
}
