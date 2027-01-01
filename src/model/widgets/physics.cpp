// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/widgets/physics.h"
#include "common/body_layout.h"
#include "common/json.h"
#include <algorithm>
#include <iterator>
#include <utility>

namespace model
{
	namespace
	{
		using Body = PhysicsWidget::Body;
		using Joint = PhysicsWidget::Joint;
		using Port = PhysicsWidget::Port;
		using Vec = PhysicsWidget::Vec;

		// in the order of the enumerations; core/widgets/physics.cpp reads the same names
		const char* const shapes[] = { "box", "sphere", "capsule", "cylinder" };
		const char* const motions[] = { "static", "dynamic", "kinematic", "sensor" };
		const char* const kinds[] = { "fixed", "point", "hinge", "slider", "distance" };
		const char* const motors[] = { "off", "speed", "place" };
		const char* const whats[] = { "force", "torque", "velocity", "place", "motor", "position", "speed", "angle", "spin", "joint", "contact", "touch" };
		const char* const axes[] = { "x", "y", "z" };
		const char* const cameras[] = { "orbit", "iso", "fps" };

		template<size_t N> int index_of(const char* const (&names)[N], const std::string& name, int fallback)
		{
			const auto it = std::find(std::begin(names), std::end(names), name);
			return it == std::end(names) ? fallback : (int)(it - std::begin(names));
		}

		Vec read_vec(const json::Value& v, Vec fallback)
		{
			for (size_t k = 0; k < 3 && k < v.items.size(); k++)
				fallback[k] = v.items[k].number;
			return fallback;
		}

		json::Value vec_to_json(const Vec& v)
		{
			json::Value array = json::Value::array();
			for (const double x : v)
				array.add(json::Value::of(x));
			return array;
		}

		Body read_body(const json::Value& v)
		{
			Body b;
			b.name = v.str("name");
			b.shape = (Body::Shape)index_of(shapes, v.str("shape"), 0);
			b.motion = (Body::Motion)index_of(motions, v.str("motion"), 1);
			b.size = read_vec(v.get("size"), b.size);
			for (double& x : b.size)
				x = std::clamp(x, 0.01, 10000.0);
			b.at = read_vec(v.get("at"), b.at), b.turn = read_vec(v.get("turn"), b.turn);
			b.mass = std::clamp(v.num("mass", b.mass), 0.001, 1e6);
			b.friction = std::clamp(v.num("friction", b.friction), 0.0, 10.0);
			b.bounce = std::clamp(v.num("bounce", b.bounce), 0.0, 1.0);
			b.fast = v.flag("fast", b.fast);
			b.color = color_from_text(v.str("color"), b.color);
			const Vec count = read_vec(v.get("count"), { 1.0, 1.0, 1.0 });
			for (int k = 0; k < 3; k++)
				b.count[k] = (int)std::clamp(count[k], 1.0, (double)max_body_copies);
			b.gap = read_vec(v.get("gap"), b.gap);
			return b;
		}

		json::Value write_body(const Body& b)
		{
			json::Value v = json::Value::object();
			v.set("name", b.name).set("shape", shapes[(int)b.shape]).set("motion", motions[(int)b.motion]).set("size", vec_to_json(b.size)).set("at", vec_to_json(b.at));
			if (b.turn != Vec{})
				v.set("turn", vec_to_json(b.turn));
			v.set("mass", b.mass).set("friction", b.friction).set("bounce", b.bounce);
			if (b.fast)
				v.set("fast", true);
			v.set("color", color_to_text(b.color));
			if (b.count != std::array<int, 3>{ 1, 1, 1 })
				v.set("count", vec_to_json(Vec{ (double)b.count[0], (double)b.count[1], (double)b.count[2] })).set("gap", vec_to_json(b.gap));
			return v;
		}

		Joint read_joint(const json::Value& v)
		{
			Joint j;
			j.name = v.str("name");
			j.kind = (Joint::Kind)index_of(kinds, v.str("kind"), 2);
			j.a = v.str("a"), j.b = v.str("b");
			j.at = read_vec(v.get("at"), j.at), j.to = read_vec(v.get("to"), j.to), j.axis = read_vec(v.get("axis"), j.axis);
			if (const json::Value& limits = v.get("limits"); limits.items.size() == 2)
				j.limited = true, j.low = limits.items[0].number, j.high = limits.items[1].number;
			j.spring = std::clamp(v.num("spring", j.spring), 0.0, 1000.0);
			j.damping = std::clamp(v.num("damping", j.damping), 0.0, 100.0);
			j.motor = (Joint::Motor)index_of(motors, v.str("motor"), 0);
			j.target = v.num("target", j.target);
			j.limit = std::max(v.num("limit", j.limit), 0.0);
			return j;
		}

		json::Value write_joint(const Joint& j)
		{
			json::Value v = json::Value::object();
			v.set("name", j.name).set("kind", kinds[(int)j.kind]).set("a", j.a);
			if (!j.b.empty())
				v.set("b", j.b);
			v.set("at", vec_to_json(j.at));
			if (j.kind == Joint::Kind::Distance)
				v.set("to", vec_to_json(j.to));
			if (j.kind == Joint::Kind::Hinge || j.kind == Joint::Kind::Slider)
			{
				v.set("axis", vec_to_json(j.axis));
				if (j.motor != Joint::Motor::Off)
					v.set("motor", motors[(int)j.motor]).set("target", j.target).set("limit", j.limit);
			}
			if (j.limited)
				v.set("limits", json::Value::array().add(json::Value::of(j.low)).add(json::Value::of(j.high)));
			if (j.spring > 0.0)
				v.set("spring", j.spring).set("damping", j.damping);
			return v;
		}

