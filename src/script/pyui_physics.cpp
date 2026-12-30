// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/pyui_physics.h"

#ifdef EVISTO_PYTHON
#include "physics/world.h"
#include "physics/worlds.h"
#include "script/python_values.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace pyscript
{
	using physics::BodyRef;
	using physics::Vec;
	using physics::World;

	namespace
	{
		physics::Worlds* g_worlds = nullptr;
		const void* g_owner = nullptr;
		const GpuLink* g_gpu = nullptr;

		#define KEYWORDS(f) (PyCFunction)(void (*)(void))f, METH_VARARGS | METH_KEYWORDS

		PyObject* fail(const std::string& why) { return value_error(why.c_str()); }
		bool given(PyObject* o) { return o && !is_none(o); }

		World* find_world(const char* name) { return g_worlds ? g_worlds->find(name) : nullptr; }
		// The same, with an exception when there is none
		World* need_world(const char* name)
		{
			World* world = find_world(name);
			if (!world)
				fail("unknown physics world: " + std::string(name));
			return world;
		}
		PyObject* unknown_body(const char* group, int index) { return fail("unknown body: " + std::string(group) + "[" + std::to_string(index) + "]"); }

		bool read_vec(PyObject* o, Vec& out) { return !given(o) || read_floats_into(o, out.data(), 3, 3); }
		bool read_vec(PyObject* o, std::optional<Vec>& out) { return !given(o) || read_floats_into(o, out.emplace().data(), 3, 3); }

		const char* text_of(PyObject* o) { return o && PyUnicode_Check(o) ? PyUnicode_AsUTF8AndSize(o, nullptr) : nullptr; }

		// "group", or ("group", index). The text lives as long as the object
		bool read_body(PyObject* o, BodyRef& out)
		{
			if (!given(o))
				return true;
			const char* name = text_of(o);
			int index = 0;
			if (!name && !(PyTuple_Check(o) && PyArg_ParseTuple(o, "si", &name, &index)))
			{
				PyErr_Clear();
				value_error("a body is \"group\" or (\"group\", index)");
				return false;
			}
			out = { name, index };
			return true;
		}

		PyObject* to_python(const Vec& v) { return Py_BuildValue("(ddd)", v[0], v[1], v[2]); }
		PyObject* to_python(BodyRef body) { return Py_BuildValue("(Ni)", PyUnicode_FromStringAndSize(body.group.data(), (Py_ssize_t)body.group.size()), body.index); }

		// A list whose items `make` returns; null with an exception
		template<class Items, class Make> PyObject* list_of(const Items& items, Make&& make)
		{
			PyObject* list = PyList_New(0);
			for (const auto& item : items)
			{
				PyObject* made = list ? make(item) : nullptr;
				if (!made || PyList_Append(list, made) < 0)
					Py_CLEAR(list);
				Py_XDECREF(made);
				if (!list)
					break;
			}
			return list;
		}

		// Points as a float buffer, or a sequence of (x, y, z)
		bool read_points(PyObject* o, std::vector<float>& out)
		{
			if (PyObject_CheckBuffer(o))
				return read_float_buffer(o, out, 3, "points is a buffer of 32-bit floats, 3 per point");
			const Py_ssize_t n = PySequence_Size(o);
			for (Py_ssize_t i = 0; i < n; i++)
			{
				float point[3];
				PyObject* item = PySequence_GetItem(o, i);
				const bool ok = item && read_floats_into(item, point, 3, 3);
				Py_XDECREF(item);
				if (!ok)
					return false;
				out.insert(out.end(), point, point + 3);
			}
			return n >= 0;
		}

		// ("box", width, height, depth), ("sphere", radius), ("capsule", radius, height), ("cylinder", radius, height),
		// ("hull", points), ("mesh", points, indices), ("relief", width, height, depth, columns, heights)
		bool read_shape(PyObject* o, physics::Shape& shape)
		{
			using Kind = physics::Shape::Kind;
			auto refuse = [](const char* why) {
				PyErr_Clear();
				value_error(why);
				return false;
			};
			const char* name = PyTuple_Check(o) && PyTuple_Size(o) > 0 ? text_of(PyTuple_GetItem(o, 0)) : nullptr;
			if (!name)
				return refuse("a shape is a tuple: (\"box\", width, height, depth), (\"sphere\", radius)...");
			const std::string kind = name;
			Vec& size = shape.size;
			if (kind == "box")
				return PyArg_ParseTuple(o, "sfff", &name, &size[0], &size[1], &size[2]) || refuse("(\"box\", width, height, depth)");
			shape.kind = Kind::Sphere;
			if (kind == "sphere")
				return PyArg_ParseTuple(o, "sf", &name, &size[0]) || refuse("(\"sphere\", radius)");
			if (kind == "capsule" || kind == "cylinder")
			{
				shape.kind = kind == "capsule" ? Kind::Capsule : Kind::Cylinder;
				return PyArg_ParseTuple(o, "sff", &name, &size[0], &size[1]) || refuse("(\"capsule\" or \"cylinder\", radius, height)");
			}
			PyObject* points = nullptr;
			PyObject* indices = nullptr;
			if (kind == "hull")
			{
				shape.kind = Kind::Hull;
				return PyArg_ParseTuple(o, "sO", &name, &points) ? read_points(points, shape.points) : refuse("(\"hull\", points)");
			}
			if (kind == "relief")
			{
				shape.kind = Kind::Relief;
				if (!PyArg_ParseTuple(o, "sfffiO", &name, &size[0], &size[1], &size[2], &shape.columns, &points))
					return refuse("(\"relief\", width, height, depth, columns, heights)");
				if (PyObject_CheckBuffer(points))
					return read_float_buffer(points, shape.points, 1, "heights is a buffer of 32-bit floats");
				std::vector<double> heights;
				if (!read_numbers(points, heights))
					return false;
				shape.points.assign(heights.begin(), heights.end());
				return true;
			}
			if (kind != "mesh")
				return refuse("a shape is a \"box\", \"sphere\", \"capsule\", \"cylinder\", \"hull\", \"mesh\" or \"relief\"");
			shape.kind = Kind::Mesh;
			if (!PyArg_ParseTuple(o, "sO|O", &name, &points, &indices))
				return refuse("(\"mesh\", points, indices)");
			if (!read_points(points, shape.points))
				return false;
			if (!given(indices))
				return true;
			std::vector<double> numbers;
			if (!read_numbers(indices, numbers))
				return false;
			for (const double v : numbers)
				if (!(v >= 0.0 && v < 4294967296.0))
					return refuse("an index is 0 or more");
			shape.indices.assign(numbers.begin(), numbers.end());
			return true;
		}

		// A buffer of 8 floats per body, or a sequence of (x, y, z), (x, y, z, scale) or (x, y, z, scale, qx, qy, qz, qw)
		bool read_places(PyObject* o, std::vector<Transform>& out)
		{
			if (PyObject_CheckBuffer(o))
			{
				std::vector<float> floats;
				if (!read_float_buffer(o, floats, 8, "places is a buffer of 32-bit floats, 8 per body: x, y, z, scale, then a quaternion x, y, z, w"))
					return false;
				out.resize(floats.size() / 8);
				if (!out.empty())
					std::memcpy(out.data(), floats.data(), floats.size() * sizeof(float));
				return true;
			}
			const Py_ssize_t n = PySequence_Size(o);
			for (Py_ssize_t i = 0; i < n; i++)
			{
				float place[8] = { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f };
				PyObject* item = PySequence_GetItem(o, i);
				const bool ok = item && read_floats_into(item, place, 3, 8);
				Py_XDECREF(item);
				if (!ok)
					return false;
				std::memcpy(&out.emplace_back(), place, sizeof(place));
			}
			return n >= 0;
		}

		PyObject* physics_world(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "name", "gravity", "bodies", "plane", "manual", "precision", nullptr };
			const char* name;
			PyObject* gravity = nullptr;
			int plane = 0, manual = 0;
			physics::Settings settings;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|Oippi", (char**)keywords, &name, &gravity, &settings.bodies, &plane, &manual, &settings.precision)
				|| !read_vec(gravity, settings.gravity))
				return nullptr;
			if (!g_worlds)
				return value_error("the physics is not available here");
			if (!*name || std::strchr(name, '/'))
				return value_error("the name of a world is a text without \"/\"");
			if (settings.bodies < 1 || settings.bodies > 1000000)
				return value_error("bodies goes from 1 to 1000000");
			settings.plane = plane != 0;
			bool created = false;
			g_worlds->open(name, settings, g_owner, created, manual != 0);
			return PyBool_FromLong(created);
		}

		PyObject* physics_spawn(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "group", "shape", "places", "motion", "mass", "friction", "bounce", "fast", nullptr };
			const char *name, *group, *motion = "dynamic";
			PyObject *shape_obj, *places_obj;
			physics::Material material;
			int fast = 0;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssOO|sfffp", (char**)keywords, &name, &group, &shape_obj, &places_obj, &motion, &material.mass,
				&material.friction, &material.bounce, &fast))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			material.fast = fast != 0;
			const char* const motions[] = { "static", "dynamic", "kinematic", "sensor" };		// in the order of physics::Motion
			const auto found = std::find_if(std::begin(motions), std::end(motions), [motion](const char* m) { return std::strcmp(m, motion) == 0; });
			if (found == std::end(motions))
				return value_error("motion is \"static\", \"dynamic\", \"kinematic\" or \"sensor\"");
			physics::Shape shape;
			std::vector<Transform> places;
			if (!read_shape(shape_obj, shape) || !read_places(places_obj, places))
				return nullptr;
			const std::string error = world->spawn(group, shape, places, (physics::Motion)(found - std::begin(motions)), material);
			return error.empty() ? none() : fail(error);
		}

		PyObject* physics_remove(PyObject*, PyObject* args)
		{
			const char *name, *group = nullptr;
			if (!PyArg_ParseTuple(args, "s|z", &name, &group))
				return nullptr;
			World* world = find_world(name);
			return PyBool_FromLong(world && (group ? world->remove(group) : g_worlds->remove(name)));
		}

		PyObject* physics_body(PyObject*, PyObject* args)
		{
			const char *name, *group;
			int index = 0;
			if (!PyArg_ParseTuple(args, "ss|i", &name, &group, &index))
				return nullptr;
			const World* world = find_world(name);
			const auto body = world ? world->body({ group, index }) : std::nullopt;
			if (!body)
				return none();
			return Py_BuildValue("{sNs(dddd)sNsNsN}", "at", to_python(body->at), "turn", body->turn[0], body->turn[1], body->turn[2], body->turn[3],
				"velocity", to_python(body->velocity), "spin", to_python(body->spin), "active", PyBool_FromLong(body->active));
		}

		PyObject* physics_set(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "group", "index", "at", "turn", "velocity", "spin", nullptr };
			const char *name, *group;
			int index = 0;
			PyObject *at = nullptr, *turn = nullptr, *velocity = nullptr, *spin = nullptr;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|iOOOO", (char**)keywords, &name, &group, &index, &at, &turn, &velocity, &spin))
				return nullptr;
			physics::BodyChange change;
			if (!read_vec(at, change.at) || (given(turn) && !read_floats_into(turn, change.turn.emplace().data(), 4, 4))
				|| !read_vec(velocity, change.velocity) || !read_vec(spin, change.spin))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			if (!world->body({ group, index }))
				return unknown_body(group, index);
			return world->set({ group, index }, change) ? none() : value_error("a place, a turn (quaternion x, y, z, w) and speeds are numbers");
		}

		PyObject* physics_push(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "group", "force", "torque", "impulse", "index", "forces", nullptr };
			const char *name, *group;
			PyObject *force = nullptr, *torque = nullptr, *impulse = nullptr, *index_obj = nullptr, *forces = nullptr;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|OOOOO", (char**)keywords, &name, &group, &force, &torque, &impulse, &index_obj, &forces))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			if (given(forces))
			{
				std::vector<float> floats;
				if (const char* const buffer = text_of(forces))
				{
					const std::vector<float>* const values = g_gpu ? g_gpu->read(buffer) : nullptr;
					if (!values)
						return fail("unknown buffer: " + std::string(buffer));
					if (values->empty())
						return none();								// computed for the first time, not back yet
					if (values->size() % 8 != 0)
						return value_error("forces: a buffer of 2 vec4 per body, the force then the torque");
					floats = *values;
				}
				else if (!read_float_buffer(forces, floats, 8, "forces is a buffer of 32-bit floats, 8 per body: force x, y, z, 0, then torque x, y, z, 0"))
					return nullptr;
				std::vector<physics::Force> each(floats.size() / 8);
				if (!each.empty())
					std::memcpy(each.data(), floats.data(), floats.size() * sizeof(float));
				return world->push(group, each) ? none() : value_error("forces: a dynamic group, and one force per body");
			}
			physics::Push push;
			if (!read_vec(force, push.force) || !read_vec(torque, push.torque) || !read_vec(impulse, push.impulse))
				return nullptr;
			const int index = given(index_obj) ? (int)PyLong_AsLong(index_obj) : -1;
			if (PyErr_Occurred())
				return nullptr;
			if (const int some = given(index_obj) ? index : 0; !world->body({ group, some }))
				return unknown_body(group, some);
			return world->push(group, push, index) ? none() : value_error("only dynamic bodies are pushed, by numbers");
		}

		PyObject* physics_character(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "at", "radius", "height", "mass", "strength", "step", "slope", nullptr };
			const char *name, *character_name;
			PyObject* at_obj;
			float slope = 50.0f;
			physics::Character character;
			Vec at{};
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssO|ffffff", (char**)keywords, &name, &character_name, &at_obj, &character.radius, &character.height,
				&character.mass, &character.strength, &character.step, &slope) || !read_floats_into(at_obj, at.data(), 3, 3))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			character.slope = slope * 3.14159265f / 180.0f;
			const std::string error = world->add_character(character_name, character, at);
			return error.empty() ? none() : fail(error);
		}

		PyObject* physics_walk(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "velocity", "jump", nullptr };
			const char *name, *character;
			PyObject* velocity = nullptr;
			float jump = 0.0f;
			Vec way{};
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|Of", (char**)keywords, &name, &character, &velocity, &jump) || !read_vec(velocity, way))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			if (!world->walk(character, way, jump))
				return fail("physics_walk: " + std::string(character) + " is not a character, or its velocity and jump (0 or more) are not numbers");
			return PyBool_FromLong(world->on_ground(character));
		}

		PyObject* physics_vehicle(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "body", "wheels", "radius", "width", "drive", "steer", "torque", "travel", "suspension", "grip", nullptr };
			const char *name, *vehicle_name, *drive = "all";
			PyObject *body, *wheels;
			float steer = 35.0f;
			physics::Vehicle vehicle;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssOO|ffsfffff", (char**)keywords, &name, &vehicle_name, &body, &wheels, &vehicle.radius, &vehicle.width,
				&drive, &steer, &vehicle.torque, &vehicle.travel, &vehicle.suspension, &vehicle.grip))
				return nullptr;
			World* world = need_world(name);
			std::vector<float> points;
			if (!world || !read_body(body, vehicle.body) || !read_points(wheels, points))
				return nullptr;
			const char* const drives[] = { "all", "front", "rear" };		// in the order of physics::Vehicle::Drive
			const auto found = std::find_if(std::begin(drives), std::end(drives), [drive](const char* d) { return std::strcmp(d, drive) == 0; });
			if (found == std::end(drives))
				return value_error("drive is \"all\", \"front\" or \"rear\"");
			vehicle.drive = (physics::Vehicle::Drive)(found - std::begin(drives));
			vehicle.steer = steer * 3.14159265f / 180.0f;
			for (size_t i = 0; i + 2 < points.size(); i += 3)
				vehicle.wheels.push_back({ points[i], points[i + 1], points[i + 2] });
			const std::string error = world->add_vehicle(vehicle_name, vehicle);
			return error.empty() ? none() : fail(error);
		}

		PyObject* physics_drive(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "gas", "turn", "brake", "handbrake", nullptr };
			const char *name, *vehicle;
			physics::Pedals pedals;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|ffff", (char**)keywords, &name, &vehicle, &pedals.gas, &pedals.turn, &pedals.brake, &pedals.handbrake))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			if (!world->pilot(vehicle, pedals))
				return fail("physics_drive: " + std::string(vehicle) + " is not a vehicle, or its pedals are not numbers");
			const physics::VehicleState state = *world->vehicle(vehicle);
			return Py_BuildValue("{sdsdsisi}", "speed", (double)state.speed, "rpm", (double)state.rpm, "gear", state.gear, "ground", state.grounded);
		}

		// "top", "bottom", "left", "right", "corners", or the numbers of the points
		bool read_pins(PyObject* o, int columns, int rows, std::vector<int>& out)
		{
			if (!given(o))
				return true;
			const char* const name = text_of(o);
			if (!name)
			{
				std::vector<double> numbers;
				if (!read_numbers(o, numbers))
					return false;
				out.assign(numbers.begin(), numbers.end());
				return true;
			}
			const std::string side = name;
			const int last = columns * (rows - 1);
			if (side == "corners")
				out = { 0, columns - 1, last, last + columns - 1 };
			else if (side == "top" || side == "bottom")
				for (int i = 0; i < columns; i++)
					out.push_back(side == "top" ? i : last + i);
			else if (side == "left" || side == "right")
				for (int i = 0; i < rows; i++)
					out.push_back(i * columns + (side == "left" ? 0 : columns - 1));
			else
				return value_error("pins is \"top\", \"bottom\", \"left\", \"right\", \"corners\" or a list of points") != nullptr;
			return true;
		}

		PyObject* physics_cloth(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "width", "height", "at", "pins", "turn", "mass", "grid", "stretch", "stiffness", "friction", "thickness", nullptr };
			const char *name, *cloth;
			float width, height, mass = 1.0f, stretch = 0.0f, stiffness = 0.1f, friction = 0.5f, thickness = 0.02f, grid[2] = { 25, 25 };
			PyObject *at_obj, *pins = nullptr, *turn_obj = nullptr, *grid_obj = nullptr;
			Vec at{};
			physics::Quat turn{ 0.0f, 0.0f, 0.0f, 1.0f };
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssffO|OOfOffff", (char**)keywords, &name, &cloth, &width, &height, &at_obj, &pins, &turn_obj, &mass,
				&grid_obj, &stretch, &stiffness, &friction, &thickness) || !read_floats_into(at_obj, at.data(), 3, 3)
				|| (given(turn_obj) && !read_floats_into(turn_obj, turn.data(), 4, 4)) || (given(grid_obj) && !read_floats_into(grid_obj, grid, 2, 2)))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			const float length = std::sqrt(turn[0] * turn[0] + turn[1] * turn[1] + turn[2] * turn[2] + turn[3] * turn[3]);
			if (!(width > 0.0f && height > 0.0f && mass > 0.0f && stretch >= 0.0f && stiffness >= 0.0f && stiffness <= 1.0f && thickness > 0.0f && length > 1e-6f))
				return value_error("width, height, mass and thickness are above 0, stretch is 0 or more, stiffness goes from 0 to 1, turn is a quaternion x, y, z, w");
			if (!(grid[0] >= 2.0f && grid[0] <= 256.0f && grid[1] >= 2.0f && grid[1] <= 256.0f))
				return value_error("grid is (columns, rows), points from 2 to 256 each way");
			for (float& v : turn)
				v /= length;
			std::vector<int> held;
			if (!read_pins(pins, (int)grid[0], (int)grid[1], held))
				return nullptr;
			physics::Soft soft = physics::cloth(width, height, (int)grid[0], (int)grid[1], mass, at, turn, stretch, stiffness, world->settings().gravity[1]);
			soft.pins = std::move(held), soft.friction = friction, soft.thickness = thickness;
			const std::string error = world->add_soft(cloth, soft);
			return error.empty() ? none() : fail(error);
		}

		PyObject* physics_balloon(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "radius", "at", "mass", "hardness", "bounce", "friction", "detail", nullptr };
			const char *name, *balloon;
			float radius, mass = 1.0f, hardness = 1.0f, bounce = 0.3f, friction = 0.5f;
			int detail = 3;
			PyObject* at_obj;
			Vec at{};
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssfO|ffffi", (char**)keywords, &name, &balloon, &radius, &at_obj, &mass, &hardness, &bounce, &friction, &detail)
				|| !read_floats_into(at_obj, at.data(), 3, 3))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			if (!(radius > 0.0f && mass > 0.0f && hardness >= 0.0f && detail >= 1 && detail <= 5))
				return value_error("radius and mass are above 0, hardness is 0 or more, detail goes from 1 to 5");
			physics::Soft soft = physics::balloon(radius, detail, mass, at, hardness, world->settings().gravity[1]);
			soft.bounce = bounce, soft.friction = friction;
			const std::string error = world->add_soft(balloon, soft);
			return error.empty() ? none() : fail(error);
		}

		PyObject* physics_pin(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "point", "at", nullptr };
			const char *name, *soft;
			int point;
			PyObject* at_obj = nullptr;
			std::optional<Vec> at;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssi|O", (char**)keywords, &name, &soft, &point, &at_obj) || !read_vec(at_obj, at))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			return world->pin(soft, point, at) ? none() : fail("physics_pin: " + std::string(soft) + " has no point " + std::to_string(point));
		}

		PyObject* physics_unpin(PyObject*, PyObject* args)
		{
			const char *name, *soft;
			PyObject* point = nullptr;
			if (!PyArg_ParseTuple(args, "ss|O", &name, &soft, &point))
				return nullptr;
			const int number = given(point) ? (int)PyLong_AsLong(point) : -1;
			if (PyErr_Occurred())
				return nullptr;
			World* world = find_world(name);
			return PyBool_FromLong(world && (number >= 0 || !given(point)) && world->unpin(soft, number));
		}

		PyObject* physics_wind(PyObject*, PyObject* args)
		{
			const char* name;
			PyObject* velocity;
			Vec air{};
			if (!PyArg_ParseTuple(args, "sO", &name, &velocity) || !read_floats_into(velocity, air.data(), 3, 3))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			return world->wind(air) ? none() : value_error("the velocity of the wind is three numbers");
		}

		PyObject* physics_points(PyObject*, PyObject* args)
		{
			const char *name, *soft;
			if (!PyArg_ParseTuple(args, "ss", &name, &soft))
				return nullptr;
			const World* world = find_world(name);
			const auto skin = world ? world->skin(soft) : std::nullopt;
			return skin ? float_array(skin->points.data()->data(), skin->points.size() * 3) : none();
		}

		PyObject* physics_joint(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "name", "kind", "a", "b", "at", "to", "axis", "limits", "spring", "damping", "collide", "over", "ratio", nullptr };
			const char *name, *joint_name, *kind;
			PyObject *a, *b = nullptr, *at = nullptr, *to = nullptr, *axis = nullptr, *limits = nullptr, *over = nullptr;
			physics::Joint joint;
			int collide = 0;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sssO|OOOOOffpOf", (char**)keywords, &name, &joint_name, &kind, &a, &b, &at, &to, &axis, &limits,
				&joint.spring, &joint.damping, &collide, &over, &joint.ratio))
				return nullptr;
			World* world = need_world(name);
			if (!world || !read_body(a, joint.a) || !read_body(b, joint.b) || !read_vec(at, joint.at) || !read_vec(to, joint.to) || !read_vec(axis, joint.axis)
				|| (given(limits) && !read_floats_into(limits, joint.limits.emplace().data(), 2, 2)))
				return nullptr;
			if (given(over))
			{
				std::vector<float> points;
				if (!read_points(over, points))
					return nullptr;
				if (points.size() != 6)
					return value_error("over is two points: ((x, y, z), (x, y, z))");
				for (int i = 0; i < 6; i++)
					joint.over[i / 3][i % 3] = points[i];
			}
			const char* const kinds[] = { "fixed", "point", "hinge", "slider", "distance", "pulley" };		// in the order of physics::Joint::Kind
			const auto found = std::find_if(std::begin(kinds), std::end(kinds), [kind](const char* k) { return std::strcmp(k, kind) == 0; });
			if (found == std::end(kinds))
				return value_error("kind is \"fixed\", \"point\", \"hinge\", \"slider\", \"distance\" or \"pulley\"");
			if (std::strcmp(kind, "pulley") == 0 && !given(over))
				return value_error("a pulley needs over: the two points where its rope turns");
			joint.kind = (physics::Joint::Kind)(found - std::begin(kinds));
			joint.collide = collide != 0;
			const std::string error = world->join(joint_name, joint);
			return error.empty() ? none() : fail(error);
		}

		PyObject* physics_unjoin(PyObject*, PyObject* args)
		{
			const char *name, *joint;
			if (!PyArg_ParseTuple(args, "ss", &name, &joint))
				return nullptr;
			World* world = find_world(name);
			return PyBool_FromLong(world && world->unjoin(joint));
		}

		PyObject* physics_motor(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "joint", "speed", "target", "limit", "spring", "damping", nullptr };
			const char *name, *joint;
			PyObject *speed = nullptr, *target = nullptr;
			physics::Motor motor;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|OOfff", (char**)keywords, &name, &joint, &speed, &target, &motor.limit, &motor.spring, &motor.damping))
				return nullptr;
			if (given(speed) && given(target))
				return value_error("a motor has a speed or a target, not both");
			if (given(speed))
				motor.mode = physics::Motor::Mode::Speed, motor.target = (float)PyFloat_AsDouble(speed);
			else if (given(target))
				motor.mode = physics::Motor::Mode::Place, motor.target = (float)PyFloat_AsDouble(target);
			if (PyErr_Occurred())
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			return world->drive(joint, motor) ? none() : value_error("a motor drives a hinge or a slider; limit and damping are 0 or more, spring above 0");
		}

		PyObject* physics_reel(PyObject*, PyObject* args)
		{
			const char *name, *joint;
			float length;
			if (!PyArg_ParseTuple(args, "ssf", &name, &joint, &length))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			return world->reel(joint, length) ? none() : value_error("only a distance or a pulley is reeled, to a length of 0 or more");
		}

		PyObject* physics_joint_value(PyObject*, PyObject* args)
		{
			const char *name, *joint;
			if (!PyArg_ParseTuple(args, "ss", &name, &joint))
				return nullptr;
			const World* world = find_world(name);
			const auto value = world ? world->joint_value(joint) : std::nullopt;
			return value ? PyFloat_FromDouble(*value) : none();
		}

		PyObject* cast(const World* world, const Vec& from, const Vec& direction, float distance)
		{
			const auto hit = world ? world->ray(from, direction, distance) : std::nullopt;
			if (!hit)
				return none();
			return Py_BuildValue("{sNsdsNsN}", "body", to_python(hit->body), "distance", (double)hit->distance, "at", to_python(hit->at), "normal", to_python(hit->normal));
		}

		PyObject* physics_ray(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "origin", "direction", "distance", nullptr };
			const char* name;
			PyObject *origin, *direction;
			float distance = 1000.0f;
			Vec from{}, way{};
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sOO|f", (char**)keywords, &name, &origin, &direction, &distance) || !read_floats_into(direction, way.data(), 3, 3))
				return nullptr;
			const World* world = find_world(name);
			PyObject* first = PySequence_Check(origin) && PySequence_Size(origin) > 0 ? PySequence_GetItem(origin, 0) : nullptr;
			const bool several = first && PySequence_Check(first);
			Py_XDECREF(first);
			if (!several)
				return read_floats_into(origin, from.data(), 3, 3) ? cast(world, from, way, distance) : nullptr;
			std::vector<float> points;
			if (!read_points(origin, points))
				return nullptr;
			std::vector<Vec> origins(points.size() / 3);
			for (size_t i = 0; i < origins.size(); i++)
				origins[i] = { points[i * 3], points[i * 3 + 1], points[i * 3 + 2] };
			return list_of(origins, [&](const Vec& at) { return cast(world, at, way, distance); });
		}

		PyObject* physics_around(PyObject*, PyObject* args)
		{
			const char* name;
			PyObject* center;
			float radius;
			Vec at{};
			if (!PyArg_ParseTuple(args, "sOf", &name, &center, &radius) || !read_floats_into(center, at.data(), 3, 3))
				return nullptr;
			const World* world = find_world(name);
			return list_of(world ? world->around(at, radius) : std::vector<BodyRef>(), [](BodyRef body) { return to_python(body); });
		}

		PyObject* physics_contacts(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "world", "group", "state", nullptr };
			const char *name, *group = nullptr, *state = nullptr;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|zz", (char**)keywords, &name, &group, &state))
				return nullptr;
			const World* world = find_world(name);
			std::vector<const physics::Contact*> kept;
			auto state_of = [](const physics::Contact& c) { return c.began ? "began" : c.ended ? "ended" : "stays"; };
			if (world)
				for (const physics::Contact& c : world->contacts())
					if ((!group || c.a.group == group || c.b.group == group) && (!state || std::strcmp(state_of(c), state) == 0))
						kept.push_back(&c);
			return list_of(kept, [&](const physics::Contact* c) {
				return Py_BuildValue("{sNsNsNsNsssN}", "a", to_python(c->a), "b", to_python(c->b), "at", to_python(c->at), "normal", to_python(c->normal),
					"state", state_of(*c), "sensor", PyBool_FromLong(c->sensor)); });
		}

		PyObject* physics_transforms(PyObject*, PyObject* args)
		{
			const char *name, *group;
			if (!PyArg_ParseTuple(args, "ss", &name, &group))
				return nullptr;
			const World* world = find_world(name);
			const auto places = world ? world->transforms(group) : std::span<const Transform>();
			if (places.empty())
				return none();
			return float_array(reinterpret_cast<const float*>(places.data()), places.size_bytes() / sizeof(float));
		}

		PyObject* physics_step(PyObject*, PyObject* args)
		{
			const char* name;
			double dt;
			if (!PyArg_ParseTuple(args, "sd", &name, &dt))
				return nullptr;
			World* world = need_world(name);
			if (!world)
				return nullptr;
			if (!g_worlds->is_manual(name))
				return value_error("this world follows the clock; physics_world(..., manual=True) leaves it to the script");
			if (!(dt >= 0.0 && dt <= 1.0))
				return value_error("dt goes from 0 to 1 second");
			world->step(dt);
			return none();
		}

		PyObject* physics_stats(PyObject*, PyObject* args)
		{
			const char* name;
			if (!PyArg_ParseTuple(args, "s", &name))
				return nullptr;
			const World* world = find_world(name);
			if (!world)
				return none();
			const physics::Stats stats = world->stats();
			return Py_BuildValue("{sisisisdsN}", "bodies", stats.bodies, "active", stats.active, "contacts", stats.contacts, "ms", stats.milliseconds,
				"full", PyBool_FromLong(stats.full));
		}
	}

	void set_worlds(physics::Worlds* worlds) { g_worlds = worlds; }
	void set_gpu(const GpuLink* link) { g_gpu = link; }
	const GpuLink* gpu_link() { return g_gpu; }
	const void* script_owner() { return g_owner; }

	PhysicsOwner::PhysicsOwner(const void* owner) : _previous(g_owner) { g_owner = owner; }
	PhysicsOwner::~PhysicsOwner() { g_owner = _previous; }

	void release_worlds(const void* owner)
	{
		if (g_worlds)
			g_worlds->release(owner);
		if (g_gpu)
			g_gpu->release(owner);
	}

	void freeze_worlds(const void* owner, bool frozen)
	{
		if (g_worlds)
			g_worlds->freeze(owner, frozen);
	}

	std::span<const Transform> bodies_of(const char* name)
	{
		const char* slash = std::strchr(name, '/');
		const World* world = slash ? find_world(std::string(name, slash).c_str()) : nullptr;
		return world ? world->transforms(slash + 1) : std::span<const Transform>();
	}

	Skin skin_of(const char* name)
	{
		const char* slash = std::strchr(name, '/');
		const World* world = slash ? find_world(std::string(name, slash).c_str()) : nullptr;
		return world ? world->skin(slash + 1).value_or(Skin()) : Skin();
	}

	PyMethodDef* physics_methods()
	{
		static PyMethodDef methods[] = {
			{ "physics_world", KEYWORDS(physics_world), "physics_world(name, gravity=(0, -9.81, 0), bodies=4096, plane=False, manual=False, precision=1) -> True when it has just been made: the moment to fill it" },
			{ "physics_spawn", KEYWORDS(physics_spawn), "physics_spawn(world, group, shape, places, motion=\"dynamic\", mass=1, friction=0.5, bounce=0, fast=False): one body per place" },
			{ "physics_remove", physics_remove, METH_VARARGS, "physics_remove(world, group=None) -> bool: a group, or the world" },
			{ "physics_body", physics_body, METH_VARARGS, "physics_body(world, group, index=0) -> {\"at\", \"turn\", \"velocity\", \"spin\", \"active\"}, or None" },
			{ "physics_set", KEYWORDS(physics_set), "physics_set(world, group, index=0, at=None, turn=None, velocity=None, spin=None)" },
			{ "physics_push", KEYWORDS(physics_push), "physics_push(world, group, force=None, torque=None, impulse=None, index=None, forces=None): a body, or the whole group; forces: a buffer, 8 floats per body, or the name of one of the graphics card" },
			{ "physics_character", KEYWORDS(physics_character), "physics_character(world, name, at, radius=0.3, height=1.8, mass=70, strength=100, step=0.4, slope=50): a capsule which walks, a group of one body; slope in degrees" },
			{ "physics_walk", KEYWORDS(physics_walk), "physics_walk(world, name, velocity=(0, 0, 0), jump=0) -> True when it is on the ground; jump: height in metres" },
			{ "physics_vehicle", KEYWORDS(physics_vehicle), "physics_vehicle(world, name, body, wheels, radius=0.35, width=0.2, drive=\"all\", steer=35, torque=0, travel=0.3, suspension=1.5, grip=1): wheels under a dynamic body which goes towards its z; wheels: their (x, y, z) from the body; steer in degrees; torque 0: from the mass" },
			{ "physics_drive", KEYWORDS(physics_drive), "physics_drive(world, name, gas=0, turn=0, brake=0, handbrake=0) -> {\"speed\", \"rpm\", \"gear\", \"ground\"}; gas and turn from -1 to 1" },
			{ "physics_cloth", KEYWORDS(physics_cloth), "physics_cloth(world, name, width, height, at, pins=None, turn=(0, 0, 0, 1), mass=1, grid=(25, 25), stretch=0, stiffness=0.1, friction=0.5, thickness=0.02): hangs along x and y around `at`; pins: \"top\", \"bottom\", \"left\", \"right\", \"corners\" or a list of points, numbered row after row from the top left; stiffness from 0, silk, to 1, card" },
			{ "physics_balloon", KEYWORDS(physics_balloon), "physics_balloon(world, name, radius, at, mass=1, hardness=1, bounce=0.3, friction=0.5, detail=3): a ball of air in a skin which gives way" },
			{ "physics_pin", KEYWORDS(physics_pin), "physics_pin(world, name, point, at=None): holds a point of a cloth or a balloon, where it is or at `at`" },
			{ "physics_unpin", physics_unpin, METH_VARARGS, "physics_unpin(world, name, point=None) -> bool: lets a point go, or all of them" },
			{ "physics_wind", physics_wind, METH_VARARGS, "physics_wind(world, velocity): of the air around the cloths and the balloons, until the next call" },
			{ "physics_points", physics_points, METH_VARARGS, "physics_points(world, name) -> array of floats, x, y, z of each point of a cloth or a balloon, or None" },
			{ "physics_joint", KEYWORDS(physics_joint), "physics_joint(world, name, kind, a, b=None, at=(0, 0, 0), to=None, axis=(0, 0, 1), limits=None, spring=0, damping=0, collide=False, over=None, ratio=1): over: the two points where the rope of a pulley turns" },
			{ "physics_unjoin", physics_unjoin, METH_VARARGS, "physics_unjoin(world, name) -> bool" },
			{ "physics_motor", KEYWORDS(physics_motor), "physics_motor(world, joint, speed=None, target=None, limit=0, spring=2, damping=1): of a hinge or a slider; neither speed nor target: off" },
			{ "physics_reel", physics_reel, METH_VARARGS, "physics_reel(world, joint, length): the greatest length of a distance or a pulley, as a winch does" },
			{ "physics_joint_value", physics_joint_value, METH_VARARGS, "physics_joint_value(world, joint) -> angle, position or length, or None" },
			{ "physics_ray", KEYWORDS(physics_ray), "physics_ray(world, origin, direction, distance=1000) -> {\"body\", \"distance\", \"at\", \"normal\"} or None; a list for a list of origins" },
			{ "physics_around", physics_around, METH_VARARGS, "physics_around(world, center, radius) -> [(group, index), ...]" },
			{ "physics_contacts", KEYWORDS(physics_contacts), "physics_contacts(world, group=None, state=None) -> [{\"a\", \"b\", \"at\", \"normal\", \"state\", \"sensor\"}, ...]; state: \"began\", \"stays\" or \"ended\"" },
			{ "physics_transforms", physics_transforms, METH_VARARGS, "physics_transforms(world, group) -> array of floats, 8 per body (x, y, z, scale, quaternion x, y, z, w), or None" },
			{ "physics_step", physics_step, METH_VARARGS, "physics_step(world, dt): of a manual world" },
			{ "physics_stats", physics_stats, METH_VARARGS, "physics_stats(world) -> {\"bodies\", \"active\", \"contacts\", \"ms\", \"full\"}, or None" },
			{ nullptr, nullptr, 0, nullptr }
		};
		return methods;
	}
}
#endif
