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
	test_plane();
	test_contacts();
	test_searches();
	test_worlds();
	test_many();
	std::printf(failures ? "%d failed\n" : "all passed\n", failures);
	return failures;
}
