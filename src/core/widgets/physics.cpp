// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/physics.h"
#include "common/body_layout.h"
#include "common/json.h"
#include "core/widgets/source.h"
#include "physics/world.h"
#include "physics/worlds.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <utility>

namespace core
{
	namespace
	{
		using physics::Vec;
		using physics::World;
		constexpr float radian = (float)(std::numbers::pi / 180.0);

		struct Body
		{
			std::string name;
			physics::Shape shape;
			physics::Motion motion = physics::Motion::Dynamic;
			physics::Material material;
			std::vector<Transform> places;
		};

		struct Joint
		{
			std::string name, a, b;
			physics::Joint joint;					// without its bodies, whose names it does not keep
			physics::Motor motor;
			float unit = 1.0f;						// of its values: a degree for a hinge, else a metre
		};

		// A channel read or written; `index`: of the joint, for a motor or the value of a joint
		struct Port
		{
			enum class What { Force, Torque, Velocity, Place, Motor, Position, Speed, Angle, Spin, Joint, Contact, Touch };
			What what = What::Force;
			std::string of, with, channel;
			int axis = 0;
			const Joint* joint = nullptr;
		};

		// The same names as model/widgets/physics.cpp, in the order of the enumerations
		template<size_t N> int index_of(const char* const (&names)[N], const std::string& name, int fallback)
		{
			const auto it = std::find(std::begin(names), std::end(names), name);
			return it == std::end(names) ? fallback : (int)(it - std::begin(names));
		}

		std::array<double, 3> read_vec(const json::Value& v, std::array<double, 3> fallback = {})
		{
			for (size_t k = 0; k < 3 && k < v.items.size(); k++)
				fallback[k] = v.items[k].number;
			return fallback;
		}

		Vec to_vec(const std::array<double, 3>& v) { return { (float)v[0], (float)v[1], (float)v[2] }; }

		Body read_body(const json::Value& v)
		{
			static const char* const shapes[] = { "box", "sphere", "capsule", "cylinder" };
			static const char* const motions[] = { "static", "dynamic", "kinematic", "sensor" };
			Body b;
			b.name = v.str("name");
			b.shape.kind = (physics::Shape::Kind)index_of(shapes, v.str("shape"), 0);
			b.shape.size = to_vec(read_vec(v.get("size"), { 1.0, 1.0, 1.0 }));
			b.motion = (physics::Motion)index_of(motions, v.str("motion"), 1);
			b.material.mass = (float)v.num("mass", 1.0);
			b.material.friction = (float)v.num("friction", 0.5);
			b.material.bounce = (float)v.num("bounce", 0.0);
			b.material.fast = v.flag("fast", false);
			const auto count = read_vec(v.get("count"), { 1.0, 1.0, 1.0 });
			std::array<int, 3> copies{};
			for (int k = 0; k < 3; k++)
				copies[k] = (int)std::clamp(count[k], 1.0, (double)max_body_copies);
			b.places = body_places(read_vec(v.get("at")), read_vec(v.get("turn")), copies, read_vec(v.get("gap"), { 1.5, 1.5, 1.5 }));
			return b;
		}

		Joint read_joint(const json::Value& v)
		{
			using Kind = physics::Joint::Kind;
			static const char* const kinds[] = { "fixed", "point", "hinge", "slider", "distance" };
			static const char* const motors[] = { "off", "speed", "place" };
			Joint j;
			j.name = v.str("name"), j.a = v.str("a"), j.b = v.str("b");
			j.joint.kind = (Kind)index_of(kinds, v.str("kind"), 2);
			j.unit = j.joint.kind == Kind::Hinge ? radian : 1.0f;
			j.joint.at = to_vec(read_vec(v.get("at"))), j.joint.to = to_vec(read_vec(v.get("to")));
			j.joint.axis = to_vec(read_vec(v.get("axis"), { 0.0, 0.0, 1.0 }));
			if (const json::Value& limits = v.get("limits"); limits.items.size() == 2)
				j.joint.limits = { (float)limits.items[0].number * j.unit, (float)limits.items[1].number * j.unit };
			j.joint.spring = (float)v.num("spring", 0.0), j.joint.damping = (float)v.num("damping", 0.0);
			j.motor.mode = (physics::Motor::Mode)index_of(motors, v.str("motor"), 0);
			j.motor.target = (float)v.num("target", 0.0) * j.unit;
			j.motor.limit = (float)v.num("limit", 0.0);
			return j;
		}

		// What a thread keeps of the widget; its address owns the world
		struct Run
		{
			physics::Worlds& worlds;
			std::string world, built;				// its name, and the description it was made from
			std::vector<std::string> made;			// the groups it filled
			std::vector<float> motors;				// last target given to each joint
			std::vector<double> places;				// last place asked by each input
			std::string error;
			bool held = false;						// the reset channel was on

