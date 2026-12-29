// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// step() of real Python scripts in the core

#include "core/load.h"
#include "core/thread.h"
#include "physics/world.h"
#include "physics/worlds.h"
#include "script/pyhost.h"
#include "script/python_runtime.h"
#include "script/pyui_physics.h"
#include "script/saves.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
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
	{
		// the physics of step(): every function, then the world goes with the script
		physics::Worlds worlds;
		pyscript::set_worlds(&worlds);
		const std::filesystem::path kept = std::filesystem::temp_directory_path() / "evisto-tests-saves";
		std::filesystem::remove_all(kept);
		saves::set_folder(kept.string());
		{
			pyscript::CoreRuntime runtime(false);
			Loaded loaded;
			loaded.scripts = &runtime;
			loaded.single_group = true;
			const char* text = R"({ "slides": [ { "widgets": [ { "type": "script", "enabled_if": "running", "code": "CODE" } ] } ] })";
			std::string code = R"(
from array import array
count = 0
def refused(function, *args, **kwargs):
    try:
        function(*args, **kwargs)
    except (ValueError, TypeError):
        return
    raise AssertionError((args, kwargs))
def near(a, b):
    assert abs(a - b) < 0.05, (a, b)
def step(io):
    global count
    count += 1
    if io.physics_world('demo', bodies=100):
        assert count == 1 and not io.physics_world('demo')
        io.physics_spawn('demo', 'ground', ('box', 40, 1, 40), [(0, -0.5, 0)], motion='static')
        io.physics_spawn('demo', 'cubes', ('box', 1, 1, 1), [(i * 2, 2, 0) for i in range(5)], mass=2)
        io.physics_spawn('demo', 'balls', ('sphere', 0.5), array('f', (0, 5, 8, 1, 0, 0, 0, 1)), bounce=0.5, fast=True)
        io.physics_spawn('demo', 'hull', ('hull', [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)]), [(0, 1, -8, 2)])
        io.physics_spawn('demo', 'mesh', ('mesh', [(0, 0, 0), (0, 0, 1), (1, 0, 0)], [0, 1, 2]), [(0, 3, 30)], motion='static')
        io.physics_spawn('demo', 'relief', ('relief', 4, 1, 4, 2, [0, 0, 1, 1]), [(0, 3, 40)], motion='static')
        io.physics_spawn('demo', 'gate', ('cylinder', 1, 9), [(-15, 0, 0)], motion='sensor')
        io.physics_spawn('demo', 'lift', ('capsule', 0.5, 2), [(-15, 0, 0)], motion='kinematic')
        io.physics_spawn('demo', 'wheel', ('sphere', 1), [(0, 20, 0)])
        io.physics_joint('demo', 'axle', 'hinge', 'wheel', at=(0, 20, 0), axis=(0, 0, 1))
        io.physics_joint('demo', 'link', 'distance', ('cubes', 0), ('cubes', 1), at=(0, 2, 0), to=(2, 2, 0), limits=(1, 3), spring=2, damping=0.5)
        io.physics_motor('demo', 'axle', speed=3)
        refused(io.physics_world, 'a/b')
        refused(io.physics_spawn, 'demo', 'x', ('box', 1, 1), [(0, 0, 0)])
        refused(io.physics_spawn, 'demo', 'x', ('cone', 1), [(0, 0, 0)])
        refused(io.physics_spawn, 'demo', 'x', 'box', [(0, 0, 0)])
        refused(io.physics_spawn, 'demo', 'x', ('sphere', 1), [(0, 0)])
        refused(io.physics_spawn, 'demo', 'x', ('sphere', 1), array('f', (1, 2, 3)))
        refused(io.physics_spawn, 'demo', 'x', ('sphere', 1), [(0, 0, 0)] * 100)
        refused(io.physics_spawn, 'demo', 'x', ('sphere', 1), [(0, 0, 0)], motion='slow')
        refused(io.physics_spawn, 'none', 'x', ('sphere', 1), [(0, 0, 0)])
        refused(io.physics_push, 'demo', 'cubes', force=(1, 0, 0), index=-1)
        refused(io.physics_push, 'demo', 'cubes', force=(1, 0, 0), index=5)
        refused(io.physics_push, 'demo', 'ground', force=(1, 0, 0))
        refused(io.physics_push, 'demo', 'cubes', forces=array('f', [0] * 8))
        refused(io.physics_motor, 'demo', 'link', speed=1)
        refused(io.physics_motor, 'demo', 'axle', speed=1, target=1)
        refused(io.physics_joint, 'demo', 'y', 'rope', 'cubes')
        refused(io.physics_joint, 'demo', 'y', 'point', 3)
        refused(io.physics_step, 'demo', 0.1)
        refused(io.physics_set, 'demo', 'cubes', at=(1, 2))
    if count == 2:
        assert io.physics_body('demo', 'cubes', 9) is None and io.physics_body('none', 'x') is None and io.physics_transforms('demo', 'x') is None
    if count <= 60:
        io.physics_push('demo', 'cubes', force=(0, 0, 40), index=4)
        io.physics_push('demo', 'cubes', forces=array('f', [0] * 40))
        io.physics_set('demo', 'lift', at=(-15 - count / 60, 0, 0))
    if count == 61:
        near(io.physics_body('demo', 'lift')['at'][0], -16)
        assert io.physics_body('demo', 'cubes', 4)['velocity'][2] > 5 > io.physics_body('demo', 'cubes', 3)['at'][2] + 4.9
        near(io.physics_body('demo', 'wheel')['spin'][2], 3)
        near(io.physics_joint_value('demo', 'axle'), 3)
    if count == 200:
        places = io.physics_transforms('demo', 'cubes')
        assert len(places) == 40 and places[3] == 1
        near(places[1], 0.5)
        hit = io.physics_ray('demo', (-0.2, 9, 0), (0, -1, 0))
        assert hit['body'] == ('cubes', 0) and hit['normal'][1] > 0.99
        near(hit['distance'], 8)
        hits = io.physics_ray('demo', [(-0.2, 9, 0), (0, 9, 90)], (0, -1, 0), 50)
        assert hits[0]['body'] == ('cubes', 0) and hits[1] is None
        assert ('cubes', 0) in io.physics_around('demo', (-0.2, 1, 0), 1)
        touching = io.physics_contacts('demo', 'cubes')
        assert touching and all(c['a'] == ('ground', 0) and c['state'] == 'stays' and not c['sensor'] for c in touching)
        assert [c['b'] for c in io.physics_contacts('demo', group='gate')] == [('lift', 0)]
        stats = io.physics_stats('demo')
        assert stats['bodies'] == 13 and not stats['full'] and stats['ms'] > 0
        assert io.physics_unjoin('demo', 'link') and not io.physics_unjoin('demo', 'link')
        assert io.physics_remove('demo', 'balls') and not io.physics_remove('demo', 'balls') and not io.physics_remove('none')
        assert io.physics_world('own', manual=True, gravity=(0, 0, -1), plane=False, precision=2)
        io.physics_spawn('own', 'ball', ('sphere', 1), [(0, 0, 0)])
        for i in range(60):
            io.physics_step('own', 1 / 60)
        near(io.physics_body('own', 'ball')['at'][2], -0.5)
        io.physics_world('yard', manual=True)
        io.physics_spawn('yard', 'ground', ('box', 20, 1, 20), [(0, -0.5, 0)], motion='static')
        io.physics_character('yard', 'hero', (0, 0.9, 0), slope=45)
        refused(io.physics_character, 'yard', 'hero', (0, 1, 0))
        refused(io.physics_walk, 'yard', 'ground')
        for i in range(60):
            io.physics_walk('yard', 'hero', (0, 0, 2))
            io.physics_step('yard', 1 / 60)
        assert io.physics_walk('yard', 'hero', jump=1)
        near(io.physics_body('yard', 'hero')['at'][2], 2)
        io.physics_step('yard', 0.2)
        assert not io.physics_walk('yard', 'hero')
        io.physics_spawn('yard', 'car', ('box', 1.6, 0.7, 4), [(5, 0.8, 0)], mass=1200)
        refused(io.physics_vehicle, 'yard', 'wheels', 'ground', [(-1, 0, 1), (1, 0, 1), (-1, 0, -1), (1, 0, -1)])
        io.physics_vehicle('yard', 'wheels', 'car', [(-0.9, -0.35, 1.3), (0.9, -0.35, 1.3), (-0.9, -0.35, -1.3), (0.9, -0.35, -1.3)], drive='rear')
        refused(io.physics_drive, 'yard', 'car')
        for i in range(120):
            state = io.physics_drive('yard', 'wheels', gas=i >= 60)
            io.physics_step('yard', 1 / 60)
        assert state['speed'] > 1 and state['gear'] == 1 and state['ground'] == 4 and state['rpm'] > 1000
        assert len(io.physics_transforms('yard', 'wheels')) == 32
        assert io.physics_remove('yard', 'wheels') and io.physics_body('yard', 'car')
        io.physics_cloth('yard', 'flag', 2, 1, (0, 9, 9), pins='left', grid=(11, 6), mass=0.2)
        refused(io.physics_cloth, 'yard', 'other', 2, 1, (0, 9, 9), pins='middle')
        refused(io.physics_cloth, 'yard', 'other', 2, 1, (0, 9, 9), pins=[625])
        refused(io.physics_cloth, 'yard', 'other', 2, 1, (0, 9, 9), grid=(1, 5))
        io.physics_balloon('yard', 'balloon', 0.5, (4, 9, 9), mass=0.1, detail=2)
        io.physics_wind('yard', (0, 0, 8))
        for i in range(60):
            io.physics_step('yard', 1 / 60)
        points = io.physics_points('yard', 'flag')
        assert len(points) == 11 * 6 * 3 and abs(points[0] + 1) < 1e-4 and points[10 * 3 + 2] > 9.2
        assert io.physics_body('yard', 'balloon')['at'][2] > 9.5 and io.physics_points('yard', 'car') is None
        io.physics_pin('yard', 'flag', 10, (1, 9.5, 9))
        io.physics_step('yard', 1 / 60)
        assert abs(io.physics_points('yard', 'flag')[10 * 3 + 2] - 9) < 1e-3
        refused(io.physics_pin, 'yard', 'flag', 66)
        assert io.physics_unpin('yard', 'flag', 10) and io.physics_unpin('yard', 'flag') and not io.physics_unpin('yard', 'flag')
        assert io.physics_remove('yard', 'flag') and io.physics_points('yard', 'flag') is None
    if count == 1:
        game = {'level': 3, 'name': 'Zoé', 'map': [[0, 1], [1, 0]]}
        assert io.load('Partie 1') is None and io.load('Partie 1', default=5) == 5 and io.saves() == [] and io.saves('Partie 1') == []
        assert io.save('Partie 1', game, label='début') == 1 and io.save('Partie 1', {'level': 4}) == 2
        assert io.load('Partie 1') == {'level': 4} and io.load('Partie 1', 1) == game and io.load('Partie 1', 9) is None
        assert io.save('Partie 1', [1], version=1, label='refait') == 1 and io.load('Partie 1', version=1) == [1]
        listed = io.saves('Partie 1')
        assert [(s['version'], s['label']) for s in listed] == [(1, 'refait'), (2, '')] and listed[0]['time'] > 1.7e9
        for i in range(5):
            io.save('auto/../x', i, keep=3)
        assert [s['version'] for s in io.saves('auto/../x')] == [3, 4, 5] and io.saves() == ['Partie 1', 'auto/../x']
        assert io.delete_save('Partie 1', 2) and not io.delete_save('Partie 1', 2) and io.load('Partie 1') == [1]
        assert io.delete_save('auto/../x') and io.saves() == ['Partie 1']
        refused(io.save, '', 1)
        refused(io.save, 'x', 1, version=0)
        refused(io.save, 'x', {1, 2})
        assert io.saves('x') == []
    io.write('done', count)
)";
			std::string escaped;
			for (const char c : code)
				escaped += c == '\n' ? std::string("\\n") : std::string(1, c);
			std::string source = text;
			source.replace(source.find("CODE"), 4, escaped);
			CHECK(load(source, loaded) && loaded.groups.size() == 1);
			Channels channels;
			channels.post({ { "running", true } });
			channels.apply();
			Thread thread(*loaded.groups[0].sequence, channels);
			auto run = [&](int steps) {
				for (int i = 0; i < steps; i++)
				{
					thread.tick(0.0);
					channels.apply();
					worlds.step(1.0 / 60.0);
				}
			};
			run(202);
			if (!runtime.error().empty())
				std::printf("%s\n", runtime.error().c_str());
			CHECK(runtime.error().empty() && channels.snapshot()->get("done") == Value(202.0));
			CHECK(!pyscript::bodies_of("demo/cubes").empty() && pyscript::bodies_of("demo/none").empty() && pyscript::bodies_of("demo").empty());
			// not enabled, its worlds stand still
			auto angle = [&] { return *worlds.find("demo")->joint_value("axle"); };
			channels.post({ { "running", false } });
			channels.apply();
			run(1);
			const float still = angle();
			run(5);
			CHECK(angle() == still);
			channels.post({ { "running", true } });
			channels.apply();
			run(5);
			CHECK(angle() != still);
		}
		CHECK(worlds.empty());
		pyscript::set_worlds(nullptr);
		std::filesystem::remove_all(kept);
	}
	std::printf("%s\n", failures ? "Python checks failed" : "Python checks passed");
	return failures ? 1 : 0;
}