		void read_ports(const json::Value& list, std::vector<Port>& out, bool written)
		{
			out.clear();
			for (const json::Value& v : list.items)
			{
				Port p;
				const int what = index_of(whats, v.str("what"), -1);
				if (what < 0 || (what >= PhysicsWidget::input_kinds) != written)
					continue;
				p.what = (Port::What)what;
				p.of = v.str("of"), p.with = v.str("with"), p.channel = v.str("channel");
				p.axis = index_of(axes, v.str("axis"), 0);
				out.push_back(std::move(p));
			}
		}

		json::Value write_ports(const std::vector<Port>& ports)
		{
			json::Value list = json::Value::array();
			for (const Port& p : ports)
			{
				json::Value v = json::Value::object();
				v.set("what", whats[(int)p.what]).set("of", p.of);
				if (p.contact())
				{
					if (!p.with.empty())
						v.set("with", p.with);
				}
				else if (!p.joint())
					v.set("axis", axes[p.axis]);
				v.set("channel", p.channel);
				list.add(std::move(v));
			}
			return list;
		}
	}

	void PhysicsWidget::sample()
	{
		Body ground, cubes, ball;
		ground.name = "ground", ground.motion = Body::Motion::Static, ground.size = { 20.0, 1.0, 20.0 }, ground.at = { 0.0, -0.5, 0.0 }, ground.color = 0x4E7A45FFu;
		cubes.name = "cubes", cubes.at = { -2.2, 0.6, -2.2 }, cubes.count = { 5, 5, 5 }, cubes.gap = { 1.1, 1.1, 1.1 };
		ball.name = "ball", ball.shape = Body::Shape::Sphere, ball.at = { 0.3, 14.0, 0.2 }, ball.mass = 20.0, ball.color = 0xFFC857FFu;
		bodies = { ground, cubes, ball };
	}

	std::string PhysicsWidget::free_name(const std::string& stem) const
	{
		for (int n = 1;; n++)
		{
			const std::string name = stem + std::to_string(n);
			if (std::none_of(bodies.begin(), bodies.end(), [&](const Body& b) { return b.name == name; })
				&& std::none_of(joints.begin(), joints.end(), [&](const Joint& j) { return j.name == name; }))
				return name;
		}
	}

	void PhysicsWidget::rename_body(size_t i, const std::string& name)
	{
		const std::string old = std::exchange(bodies[i].name, name);
		// an empty name would stand for the world, or for any body
		if (old.empty())
			return;
		for (Joint& j : joints)
			for (std::string* body : { &j.a, &j.b })
				if (*body == old)
					*body = name;
		for (auto* ports : { &inputs, &outputs })
			for (Port& p : *ports)
			{
				if (!p.joint() && p.of == old)
					p.of = name;
				if (p.with == old)
					p.with = name;
			}
	}

	void PhysicsWidget::rename_joint(size_t i, const std::string& name)
	{
		const std::string old = std::exchange(joints[i].name, name);
		for (auto* ports : { &inputs, &outputs })
			for (Port& p : *ports)
				if (p.joint() && p.of == old)
					p.of = name;
	}

	void PhysicsWidget::read(const json::Value& v)
	{
		world = v.str("world").empty() ? world : v.str("world");
		gravity = read_vec(v.get("gravity"), gravity);
		plane = v.flag("plane", plane);
		precision = std::clamp((int)v.num("precision", precision), 1, 8);
		reset = v.str("reset");
		bodies.clear(), joints.clear();
		for (const json::Value& body : v.get("bodies").items)
			bodies.push_back(read_body(body));
		for (const json::Value& joint : v.get("joints").items)
			joints.push_back(read_joint(joint));
		read_ports(v.get("inputs"), inputs, false);
		read_ports(v.get("outputs"), outputs, true);
		camera = index_of(cameras, v.str("camera"), camera);
		turn = v.num("turn", turn);
		tilt = std::clamp(v.num("tilt", tilt), 0.0, 1.0);
		distance = std::clamp(v.num("distance", distance), 0.5, 1000.0);
		target = read_vec(v.get("target"), target);
		background = color_from_text(v.str("background"), background);
		code = v.str("shader");
	}

	void PhysicsWidget::write(json::Value& v) const
	{
		v.set("world", world).set("gravity", vec_to_json(gravity));
		if (plane)
			v.set("plane", true);
		if (precision != 1)
			v.set("precision", precision);
		if (!reset.empty())
			v.set("reset", reset);
		json::Value list = json::Value::array();
		for (const Body& body : bodies)
			list.add(write_body(body));
		v.set("bodies", std::move(list));
		if (!joints.empty())
		{
			list = json::Value::array();
			for (const Joint& joint : joints)
				list.add(write_joint(joint));
			v.set("joints", std::move(list));
		}
		if (!inputs.empty())
			v.set("inputs", write_ports(inputs));
		if (!outputs.empty())
			v.set("outputs", write_ports(outputs));
		v.set("camera", cameras[camera]).set("turn", turn).set("tilt", tilt).set("distance", distance).set("target", vec_to_json(target))
			.set("background", color_to_text(background));
		if (!code.empty())
			v.set("shader", code);
	}
}
