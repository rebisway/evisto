// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Console tests of the physics; the exit code is the number of failed checks

#include "physics/world.h"
#include "physics/worlds.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace physics;

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) ++failures, std::printf("%s(%d): %s\n", __FILE__, __LINE__, #condition); } while (false)

static constexpr double tick = 1.0 / 60.0;
static constexpr float pi = 3.14159265f;

static Transform at(float x, float y, float z, float scale = 1.0f) { return { { x, y, z }, scale }; }
static Shape box(float w, float h, float d) { return { Shape::Kind::Box, { w, h, d } }; }
static Shape ball(float radius) { return { Shape::Kind::Sphere, { radius, 0.0f, 0.0f } }; }
static bool near(float a, float b, float margin) { return std::fabs(a - b) <= margin; }
static void run(World& world, double seconds)
{
	for (int i = (int)std::lround(seconds / tick); i > 0; i--)
		world.step(tick);
}
static void ground(World& world) { CHECK(world.spawn("ground", box(100, 1, 100), std::vector{ at(0, -0.5f, 0) }, Motion::Static).empty()); }
static bool touches(const Contact& c, const char* a, const char* b) { return c.a.group == a && c.b.group == b; }

static void test_fall()
{
	World world;
	CHECK(world.spawn("ball", ball(0.5f), std::vector{ at(0, 100, 0) }).empty());
	run(world, 1.0);
	const BodyState ball = *world.body({ "ball" });
	CHECK(near(ball.at[1], 100.0f - 0.5f * 9.81f, 0.2f));
	CHECK(near(ball.velocity[1], -9.81f, 0.3f));
	CHECK(world.transforms("ball")[0].at[1] == ball.at[1]);
	CHECK(world.stats().bodies == 1 && world.stats().active == 1);
}

static void test_pile()
{
	World world;
	ground(world);
	std::vector<Transform> places;
	for (int i = 0; i < 10; i++)
		places.push_back(at(0, 0.5f + i, 0));
	CHECK(world.spawn("pile", box(1, 1, 1), places).empty());
	run(world, 5.0);
	const auto now = world.transforms("pile");
	for (int i = 0; i < 10; i++)
		CHECK(near(now[i].at[0], 0, 0.05f) && near(now[i].at[1], 0.5f + i, 0.1f) && near(now[i].at[2], 0, 0.05f));
	CHECK(world.stats().active == 0);
	// asleep, they still touch
	CHECK(world.contacts().size() == 10);
	CHECK(std::none_of(world.contacts().begin(), world.contacts().end(), [](const Contact& c) { return c.began || c.ended; }));
	CHECK(world.push("pile", Push{}) && (world.step(tick), world.stats().active == 0));
	// what loses its support falls
	CHECK(world.remove("ground") && !world.has("ground") && world.transforms("ground").empty());
	run(world, 0.5);
	CHECK(world.transforms("pile")[0].at[1] < 0.0f);
}

static void test_shapes()
{
	// each one ends at rest at its own height, whatever its scale
	const Shape shapes[] = { box(1, 1, 1), ball(0.5f), { Shape::Kind::Capsule, { 0.25f, 1.0f } }, { Shape::Kind::Cylinder, { 0.5f, 1.0f } },
		{ Shape::Kind::Hull, {}, { -0.5f, -0.5f, -0.5f, 0.5f, -0.5f, -0.5f, 0.5f, -0.5f, 0.5f, -0.5f, -0.5f, 0.5f, 0, 0.5f, 0 } } };
	const float heights[] = { 0.5f, 0.5f, 0.0f, 0.5f, 0.5f };		// the capsule may lie down
	Shape relief{ Shape::Kind::Relief, { 40, 2, 40 }, std::vector<float>(9 * 5, 1.0f) };
	relief.columns = 9;
	const Shape floor{ Shape::Kind::Mesh, {}, { -20, 2, -20, -20, 2, 20, 20, 2, 20, 20, 2, -20 }, { 0, 1, 2, 0, 2, 3 } };
	for (const Shape& support : { relief, floor })
	{
		World world;
		CHECK(world.spawn("support", support, std::vector{ at(0, 0, 0) }, Motion::Static).empty());
		for (int i = 0; i < 5; i++)
			CHECK(world.spawn("s" + std::to_string(i), shapes[i], std::vector{ at(-8, 4, 4.0f * i - 8), at(8, 4, 4.0f * i - 8, 2.0f) }).empty());
		run(world, 3.0);
		for (int i = 0; i < 5; i++)
			for (int k = 0; k < 2; k++)
			{
				const Transform& place = world.transforms("s" + std::to_string(i))[k];
				CHECK(place.scale == k + 1.0f);
				CHECK(i == 2 ? place.at[1] > 2.2f : near(place.at[1], 2.0f + heights[i] * (k + 1), 0.05f));
			}
	}
}

static void test_refusals()
{
	World world(Settings{ .bodies = 3 });
	const std::vector one{ at(0, 0, 0) };
	CHECK(!world.spawn("", ball(1), one).empty());
	CHECK(!world.spawn("a", ball(0), one).empty());
	CHECK(!world.spawn("a", ball(NAN), one).empty());
	CHECK(!world.spawn("a", ball(1), {}).empty());
	CHECK(!world.spawn("a", ball(1), std::vector(4, at(0, 0, 0))).empty());
	CHECK(!world.spawn("a", ball(1), std::vector{ at(0, 0, 0, 0) }).empty());
	CHECK(!world.spawn("a", ball(1), one, Motion::Dynamic, { .mass = 0 }).empty());
	CHECK(!world.spawn("a", { Shape::Kind::Mesh, {}, { 0, 0, 0, 1, 0, 0, 0, 0, 1 } }, one).empty());
	CHECK(!world.spawn("a", { Shape::Kind::Mesh, {}, { 0, 0, 0, 1, 0, 0, 0, 0, 1 }, { 0, 1, 7 } }, one, Motion::Static).empty());
	CHECK(!world.spawn("a", { Shape::Kind::Hull, {}, { 0, 0, 0 } }, one).empty());
	CHECK(!world.spawn("a", { Shape::Kind::Relief, { 1, 1, 1 }, { 0, 0, 0 } }, one, Motion::Static).empty());
	CHECK(world.stats().bodies == 0);
	CHECK(world.spawn("a", ball(1), one).empty() && !world.spawn("a", ball(1), one).empty());
	CHECK(!world.body({ "a", 1 }) && !world.body({ "b", 0 }) && !world.set({ "a", -1 }, {}) && !world.push("a", Push{}, 1));
	CHECK(!world.push("a", std::vector<Force>(2)));
	CHECK(!world.join("j", { .a = { "a" }, .b = { "b" } }).empty() && !world.join("j", { .a = { "a" }, .b = { "a" } }).empty());
	CHECK(!world.join("j", { .kind = Joint::Kind::Hinge, .a = { "a" }, .axis = { 0, 0, 0 } }).empty());
	CHECK(!world.join("j", { .kind = Joint::Kind::Slider, .a = { "a" }, .limits = { { 1, 2 } } }).empty());
	CHECK(!world.unjoin("j") && !world.drive("j", {}) && !world.joint_value("j") && !world.remove("b"));
	world.step(0.0), world.step(-1.0), world.step(NAN);
	CHECK(world.body({ "a" })->at[1] == 0.0f);
}

static void test_push()
{
	World world(Settings{ .gravity = { 0, 0, 0 } });
	CHECK(world.spawn("balls", ball(0.5f), std::vector{ at(0, 0, 0), at(5, 0, 0) }, Motion::Dynamic, { .mass = 2 }).empty());
	for (int i = 0; i < 60; i++)
		world.push("balls", Push{ .force = { 0, 4, 0 } }, 1), world.step(tick);
	CHECK(near(world.body({ "balls", 1 })->velocity[1], 2.0f, 0.1f) && world.body({ "balls", 0 })->velocity[1] == 0.0f);
	world.step(tick);			// the force does not last
	CHECK(near(world.body({ "balls", 1 })->velocity[1], 2.0f, 0.1f));
	world.push("balls", Push{ .impulse = { 6, 0, 0 } });
	world.step(tick);
	CHECK(near(world.body({ "balls", 0 })->velocity[0], 3.0f, 0.05f) && near(world.body({ "balls", 1 })->velocity[0], 3.0f, 0.05f));
	std::vector<Force> forces(2);
	forces[0].force[2] = 120.0f, forces[1].force[2] = NAN;
	CHECK(world.push("balls", forces));
	world.step(tick);
	CHECK(near(world.body({ "balls", 0 })->velocity[2], 1.0f, 0.05f) && world.body({ "balls", 1 })->velocity[2] == 0.0f);
	// a turn follows the right hand around each axis
	for (int axis = 0; axis < 3; axis++)
	{
		BodyChange change{ .turn = Quat{ 0, 0, 0, 1 }, .spin = Vec{} };
		(*change.spin)[axis] = 1.0f;
		CHECK(world.set({ "balls", 0 }, change));
		run(world, 0.5);
		CHECK(near(world.transforms("balls")[0].turn[axis], std::sin(0.25f), 0.01f));
	}
}

static void test_kinematic()
{
	World world;
	CHECK(world.spawn("lift", box(4, 1, 4), std::vector{ at(0, 0, 0) }, Motion::Kinematic).empty());
	CHECK(world.spawn("load", box(1, 1, 1), std::vector{ at(0, 1, 0) }).empty());
	for (int i = 1; i <= 120; i++)
		world.set({ "lift" }, { .at = Vec{ 0, i / 60.0f, 0 } }), world.step(tick);
	CHECK(near(world.body({ "lift" })->at[1], 2.0f, 0.001f) && near(world.body({ "load" })->at[1], 3.0f, 0.1f));
	run(world, 1.0);			// it stays where it was led
	CHECK(near(world.body({ "lift" })->at[1], 2.0f, 0.001f) && near(world.body({ "load" })->at[1], 3.0f, 0.05f));
	CHECK(!world.push("lift", Push{ .force = { 1, 0, 0 } }));
}

static void test_fast()
{
	for (const bool fast : { false, true })
	{
		World world(Settings{ .gravity = { 0, 0, 0 } });
		CHECK(world.spawn("wall", box(0.1f, 10, 10), std::vector{ at(0, 0, 0) }, Motion::Static).empty());
		CHECK(world.spawn("bullet", ball(0.05f), std::vector{ at(-5.2f, 0, 0) }, Motion::Dynamic, { .fast = fast }).empty());
		CHECK(world.set({ "bullet" }, { .velocity = Vec{ 300, 0, 0 } }));
		run(world, 0.2);
		CHECK((world.body({ "bullet" })->at[0] < 0.0f) == fast);
	}
}

static void test_pendulum()
{
	// a point mass at the end of a rod of two metres; period of the exact pendulum: T0 (1 + a^2 / 16 + 11 a^4 / 3072)
	const float length = 2.0f, start = 0.5f;
	World world;
	CHECK(world.spawn("bob", ball(0.05f), std::vector{ at(length * std::sin(start), -length * std::cos(start), 0) }).empty());
	CHECK(world.join("rod", { .kind = Joint::Kind::Hinge, .a = { "bob" } }).empty());
	const double expected = 2.0 * pi * std::sqrt(length / 9.81) * (1.0 + start * start / 16.0 + 11.0 * std::pow(start, 4) / 3072.0);
	std::vector<double> crossings;
	float last = start;
	for (int i = 1; i <= 600; i++)
	{
		world.step(tick);
		const auto& p = world.body({ "bob" })->at;
		CHECK(near(std::hypot(p[0], p[1]), length, 0.01f) && near(p[2], 0, 0.001f));
		const float angle = std::atan2(p[0], -p[1]);
		CHECK(near(*world.joint_value("rod"), angle - start, 0.01f));
		if (last > 0.0f && angle <= 0.0f)
			crossings.push_back((i - 1 + last / (last - angle)) * tick);
		last = angle;
	}
	CHECK(crossings.size() >= 3);
	const double period = (crossings.back() - crossings.front()) / (double)(crossings.size() - 1);
	CHECK(std::fabs(period - expected) < 0.02 * expected);
	CHECK(!world.drive("none", {}) && world.unjoin("rod"));
	run(world, 1.0);
	CHECK(world.body({ "bob" })->at[1] < -length - 1.0f);
}

static void test_joints()
{
	World world(Settings{ .gravity = { 0, 0, 0 } });
	CHECK(world.spawn("base", box(1, 1, 1), std::vector{ at(0, 0, 0) }, Motion::Static).empty());
	const std::vector place{ at(0, 0, 0) };
	// a wheel inside its base: joined, they do not collide
	CHECK(world.spawn("wheel", { Shape::Kind::Cylinder, { 0.4f, 0.2f } }, place).empty());
	CHECK(world.join("axle", { .kind = Joint::Kind::Hinge, .a = { "wheel" }, .b = { "base" }, .axis = { 0, 1, 0 } }).empty());
	CHECK(world.drive("axle", { .mode = Motor::Mode::Speed, .target = 2.0f }));
	run(world, 1.0);
	CHECK(near(world.body({ "wheel" })->spin[1], 2.0f, 0.05f) && near(*world.joint_value("axle"), 2.0f, 0.1f));
	CHECK(world.drive("axle", { .mode = Motor::Mode::Place, .target = -1.0f }));
	run(world, 3.0);
	CHECK(near(*world.joint_value("axle"), -1.0f, 0.02f) && near(world.body({ "wheel" })->at[0], 0, 0.01f));

	CHECK(world.spawn("cart", box(1, 1, 1), std::vector{ at(0, 5, 0) }).empty());
	CHECK(world.join("rail", { .kind = Joint::Kind::Slider, .a = { "cart" }, .at = { 0, 5, 0 }, .axis = { 1, 0, 0 }, .limits = { { -1, 3 } } }).empty());
	world.push("cart", Push{ .impulse = { 5, 5, 5 } });
	run(world, 2.0);
	CHECK(near(*world.joint_value("rail"), 3.0f, 0.05f));
	const Vec cart = world.body({ "cart" })->at;
	CHECK(near(cart[0], 3.0f, 0.05f) && near(cart[1], 5.0f, 0.01f) && near(cart[2], 0.0f, 0.01f));

	CHECK(world.spawn("pair", ball(0.1f), std::vector{ at(10, 0, 0), at(12, 0, 0) }).empty());
	CHECK(world.join("rope", { .kind = Joint::Kind::Distance, .a = { "pair", 0 }, .b = { "pair", 1 }, .at = { 10, 0, 0 }, .to = { 12, 0, 0 } }).empty());
	world.push("pair", Push{ .impulse = { -3, 1, 0 } }, 0);
	run(world, 2.0);
	const auto pair = world.transforms("pair");
	CHECK(near(std::hypot(pair[0].at[0] - pair[1].at[0], pair[0].at[1] - pair[1].at[1]), 2.0f, 0.02f));

	CHECK(world.spawn("weld", box(1, 1, 1), std::vector{ at(20, 0, 0), at(21.5f, 0, 0) }).empty());
	CHECK(world.join("glue", { .kind = Joint::Kind::Fixed, .a = { "weld", 0 }, .b = { "weld", 1 }, .at = { 20.75f, 0, 0 } }).empty());
	world.push("weld", Push{ .impulse = { 0, 3, 0 } }, 0);
	run(world, 1.0);
	const auto weld = world.transforms("weld");
	CHECK(near(std::hypot(weld[0].at[0] - weld[1].at[0], weld[0].at[1] - weld[1].at[1]), 1.5f, 0.02f) && near(weld[0].turn[2], weld[1].turn[2], 0.01f));
	// the joints go with the bodies
	CHECK(world.remove("weld") && !world.unjoin("glue") && world.remove("base") && !world.joint_value("axle"));
	run(world, 0.5);
}

static void test_plane()
{
	World world(Settings{ .plane = true });
	ground(world);
	std::vector<Transform> places;
	for (int i = 0; i < 40; i++)
		places.push_back(at(0.3f * (i % 5), 1.0f + i, 0));
	CHECK(world.spawn("cubes", box(1, 1, 1), places).empty());
	world.push("cubes", Push{ .impulse = { 0.5f, 0, 5 } });
	run(world, 4.0);
	for (const Transform& t : world.transforms("cubes"))
		CHECK(near(t.at[2], 0, 1e-3f) && near(t.turn[0], 0, 1e-3f) && near(t.turn[1], 0, 1e-3f));
}

static void test_contacts()
{
	std::vector<Contact> last;
	for (int turn = 0; turn < 2; turn++)
	{
		World world;
		ground(world);
		CHECK(world.spawn("gate", box(4, 1, 4), std::vector{ at(0, 5, 0) }, Motion::Sensor).empty());
		CHECK(world.spawn("ball", ball(0.25f), std::vector{ at(0, 8, 0) }).empty());
		int entered = 0, left = 0, landed = 0;
		for (int i = 0; i < 300; i++)
		{
			world.step(tick);
			for (const Contact& c : world.contacts())
			{
				if (touches(c, "gate", "ball"))
				{
					CHECK(c.sensor);
					entered += c.began, left += c.ended;
				}
				if (touches(c, "ground", "ball"))
				{
					CHECK(!c.sensor && near(c.normal[1], 1.0f, 0.01f));
					landed += c.began;
				}
			}
		}
		CHECK(entered == 1 && left == 1 && landed == 1);
		CHECK(near(world.body({ "ball" })->at[1], 0.25f, 0.03f));

		std::vector<Transform> places;
		for (int i = 0; i < 500; i++)
			places.push_back(at((float)(i % 5) * 1.1f, 1.0f + i / 25 * 1.1f, (float)(i / 5 % 5) * 1.1f + 10));
		CHECK(world.spawn("heap", box(1, 1, 1), places).empty());
		run(world, 1.0);
		const auto& now = world.contacts();
		if (turn == 0)
		{
			last = now;
			for (Contact& c : last)
				c.a.group = c.a.group == "ground" ? "ground" : c.a.group == "gate" ? "gate" : c.a.group == "ball" ? "ball" : "heap", c.b.group = c.b.group == "heap" ? "heap" : "ball";
		}
		else
			CHECK(now.size() == last.size() && std::equal(now.begin(), now.end(), last.begin(), [](const Contact& a, const Contact& b) {
				return a.a.group == b.a.group && a.a.index == b.a.index && a.b.group == b.b.group && a.b.index == b.b.index && a.at == b.at; }));
	}
}

static void test_searches()
{
	World world;
	ground(world);
	CHECK(world.spawn("posts", box(1, 2, 1), std::vector{ at(0, 1, 0), at(5, 1, 0) }, Motion::Static).empty());
	CHECK(world.spawn("gate", box(1, 5, 5), std::vector{ at(-3, 1, 0) }, Motion::Sensor).empty());
	const auto hit = world.ray({ -10, 1, 0 }, { 2, 0, 0 }, 100);
	CHECK(hit && hit->body.group == "posts" && hit->body.index == 0 && near(hit->distance, 9.5f, 1e-3f) && near(hit->normal[0], -1, 1e-3f) && near(hit->at[0], -0.5f, 1e-3f));
	CHECK(!world.ray({ -10, 1, 0 }, { 1, 0, 0 }, 5) && !world.ray({ 0, 5, 0 }, { 0, 0, 0 }, 5) && !world.ray({ 0, 5, 0 }, { 0, 1, 0 }, 50));
	const auto found = world.around({ 5, 1, 0 }, 1.5f);
	CHECK(found.size() == 2 && found[0].group == "ground" && found[1].group == "posts" && found[1].index == 1);
	CHECK(world.around({ 0, 50, 0 }, 1).empty());
}

static void test_worlds()
{
	Worlds worlds;
	const int one = 0, two = 0;
	bool created = false;
	const std::vector place{ at(0, 10, 0) };
	auto height = [&](const char* name) { return worlds.find(name)->transforms("ball")[0].at[1]; };
	for (const auto& [name, owner, manual] : { std::tuple{ "a", &one, false }, { "b", &two, false }, { "c", &two, true } })
	{
		CHECK(worlds.open(name, {}, owner, created, manual).spawn("ball", ball(0.5f), place).empty());
		CHECK(created);
	}
	CHECK(worlds.open("a", { .gravity = {} }, &two, created).has("ball") && !created && worlds.is_manual("c") && !worlds.is_manual("a"));
	worlds.step(tick);
	CHECK(height("a") < 10.0f && height("b") < 10.0f && height("c") == 10.0f);
	worlds.freeze(&one, true);
	const float before = height("a");
	worlds.step(tick);
	CHECK(height("a") == before && height("b") < before);
	worlds.freeze(&one, false);
	// a push in one leaves the others alone
	worlds.find("b")->push("ball", Push{ .impulse = { 5, 0, 0 } });
	worlds.step(tick);
	CHECK(height("a") < before && worlds.find("a")->transforms("ball")[0].at[0] == 0.0f && worlds.find("b")->transforms("ball")[0].at[0] > 0.0f);
	worlds.release(&two);
	CHECK(worlds.find("a") && !worlds.find("b") && !worlds.find("c"));
	CHECK(worlds.remove("a") && !worlds.remove("a") && worlds.empty());
	// everything goes with the last world, and comes back
	for (int i = 0; i < 20; i++)
	{
		World& world = worlds.open("again", {}, &one, created);
		CHECK(created && world.spawn("ball", ball(0.5f), place).empty());
		worlds.step(tick);
		CHECK(height("again") < 10.0f);
		worlds.clear();
	}
}

static void test_character()
{
	World world;
	ground(world);
	CHECK(world.add_character("hero", {}, { 0, 1.5f, 0 }).empty());
	CHECK(!world.add_character("hero", {}, { 0, 1.5f, 0 }).empty() && !world.add_character("flat", { 0.5f, 0.8f }, { 5, 1, 0 }).empty());
	CHECK(!world.on_ground("hero") && !world.walk("ground", {}) && !world.walk("hero", { NAN, 0, 0 }));
	auto hero = [&] { return *world.body({ "hero" }); };
	run(world, 1.0);
	CHECK(world.on_ground("hero") && near(hero().at[1], 0.92f, 0.03f));

	// walks at the speed asked, then stops at once
	CHECK(world.walk("hero", { 3, 0, 0 }));
	run(world, 1.0);
	CHECK(near(hero().at[0], 3, 0.1f) && near(hero().velocity[0], 3, 0.05f) && world.transforms("hero")[0].at[0] == hero().at[0]);
	world.walk("hero", {});
	run(world, 0.5);
	CHECK(near(hero().at[0], 3, 0.1f));

	// jumps as high as asked, once
	const float feet = hero().at[1];
	world.walk("hero", {}, 1.2f), world.walk("hero", {});
	float top = 0.0f;
	for (int i = 0; i < 90; i++)
		world.step(tick), top = std::max(top, hero().at[1]);
	CHECK(near(top - feet, 1.2f, 0.1f) && world.on_ground("hero"));

	// five steps of 0.3 m, then a wall
	std::vector<Transform> stairs;
	for (int i = 0; i < 5; i++)
		stairs.push_back(at(5.5f + 0.5f * i + 5, 0.3f * i - 0.35f, 0));
	CHECK(world.spawn("stairs", box(10, 1.3f, 4), stairs, Motion::Static).empty());
	CHECK(world.spawn("wall", box(1, 3, 4), std::vector{ at(11, 3, 0) }, Motion::Static).empty());
	world.walk("hero", { 2, 0, 0 });
	run(world, 5.0);
	CHECK(near(hero().at[1], 1.5f + 0.92f, 0.05f) && near(hero().at[0], 10.2f, 0.1f));

	// a slope: 30 degrees is climbed, 60 is not
	for (const float angle : { 30.0f, 60.0f })
	{
		const float half = angle * pi / 360.0f;
		World hill;
		ground(hill);
		Transform place = at(10, 0, 0);
		place.turn[2] = std::sin(half), place.turn[3] = std::cos(half);
		CHECK(hill.spawn("slope", box(16, 0.2f, 6), std::vector{ place }, Motion::Static).empty());
		CHECK(hill.add_character("hero", {}, { 7, 1, 0 }).empty());
		if (angle > 45.0f)
			CHECK(hill.set({ "hero" }, { .at = Vec{ 11, 5, 0 } }));
		run(hill, 0.2);
		hill.walk("hero", { 2, 0, 0 });
		run(hill, 3.0);
		CHECK(angle < 45.0f ? hill.body({ "hero" })->at[1] > 2.0f : hill.body({ "hero" })->at[1] < 1.2f);
	}
}

// What the others do to a character, and it to them
static void test_character_around()
{
	World world;
	ground(world);
	CHECK(world.add_character("hero", {}, { 0, 0.92f, 0 }).empty());
	CHECK(world.spawn("crate", box(1, 1, 1), std::vector{ at(2, 0.5f, 0) }, Motion::Dynamic, { 5.0f }).empty());
	CHECK(world.spawn("coin", ball(0.3f), std::vector{ at(-2, 1, 0) }, Motion::Sensor).empty());
	CHECK(world.spawn("lift", box(2, 0.2f, 2), std::vector{ at(-6, 0.1f, 0) }, Motion::Kinematic).empty());
	world.walk("hero", { 2, 0, 0 });
	run(world, 2.0);
	CHECK(world.body({ "crate" })->at[0] > 2.8f);
	CHECK(world.ray({ 0, 1, -5 }, { 0, 0, 1 }, 3) == std::nullopt && world.around(world.body({ "hero" })->at, 0.2f).size() == 1);

	world.walk("hero", { -2, 0, 0 });
	bool seen = false;
	while (world.body({ "hero" })->at[0] > -6.0f && world.on_ground("hero"))
	{
		world.step(tick);
		for (const Contact& c : world.contacts())
			seen |= c.sensor && c.began && (touches(c, "hero", "coin") || touches(c, "coin", "hero"));
	}
	CHECK(seen);
	// carried up and sideways
	world.walk("hero", {});
	for (int i = 1; i <= 120; i++)
	{
		world.set({ "lift" }, { .at = Vec{ -6 - i / 60.0f, 0.1f + i / 60.0f, 0 } });
		world.step(tick);
	}
	CHECK(world.on_ground("hero") && near(world.body({ "hero" })->at[1], 3.12f, 0.1f) && near(world.body({ "hero" })->at[0], -8, 0.15f));
	// thrown
	CHECK(world.set({ "hero" }, { .velocity = Vec{ 0, 10, 0 } }));
	run(world, 0.5);
	CHECK(world.body({ "hero" })->at[1] > 6.0f);
	CHECK(world.remove("hero") && !world.has("hero") && !world.walk("hero", {}));
	world.step(tick);

	Settings settings;
	settings.plane = true;
	World flat(settings);
	ground(flat);
	CHECK(flat.add_character("hero", {}, { 0, 1, 2 }).empty() && flat.walk("hero", { 1, 0, 5 }));
	run(flat, 1.0);
	CHECK(flat.body({ "hero" })->at[2] == 2.0f && near(flat.body({ "hero" })->at[0], 1, 0.1f));
}

static std::vector<Vec> four_wheels(float x, float y, float z) { return { { -x, y, z }, { x, y, z }, { -x, y, -z }, { x, y, -z } }; }

static void test_vehicle()
{
	// a car, a truck, a toy
	struct Model { float w, h, l, mass, radius; };
	for (const Model m : { Model{ 1.8f, 0.8f, 4.0f, 1500, 0.35f }, Model{ 2.4f, 2.0f, 7.0f, 9000, 0.5f }, Model{ 1.8f, 0.6f, 3.6f, 1, 0.35f } })
	{
		World world;
		CHECK(world.spawn("ground", box(1000, 1, 1000), std::vector{ at(0, -0.5f, 0) }, Motion::Static).empty());
		const float low = -0.5f * m.h, rest = m.radius - low;		// height of the body when it stands on its wheels
		CHECK(world.spawn("car", box(m.w, m.h, m.l), std::vector{ at(0, rest, 0) }, Motion::Dynamic, { m.mass }).empty());
		Vehicle vehicle;
		vehicle.body = { "car" }, vehicle.radius = m.radius, vehicle.wheels = four_wheels(0.5f * m.w, low, 0.35f * m.l);
		CHECK(world.add_vehicle("wheels", vehicle).empty());
		CHECK(!world.add_vehicle("other", vehicle).empty() && !world.spawn("wheels", ball(1), std::vector{ at(9, 9, 9) }).empty());
		auto car = [&] { return *world.body({ "car" }); };
		auto state = [&] { return *world.vehicle("wheels"); };
		run(world, 3.0);
		CHECK(near(car().at[1], rest, 0.08f) && near(car().at[0], 0, 0.02f) && near(car().at[2], 0, 0.02f) && state().grounded == 4);
		CHECK(world.transforms("wheels").size() == 4 && near(world.transforms("wheels")[1].at[1], m.radius, 0.02f));
		CHECK(near(world.transforms("wheels")[1].at[0], 0.5f * m.w, 0.03f));
		run(world, 3.0);
		CHECK(!car().active);

		// straight ahead, then a stop
		CHECK(world.pilot("wheels", { 1.0f }));
		run(world, 5.0);
		std::printf("vehicle of %.0f kg: %.1f m/s after 5 s, gear %d, %.0f rpm, %.2f m aside\n", m.mass, state().speed, state().gear, state().rpm, car().at[0]);
		CHECK(state().speed > 12.0f && car().at[2] > 25.0f && near(car().at[0], 0, 0.5f) && state().gear >= 1);
		world.pilot("wheels", { 0, 0, 1 });
		run(world, 6.0);
		CHECK(near(state().speed, 0, 0.2f));

		// a bend at full speed towards x, on its wheels
		world.pilot("wheels", { 1.0f });
		run(world, 4.0);
		const float x = car().at[0];
		world.pilot("wheels", { 1.0f, 1.0f });
		run(world, 1.5);
		CHECK(car().at[0] > x + 1.0f);
		float up = 1.0f;
		for (int i = 0; i < 300; i++)
		{
			world.step(tick);
			const Quat q = car().turn;
			up = std::min(up, 1.0f - 2.0f * (q[0] * q[0] + q[2] * q[2]));
		}
		CHECK(up > 0.9f);

		// backwards: brakes first
		world.pilot("wheels", { -1.0f });
		run(world, 12.0);
		CHECK(state().speed < -2.0f && state().gear == -1);
		CHECK(world.remove("wheels") && world.has("car") && !world.pilot("wheels", {}));
		run(world, 0.5);
		CHECK(world.add_vehicle("wheels", vehicle).empty() && world.remove("car") && !world.has("wheels"));
		world.step(tick);
	}

	World world;
	ground(world);
	CHECK(world.spawn("car", box(2, 1, 4), std::vector{ at(0, 1, 0) }, Motion::Dynamic, { 1000 }).empty());
	Vehicle vehicle;
	vehicle.body = { "ground" }, vehicle.wheels = four_wheels(1, -0.5f, 1.4f);
	CHECK(!world.add_vehicle("wheels", vehicle).empty());
	vehicle.body = { "car" }, vehicle.wheels.resize(2);
	CHECK(!world.add_vehicle("wheels", vehicle).empty());
	vehicle.wheels = four_wheels(1, -0.5f, 0);
	CHECK(!world.add_vehicle("wheels", vehicle).empty());
	// up a ramp, on the rear wheels, through a sensor
	Transform ramp = at(0, 0, 20);
	ramp.turn[0] = -std::sin(0.125f), ramp.turn[3] = std::cos(0.125f);
	CHECK(world.spawn("ramp", box(6, 0.4f, 20), std::vector{ ramp }, Motion::Static).empty());
	CHECK(world.spawn("gate", box(6, 3, 0.2f), std::vector{ at(0, 1.5f, 5) }, Motion::Sensor).empty());
	vehicle.wheels = four_wheels(1, -0.5f, 1.4f), vehicle.drive = Vehicle::Drive::Rear;
	CHECK(world.add_vehicle("wheels", vehicle).empty());
	world.pilot("wheels", { 0.7f });
	float top = 0.0f;
	for (int i = 0; i < 300; i++)
		world.step(tick), top = std::max(top, world.body({ "car" })->at[1]);
	CHECK(top > 3.0f);
}

static void test_many()
{
	World world(Settings{ .bodies = 10001 });
	ground(world);
	std::vector<Transform> places;
	for (int i = 0; i < 10000; i++)
		places.push_back(at((float)(i % 25) * 1.2f - 15, 1.0f + i / 625 * 1.2f, (float)(i / 25 % 25) * 1.2f - 15));
	CHECK(world.spawn("cubes", box(1, 1, 1), places).empty());
	std::vector<double> times;
	bool full = false;
	int most = 0;
	for (int i = 0; i < 180; i++)
	{
		world.step(tick);
		const Stats stats = world.stats();
		times.push_back(stats.milliseconds), full |= stats.full, most = std::max(most, stats.contacts);
	}
	std::sort(times.begin(), times.end());
	std::printf("10000 cubes: %.1f ms per step (median), %.1f at most, %d contacts\n", times[times.size() / 2], times.back(), most);
	CHECK(!full && world.stats().bodies == 10001);
	const auto now = world.transforms("cubes");
	CHECK(std::all_of(now.begin(), now.end(), [](const Transform& t) { return t.at[1] > 0.3f; }));
}

// The box around a soft body: lowest then highest corner
static std::array<Vec, 2> bounds(const World& world, const char* name)
{
	const Skin skin = *world.skin(name);
	std::array<Vec, 2> out{ skin.points[0], skin.points[0] };
	for (const Vec& p : skin.points)
		for (int k = 0; k < 3; k++)
			out[0][k] = std::min(out[0][k], p[k]), out[1][k] = std::max(out[1][k], p[k]);
	return out;
}

static Soft hung(const Vec& at_center, float stretch = 0.0f, float stiffness = 0.0f, const Quat& turn = { 0, 0, 0, 1 })
{
	return cloth(2, 1, 21, 11, 0.4f, at_center, turn, stretch, stiffness, 9.81f);
}

static void test_cloth()
{
	const Quat flat{ std::sqrt(0.5f), 0, 0, std::sqrt(0.5f) };
	World world;
	ground(world);
	Soft curtain = hung({ 0, 3, 0 });
	for (int i = 0; i < 21; i++)
		curtain.pins.push_back(i);
	CHECK(curtain.points.size() == 231 && near(curtain.points[0][0], -1, 1e-4f) && near(curtain.points[0][1], 3.5f, 1e-4f));
	CHECK(world.add_soft("curtain", curtain).empty() && !world.add_soft("curtain", curtain).empty());
	run(world, 3.0);
	auto box_of = [&](const char* name) { return bounds(world, name); };
	std::printf("curtain of 1 m: %.3f m\n", box_of("curtain")[1][1] - box_of("curtain")[0][1]);
	CHECK(near(box_of("curtain")[1][1], 3.5f, 1e-3f) && near(box_of("curtain")[0][1], 2.5f, 0.03f));

	// the wind pushes it, seen from both sides, and it hangs again after
	CHECK(world.wind({ 0, 0, 6 }));
	run(world, 2.0);
	CHECK(box_of("curtain")[1][2] > 0.2f && near(box_of("curtain")[0][2], 0, 0.1f));
	world.wind({ 0, 0, -6 });
	run(world, 2.0);
	CHECK(box_of("curtain")[0][2] < -0.2f);
	world.wind({});
	run(world, 20.0);
	CHECK(near(box_of("curtain")[0][1], 2.5f, 0.03f) && !world.body({ "curtain" })->active);
	const auto hit = world.ray({ 0.33f, 3.02f, -5 }, { 0, 0, 1 }, 20);
	CHECK(hit && hit->body.group == "curtain" && world.ray({ 0.33f, 3.02f, 5 }, { 0, 0, -1 }, 20) && world.around({ 0, 3, 0 }, 0.3f).size() == 1);

	// a pin leads its point
	CHECK(world.pin("curtain", 0, Vec{ -1, 3.5f, 0.5f }) && !world.pin("curtain", 231));
	world.step(tick);
	CHECK(near(world.skin("curtain")->points[0][2], 0.5f, 1e-3f));
	run(world, 1.0);
	CHECK(near(world.skin("curtain")->points[0][2], 0.5f, 1e-3f) && near(world.skin("curtain")->points[20][2], 0, 1e-3f));
	CHECK(world.set({ "curtain" }, { Vec{ 5, 3, 0 } }));
	run(world, 1.0);
	CHECK(near(world.body({ "curtain" })->at[0], 5, 0.1f));

	// it falls, and lies on the ground
	CHECK(world.unpin("curtain") && !world.unpin("curtain"));
	run(world, 5.0);
	CHECK(box_of("curtain")[0][1] > -0.02f && box_of("curtain")[1][1] < 0.6f);

	// a more elastic one is longer
	Soft elastic = hung({ 0, 3, 5 }, 0.2f);
	elastic.pins = curtain.pins;
	CHECK(world.add_soft("elastic", elastic).empty());
	run(world, 5.0);
	std::printf("elastic of 1 m: %.3f m\n", box_of("elastic")[1][1] - box_of("elastic")[0][1]);
	CHECK(near(box_of("elastic")[0][1], 2.3f, 0.12f));

	// over a crate it hangs around, card stays flatter than silk
	float ends[2];
	for (const float stiffness : { 0.0f, 1.0f })
	{
		const float x = 20.0f + 10.0f * stiffness;
		const std::string crate = "crate" + std::to_string(stiffness), sheet = "sheet" + std::to_string(stiffness);
		CHECK(world.spawn(crate, box(0.8f, 1, 0.8f), std::vector{ at(x, 0.5f, 0) }, Motion::Static).empty());
		CHECK(world.add_soft(sheet, hung({ x, 1.3f, 0 }, 0.0f, stiffness, flat)).empty());
		run(world, 3.0);
		CHECK(box_of(sheet.c_str())[1][1] > 1.0f);
		ends[(int)stiffness] = box_of(sheet.c_str())[0][1];
		bool touched = false;
		for (const Contact& c : world.contacts())
			touched |= (c.a.group == sheet && c.b.group == crate) || (c.b.group == sheet && c.a.group == crate);
		CHECK(touched);
	}
	std::printf("ends of a sheet over a crate: silk %.2f, card %.2f\n", ends[0], ends[1]);
	CHECK(ends[0] < 0.7f && ends[1] > ends[0] + 0.1f);

	// a net held by its corners stops a ball, and a sensor sees the net
	Soft net = hung({ 50, 2, 0 }, 0.0f, 0.0f, flat);
	net.pins = { 0, 20, 210, 230 };
	CHECK(world.spawn("eye", box(4, 1, 4), std::vector{ at(50, 2, 0) }, Motion::Sensor).empty());
	CHECK(world.add_soft("net", net).empty() && world.spawn("ball", ball(0.3f), std::vector{ at(50, 3, 0) }, Motion::Dynamic, { 0.5f }).empty());
	run(world, 2.0);
	CHECK(world.body({ "ball" })->at[1] > 1.2f && near(world.body({ "ball" })->at[0], 50, 0.3f));
	bool seen = false;
	for (const Contact& c : world.contacts())
		seen |= c.sensor && (c.a.group == "net" || c.b.group == "net");
	CHECK(seen);

	// a character goes through a curtain, and pushes it
	Soft door = hung({ -30, 1, 0 });
	door.pins = curtain.pins;
	CHECK(world.add_soft("door", door).empty() && world.add_character("hero", {}, { -30, 0.9f, -2 }).empty());
	world.walk("hero", { 0, 0, 2 });
	float pushed = 0.0f;
	for (int i = 0; i < 120; i++)
		world.step(tick), pushed = std::max(pushed, box_of("door")[1][2]);
	CHECK(world.body({ "hero" })->at[2] > 1.7f && pushed > 0.15f);

	Joint joint;
	joint.a = { "ball" }, joint.b = { "net" };
	CHECK(!world.join("no", joint).empty());
	CHECK(world.remove("net") && !world.skin("net") && !world.pin("net", 0));
	run(world, 1.0);
	CHECK(world.body({ "ball" })->at[1] < 0.35f);
	Soft bad = hung({ 0, 9, 9 });
	bad.triangles[0] = 231;
	CHECK(!world.add_soft("bad", bad).empty());
	Settings plane;
	plane.plane = true;
	CHECK(!World(plane).add_soft("curtain", curtain).empty());
}

static void test_balloon()
{
	for (const float mass : { 0.05f, 5.0f })
	{
		World world;
		ground(world);
		CHECK(world.add_soft("balloon", balloon(0.5f, 3, mass, { 0, 2, 0 }, 1.0f, 9.81f)).empty());
		CHECK(near(bounds(world, "balloon")[0][1], 1.5f, 0.01f) && world.skin("balloon")->uvs.size() == world.skin("balloon")->triangles.size());
		float bounced = 0.0f;
		for (int i = 0; i < 600; i++)
		{
			world.step(tick);
			if (i > 50)
				bounced = std::max(bounced, world.body({ "balloon" })->velocity[1]);
		}
		const auto [low, high] = bounds(world, "balloon");
		std::printf("balloon of %.2f kg: %.2f m high, %.2f m wide, goes up again at %.2f m/s\n", mass, high[1] - low[1], high[0] - low[0], bounced);
		CHECK(low[1] > -0.02f && high[1] - low[1] > 0.8f && high[1] - low[1] < 1.02f && near(high[0] - low[0], 1, 0.12f));
		CHECK(world.push("balloon", { {}, {}, { mass * 2.0f, 0, 0 } }));
		world.step(tick);
		CHECK(world.body({ "balloon" })->velocity[0] > 1.0f);
	}
}

// A rope over two wheels: the heavy side goes down and lifts the other; reeled in, it lifts both. A tackle doubles the pull
static void test_pulley()
{
	World world;
	CHECK(world.spawn("light", box(1, 1, 1), std::vector{ at(-2, 3, 0) }, Motion::Dynamic, { .mass = 10.0f }).empty());
	CHECK(world.spawn("heavy", box(1, 1, 1), std::vector{ at(2, 3, 0) }, Motion::Dynamic, { .mass = 15.0f }).empty());
	const Joint rope{ .kind = Joint::Kind::Pulley, .a = { "light" }, .b = { "heavy" }, .at = { -2, 3, 0 }, .to = { 2, 3, 0 },
		.over = { { { -2, 10, 0 }, { 2, 10, 0 } } } };
	Joint wrong = rope;
	wrong.ratio = 0.0f;
	CHECK(!world.join("rope", wrong).empty());
	CHECK(world.join("rope", rope).empty() && near(*world.joint_value("rope"), 14.0f, 0.01f));
	run(world, 1.0);
	const float up = world.body({ "light" })->at[1] - 3.0f, down = 3.0f - world.body({ "heavy" })->at[1];
	// half of (15 - 10) / (15 + 10) g
	CHECK(near(up, 0.98f, 0.06f) && near(up, down, 0.03f));
	CHECK(!world.reel("rope", -1.0f) && !world.reel("none", 1.0f));

	World winch;
	CHECK(winch.spawn("load", box(1, 1, 1), std::vector{ at(0, 0, 0) }, Motion::Dynamic, { .mass = 100.0f }).empty());
	CHECK(winch.join("cable", { .kind = Joint::Kind::Distance, .a = { "load" }, .at = { 0, 0, 0 }, .to = { 0, 8, 0 } }).empty());
	for (int i = 0; i < 240; i++)
	{
		CHECK(winch.reel("cable", 8.0f - 4.0f * (float)(i + 1) / 240.0f));
		winch.step(tick);
	}
	CHECK(near(winch.body({ "load" })->at[1], 4.0f, 0.05f) && near(*winch.joint_value("cable"), 4.0f, 0.05f));
}

int main()
{
	test_fall();
	test_pile();
	test_shapes();
	test_refusals();
	test_push();
	test_kinematic();
	test_fast();
	test_pendulum();
	test_joints();
	test_pulley();
	test_plane();
	test_contacts();
	test_searches();
	test_worlds();
	test_character();
	test_character_around();
	test_vehicle();
	test_cloth();
	test_balloon();
	test_many();
	std::printf(failures ? "%d failed\n" : "all passed\n", failures);
	return failures;
}