			explicit Run(physics::Worlds& w) : worlds(w) {}
			~Run()
			{
				leave();
				worlds.release(this);
			}
			// Another widget or a script may share the world: what they put there stays
			void leave()
			{
				if (worlds.owned(world, this))
					worlds.remove(world);
				else if (physics::World* shared = worlds.find(world))
					for (const std::string& group : made)
						shared->remove(group);
				made.clear();
			}
			Run(const Run&) = delete;
			Run& operator=(const Run&) = delete;
		};

		struct Physics : Widget
		{
			physics::Worlds& worlds;
			std::string world, description, reset;
			physics::Settings settings;
			std::vector<Body> bodies;
			std::vector<Joint> joints;
			std::vector<Port> in, out;

			explicit Physics(physics::Worlds& w) : worlds(w) {}
			bool continuous() const override { return true; }
			std::vector<std::string> inputs() const override
			{
				std::vector<std::string> names;
				for (const Port& p : in)
					names.push_back(p.channel);
				if (!reset.empty())
					names.push_back(reset);
				return names;
			}
			std::vector<std::string> outputs() const override
			{
				std::vector<std::string> names;
				for (const Port& p : out)
					names.push_back(p.channel);
				return names;
			}

			// In a world which exists already, only the missing bodies are added
			void build(Run& run) const
			{
				run.leave();
				run.world = world, run.built = description;
				run.motors.clear(), run.places.clear(), run.error.clear();
				bool created = false;
				World& w = worlds.open(world, settings, &run, created);
				auto check = [&run](const std::string& name, const std::string& why) {
					if (!why.empty() && run.error.empty())
						run.error = name + ": " + why;
					return why.empty();
				};
				for (const Body& b : bodies)
				{
					const bool again = std::find(run.made.begin(), run.made.end(), b.name) != run.made.end();
					if ((again || !w.has(b.name)) && check(b.name, w.spawn(b.name, b.shape, b.places, b.motion, b.material)))
						run.made.push_back(b.name);
				}
				if (run.made.empty())
					return;							// a second view of the same world
				for (const Joint& j : joints)
				{
					physics::Joint joint = j.joint;
					joint.a.group = j.a, joint.b.group = j.b;
					check(j.name, w.join(j.name, joint));
				}
			}

			World* ready(Context& context, Run& run) const
			{
				bool restart = false;
				if (!reset.empty())
				{
					const bool on = truth(context.read(reset));
					restart = on && !run.held;
					run.held = on;
					for (Value event; context.take(reset, event);)
						restart = true;
				}
				World* w = worlds.find(world);
				const bool gone = !run.made.empty() && w && std::none_of(run.made.begin(), run.made.end(), [w](const std::string& group) { return w->has(group); });
				if (!w || gone || restart || run.built != description)
					build(run), w = worlds.find(world);
				return w;
			}

			void drive(Context& context, Run& run, World& w) const
			{
				std::vector<float> targets(joints.size());
				for (size_t i = 0; i < joints.size(); i++)
					targets[i] = joints[i].motor.target;
				run.places.resize(in.size(), NAN);
				for (const Body& b : bodies)
				{
					physics::Push push;
					physics::BodyChange change;
					bool pushed = false, changed = false;
					for (size_t i = 0; i < in.size(); i++)
					{
						const Port& p = in[i];
						if (p.joint || p.of != b.name)
							continue;
						const Value read = context.read(p.channel);
						const double value = number_of(read);
						if (std::holds_alternative<std::monostate>(read) || !std::isfinite(value))
							continue;
						switch (p.what)
						{
						case Port::What::Force: push.force[p.axis] += (float)value, pushed |= value != 0.0; break;
						case Port::What::Torque: push.torque[p.axis] += (float)value, pushed |= value != 0.0; break;
						case Port::What::Velocity:
						case Port::What::Place:
						{
							const auto now = w.body({ b.name, 0 });
							// a dynamic body is moved once, then it goes on by itself
							if (!now || (p.what == Port::What::Place && b.motion == physics::Motion::Dynamic && std::exchange(run.places[i], value) == value))
								break;
							std::optional<Vec>& vector = p.what == Port::What::Place ? change.at : change.velocity;
							if (!vector)
								vector = p.what == Port::What::Place ? now->at : now->velocity;
							(*vector)[p.axis] = (float)value;
							changed = true;
							break;
						}
						default: break;
						}
					}
					if (pushed)
						w.push(b.name, push);
					if (changed)
						w.set({ b.name, 0 }, change);
				}
				for (const Port& p : in)
					if (p.joint)
						if (const Value read = context.read(p.channel); !std::holds_alternative<std::monostate>(read))
							targets[p.joint - joints.data()] = (float)number_of(read) * p.joint->unit;
				// given again only when it changes, so that the bodies can come to rest
				run.motors.resize(joints.size(), NAN);
				for (size_t i = 0; i < joints.size(); i++)
					if (joints[i].motor.mode != physics::Motor::Mode::Off && std::isfinite(targets[i]) && run.motors[i] != targets[i])
					{
						physics::Motor motor = joints[i].motor;
						motor.target = run.motors[i] = targets[i];
						w.drive(joints[i].name, motor);
					}
			}

