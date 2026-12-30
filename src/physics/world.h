// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A world of rigid bodies, in groups of the same shape, and of soft ones: joints, contacts and searches.
// Metres, seconds, kilograms, newtons and radians; y goes up. The engine behind (Jolt) stays in src/physics/.
// A world belongs to one thread, which step() blocks while the workers compute.

#pragma once
#include "common/skin.h"
#include "common/transform.h"
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace physics
{
	using Vec = std::array<float, 3>;
	using Quat = std::array<float, 4>;				// unit quaternion x, y, z, w

	struct Settings
	{
		Vec gravity{ 0.0f, -9.81f, 0.0f };
		int bodies = 4096;							// at most; the memory of the world follows
		int precision = 1;							// collision steps per 1/60 s
		bool plane = false;							// the bodies only move along x and y, and turn around z
	};

	// The origin of a shape is its centre, that of its points for the last three
	struct Shape
	{
		enum class Kind { Box, Sphere, Capsule, Cylinder, Hull, Mesh, Relief };
		Kind kind = Kind::Box;
		// Box: width, height, depth. Sphere: radius. Capsule and cylinder: radius, whole height, along y.
		// Relief: width, factor of the heights, depth
		Vec size{ 1.0f, 1.0f, 1.0f };
		std::vector<float> points;					// hull and mesh: x, y, z of each; relief: the heights, row after row along x
		std::vector<uint32_t> indices;				// mesh: three per triangle, counter-clockwise seen from outside; empty: the points in order
		int columns = 0;							// relief: heights per row
	};

	// A sensor sees the bodies which cross it, without stopping them. Meshes and reliefs are static.
	enum class Motion { Static, Dynamic, Kinematic, Sensor };

	struct Material
	{
		float mass = 1.0f;							// of each body
		float friction = 0.5f, bounce = 0.0f;
		bool fast = false;							// does not go through thin bodies, however fast; slower to compute
	};

	struct BodyRef
	{
		std::string_view group;						// empty: the world itself, for joints
		int index = 0;								// in the order of spawn()
	};

	struct BodyState
	{
		Vec at{};
		Quat turn{ 0.0f, 0.0f, 0.0f, 1.0f };
		Vec velocity{}, spin{};						// spin: radians per second around each axis
		bool active = false;						// false: at rest, or static
	};

	// What set() imposes. A kinematic body goes to its new place during the next step, pushing the others; any other one jumps
	struct BodyChange
	{
		std::optional<Vec> at;
		std::optional<Quat> turn;
		std::optional<Vec> velocity, spin;
	};

	struct Push { Vec force{}, torque{}, impulse{}; };		// force and torque last until the end of the next step
	struct Force { float force[3] = {}, unused = 0.0f, torque[3] = {}, unused_too = 0.0f; };	// for many bodies; layout of a GPU buffer
	static_assert(sizeof(Force) == 8 * sizeof(float));

	struct Joint
	{
		enum class Kind { Fixed, Point, Hinge, Slider, Distance, Pulley };
		Kind kind = Kind::Point;
		BodyRef a, b;								// b moves nothing when it is the world
		Vec at{};									// in the world, as the bodies are now
		Vec to{};									// distance and pulley: the point of b, `at` being that of a
		std::array<Vec, 2> over{};					// pulley: where the rope turns, on the side of a, then of b
		float ratio = 1.0f;							// pulley: a moves that many times less than b, and pulls as many times more
		Vec axis{ 0.0f, 0.0f, 1.0f };				// hinge and slider
		// Hinge: angles from -pi to pi; slider: positions; both hold 0, the present place. Distance and pulley: lengths, by default the present one
		std::optional<std::array<float, 2>> limits;
		float spring = 0.0f, damping = 0.0f;		// of the limits: frequency in hertz, 0: rigid; 1: no oscillation
		bool collide = false;						// between a and b
	};

	struct Motor
	{
		enum class Mode { Off, Speed, Place };
		Mode mode = Mode::Off;
		float target = 0.0f;						// radians or metres, per second for a speed
		float limit = 0.0f;							// greatest torque or force; 0: none
		float spring = 2.0f, damping = 1.0f;		// how it reaches a place
	};

	// Two bodies which touch, or stopped touching during the last step
	struct Contact
	{
		BodyRef a, b;
		Vec at{};									// one point of the contact
		Vec normal{};								// from a to b
		bool began = false, ended = false;
		bool sensor = false;						// one of them is a sensor
	};

	struct Hit
	{
		BodyRef body;
		float distance = 0.0f;
		Vec at{}, normal{};
	};

	// A capsule which walks: it climbs steps, slides down steep slopes and pushes what is in its way
	struct Character
	{
		float radius = 0.3f, height = 1.8f;			// the whole height, along y
		float mass = 70.0f;							// weighs on what is under its feet
		float strength = 100.0f;					// force it pushes with, in newtons
		float step = 0.4f;							// the highest one it climbs
		float slope = 0.87f;						// the steepest one it stands on, in radians
	};

	// Wheels hung under a dynamic body, which goes towards its z
	struct Vehicle
	{
		enum class Drive { All, Front, Rear };
		BodyRef body;
		std::vector<Vec> wheels;					// centres, from the origin of the body, when it stands still; three or more
		float radius = 0.35f, width = 0.2f;			// of a wheel
		Drive drive = Drive::All;
		float steer = 0.6f;							// greatest angle of the wheels in front of the middle, in radians
		float torque = 0.0f;						// of the engine, in newton metres; 0: from the mass
		float travel = 0.3f;						// of the suspension, in metres
		float suspension = 1.5f;					// its frequency, in hertz: higher is harder
		float grip = 1.0f;							// of the tyres
	};

	// From -1 to 1 for the first two; a turn above 0 goes towards the x of the body
	struct Pedals { float gas = 0.0f, turn = 0.0f, brake = 0.0f, handbrake = 0.0f; };

	struct VehicleState
	{
		float speed = 0.0f;							// metres per second, below 0 backwards
		float rpm = 0.0f;							// of the engine
		int gear = 0;								// -1: reverse, 0: neutral
		int grounded = 0;							// wheels which touch something
	};

	// A surface of points held together by threads: it bends, folds and hangs. The compliances are lengths given per newton
	struct Soft
	{
		std::vector<Vec> points;					// in the world
		std::vector<uint32_t> triangles;			// counter-clockwise seen from the front, the outside when it is closed
		std::vector<std::array<float, 2>> uvs;		// one per corner of the triangles, or none
		std::vector<int> pins;						// the points which hold in place
		float mass = 1.0f;							// of the whole
		float stretch = 0.0f;						// compliance of the threads
		std::optional<float> bend;					// of the folds, in radians per newton metre; none: nothing holds them
		float pressure = 0.0f;						// inside a closed surface, in pascals above the air around, at its first volume
		float friction = 0.5f, bounce = 0.0f;
		float thickness = 0.02f;					// 0 when it is closed
	};
	// `columns` by `rows` points around `at`, row after row from the top left, seen from its front. Before `turn` it hangs along x and
	// y, and its front looks towards -z. `stretch`: how much its weight lengthens it, 0.1 for a tenth; `stiffness`: from 0, silk, to 1, card
	Soft cloth(float width, float height, int columns, int rows, float mass, const Vec& at, const Quat& turn, float stretch, float stiffness, float gravity);
	// `hardness`: how well it keeps its shape under weights near its own; `detail`: from 1 to 5, four times more triangles each
	Soft balloon(float radius, int detail, float mass, const Vec& at, float hardness, float gravity);

	struct Stats
	{
		int bodies = 0, active = 0, contacts = 0;
		double milliseconds = 0.0;					// of the last step
		bool full = false;							// contacts were ignored: too many for `Settings::bodies`
	};

	class World
	{
	public:
		explicit World(const Settings& settings = {});
		~World();
		World(const World&) = delete;
		World& operator=(const World&) = delete;
		const Settings& settings() const;

		// One body per place, with its scale. Returns why it could not, and then makes nothing; empty: done
		std::string spawn(std::string_view group, const Shape& shape, std::span<const Transform> places,
			Motion motion = Motion::Dynamic, const Material& material = {});
		// A group, with the joints and the vehicles of its bodies, or a vehicle, which leaves its body. The names given by contacts and
		// searches no longer hold
		bool remove(std::string_view group);
		bool has(std::string_view group) const;

		// Places of the bodies, in the order of spawn(), or of the wheels of a vehicle, whose axis is their y; valid until the next step or change
		std::span<const Transform> transforms(std::string_view group) const;
		std::optional<BodyState> body(BodyRef body) const;
		bool set(BodyRef body, const BodyChange& change);
		// Dynamic bodies only; `index` -1: the whole group
		bool push(std::string_view group, const Push& push, int index = -1);
		// One force per body, as many as the group has
		bool push(std::string_view group, std::span<const Force> forces);

		// A group of one body, seen by the others, the sensors and the searches, which walk() moves. set() moves it at once, and its
		// velocity throws it. Returns why it could not; empty: done
		std::string add_character(std::string_view name, const Character& character, const Vec& at);
		// The horizontal velocity it walks at, until the next call; `jump`: height of a jump, made at the next step if it is on the ground
		bool walk(std::string_view name, const Vec& velocity, float jump = 0.0f);
		// False in the air and on a slope too steep
		bool on_ground(std::string_view name) const;

		// A group of one body, which body(), set(), push(), the contacts and the searches know; the joints and the vehicles do not.
		// Two soft bodies go through each other. Returns why it could not; empty: done
		std::string add_soft(std::string_view name, const Soft& soft);
		std::optional<Skin> skin(std::string_view name) const;		// valid until the next step or change
		// Holds a point; it goes to `at` during the next step, or stays where it is
		bool pin(std::string_view name, int point, const std::optional<Vec>& at = std::nullopt);
		bool unpin(std::string_view name, int point = -1);			// -1: all of them
		// Velocity of the air around the soft bodies, which it slows down and carries
		bool wind(const Vec& velocity);

		// Returns why it could not; empty: done. The body gets its centre of mass at the height of the wheels
		std::string add_vehicle(std::string_view name, const Vehicle& vehicle);
		// Until the next call. Gas against the present way brakes first
		bool pilot(std::string_view name, const Pedals& pedals);
		std::optional<VehicleState> vehicle(std::string_view name) const;

		// Returns why it could not; empty: done
		std::string join(std::string_view name, const Joint& joint);
		bool unjoin(std::string_view name);
		// Hinges and sliders
		bool drive(std::string_view name, const Motor& motor);
		// The greatest length of a distance or of a pulley, whose rope may then go slack
		bool reel(std::string_view name, float length);
		// Angle or position of a from b, since join(), of a hinge or a slider; length of a distance or a pulley
		std::optional<float> joint_value(std::string_view name) const;

		// Sensors are not seen by the searches
		std::optional<Hit> ray(const Vec& from, const Vec& direction, float distance) const;
		std::vector<BodyRef> around(const Vec& center, float radius) const;

		// Of the last step, always in the same order
		const std::vector<Contact>& contacts() const;
		Stats stats() const;

		void step(double dt);

	private:
		struct Impl;
		std::unique_ptr<Impl> _impl;
	};
}