			void publish(Context& context, const World& w) const
			{
				for (const Port& p : out)
				{
					if (p.joint)
					{
						if (const auto value = w.joint_value(p.of))
							context.write({ p.channel, (double)(*value / p.joint->unit) });
						continue;
					}
					if (p.what == Port::What::Contact || p.what == Port::What::Touch)
					{
						bool touch = false, began = false;
						for (const physics::Contact& c : w.contacts())
						{
							const bool a = c.a.group == p.of && (p.with.empty() || c.b.group == p.with), b = c.b.group == p.of && (p.with.empty() || c.a.group == p.with);
							if (a || b)
								touch |= !c.ended, began |= c.began;
						}
						if (p.what == Port::What::Touch)
							context.write({ p.channel, touch });
						else if (began)
							context.write({ p.channel, true, Write::Operation::Emit });
						continue;
					}
					const auto body = w.body({ p.of, 0 });
					if (!body)
						continue;
					double value = 0.0;
					switch (p.what)
					{
					case Port::What::Position: value = body->at[p.axis]; break;
					case Port::What::Speed: value = body->velocity[p.axis]; break;
					case Port::What::Spin: value = body->spin[p.axis] / radian; break;
					// the part of the turn around the axis alone
					case Port::What::Angle: value = std::remainder(2.0 * std::atan2(body->turn[p.axis], body->turn[3]) / radian, 360.0); break;
					default: break;
					}
					context.write({ p.channel, value });
				}
			}

			void update(Context& context, std::any& state, double) const override
			{
				if (!state.has_value())
					state = std::make_shared<Run>(worlds);
				Run& run = *std::any_cast<std::shared_ptr<Run>&>(state);
				worlds.freeze(&run, false);
				if (World* w = ready(context, run))
				{
					publish(context, *w);
					drive(context, run, *w);
				}
				context.write({ probe, run.error });
			}

			void idle(Context&, std::any& state) const override
			{
				if (state.has_value())
					worlds.freeze(std::any_cast<std::shared_ptr<Run>&>(state).get(), true);
			}
		};
	}

	std::unique_ptr<Widget> create_physics(const json::Value& w, const Source& source)
	{
		if (!source.worlds || w.str("world").empty())
			return nullptr;
		auto made = std::make_unique<Physics>(*source.worlds);
		made->world = w.str("world"), made->reset = w.str("reset");
		made->settings.gravity = to_vec(read_vec(w.get("gravity"), { 0.0, -9.81, 0.0 }));
		made->settings.plane = w.flag("plane", false);
		made->settings.precision = std::clamp((int)w.num("precision", 1), 1, 8);
		int copies = 0;
		for (const json::Value& body : w.get("bodies").items)
			made->bodies.push_back(read_body(body)), copies += (int)made->bodies.back().places.size();
		for (const json::Value& joint : w.get("joints").items)
			made->joints.push_back(read_joint(joint));
		made->settings.bodies = std::max(made->settings.bodies, copies + 1024);		// some are left for the scripts
		static const char* const whats[] = { "force", "torque", "velocity", "place", "motor", "position", "speed", "angle", "spin", "joint", "contact", "touch" };
		static const char* const axes[] = { "x", "y", "z" };
		for (const bool written : { false, true })
			for (const json::Value& v : w.get(written ? "outputs" : "inputs").items)
			{
				Port p;
				const int what = index_of(whats, v.str("what"), -1);
				p.what = (Port::What)what;
				p.of = v.str("of"), p.with = v.str("with"), p.channel = v.str("channel");
				p.axis = index_of(axes, v.str("axis"), 0);
				if (what < 0 || p.channel.empty() || (p.what > Port::What::Motor) != written)
					continue;
				if (p.what == Port::What::Motor || p.what == Port::What::Joint)
				{
					const auto it = std::find_if(made->joints.begin(), made->joints.end(), [&](const Joint& j) { return j.name == p.of; });
					if (it == made->joints.end())
						continue;
					p.joint = &*it;
				}
				(written ? made->out : made->in).push_back(std::move(p));
			}
		// what makes the world; the colours, the camera and the channels leave it as it runs
		json::Value what = json::Value::object();
		for (const char* key : { "world", "gravity", "plane", "precision", "bodies", "joints" })
			what.set(key, w.get(key));
		for (auto& [key, value] : what.members)
			if (key == "bodies")
				for (json::Value& body : value.items)
					std::erase_if(body.members, [](const auto& m) { return m.first == "color"; });
		made->description = json::dump(what, false);
		return made;
	}
}
