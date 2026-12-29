// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/world.h"
#include "physics/jolt/impl.h"
#include "physics/jolt/shapes.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace physics
{
	bool is_finite(std::span<const float> values)
	{
		return std::all_of(values.begin(), values.end(), [](float v) { return std::isfinite(v); });
	}

	bool make_unit(std::span<float, 4> turn)
	{
		const float length = std::sqrt(turn[0] * turn[0] + turn[1] * turn[1] + turn[2] * turn[2] + turn[3] * turn[3]);
		if (!std::isfinite(length) || length < 1e-6f)
			return false;
		for (float& v : turn)
			v /= length;
		return true;
	}

	World::Impl::Impl(const Settings& s) : settings(s)
	{
		settings.bodies = std::clamp(settings.bodies, 1, 1000000);
		settings.precision = std::clamp(settings.precision, 1, 16);
		if (!is_finite(settings.gravity))
			settings.gravity = Settings().gravity;
		// a packed heap has about three contacts per body; the pairs are those of the boxes around, more numerous
		const JPH::uint bodies = (JPH::uint)settings.bodies, contacts = std::max(1024u, bodies * 4), pairs = std::max(1024u, bodies * 8);
		system.Init(bodies, 0, pairs, contacts, layers, layers, layers);
		system.SetGravity(to_jolt(settings.gravity));
		system.SetContactListener(&touches);
		system.SetSoftBodyContactListener(&touches);
	}

	const World::Impl::Group* World::Impl::find(std::string_view group) const
	{
		const auto it = groups.find(group);
		return it == groups.end() ? nullptr : &it->second;
	}

	const JPH::BodyID* World::Impl::find(BodyRef body, uint64_t* key_of) const
	{
		const Group* group = find(body.group);
		if (!group || body.index < 0 || body.index >= (int)group->bodies.size())
			return nullptr;
		if (key_of)
			*key_of = key(*group, body.index);
		return &group->bodies[body.index];
	}

	JPH::BodyID World::Impl::id_of(uint64_t key) const
	{
		const auto it = by_serial.find((uint32_t)(key >> 32));
		return it == by_serial.end() ? JPH::BodyID() : it->second->second.bodies[(uint32_t)key];
	}

	BodyRef World::Impl::name_of(uint64_t key) const
	{
		const auto it = by_serial.find((uint32_t)(key >> 32));
		return it == by_serial.end() ? BodyRef{} : BodyRef{ it->second->first, (int)(uint32_t)key };
	}

	void World::Impl::read_places(Group& group)
	{
		const JPH::BodyInterface& bodies = system.GetBodyInterfaceNoLock();
		for (size_t i = 0; i < group.bodies.size(); i++)
		{
			JPH::RVec3 at;
			JPH::Quat turn;
			bodies.GetPositionAndRotation(group.bodies[i], at, turn);
			JPH::Vec3(at).StoreFloat3((JPH::Float3*)group.places[i].at);
			turn.StoreFloat4((JPH::Float4*)group.places[i].turn);
		}
	}

	World::World(const Settings& settings) : _impl(std::make_unique<Impl>(settings)) {}
	World::~World() = default;
	const Settings& World::settings() const { return _impl->settings; }

	std::string World::spawn(std::string_view name, const Shape& shape, std::span<const Transform> places, Motion motion, const Material& material)
	{
		Impl& w = *_impl;
		if (name.empty())
			return "a group has a name";
		if (has(name))
			return "the group " + std::string(name) + " exists already";
		if (places.empty())
			return "a group has one body or more";
		if (w.system.GetNumBodies() + places.size() > (size_t)w.settings.bodies)
			return "the world is full: " + std::to_string(w.settings.bodies) + " bodies at most";
		const bool fixed_shape = shape.kind == Shape::Kind::Mesh || shape.kind == Shape::Kind::Relief;
		if (fixed_shape && motion != Motion::Static)
			return "a mesh or a relief is static";
		if (motion == Motion::Dynamic && !(material.mass > 0.0f && std::isfinite(material.mass)))
			return "the mass is above 0";
		if (!std::isfinite(material.friction) || material.friction < 0.0f || !std::isfinite(material.bounce) || material.bounce < 0.0f)
			return "friction and bounce are 0 or more";
		Impl::Group group;
		group.motion = motion;
		group.places.assign(places.begin(), places.end());
		for (Transform& place : group.places)
			if (!is_finite(place.at) || !std::isfinite(place.scale) || place.scale <= 0.0f || !make_unit(place.turn))
				return "a place has three numbers, a scale above 0 and a quaternion";

		std::string error;
		const JPH::ShapeRefC whole = make_shape(shape, error);
		if (!whole)
			return error;

		JPH::BodyCreationSettings body;
		body.mObjectLayer = motion == Motion::Static ? layer::still : motion == Motion::Sensor ? layer::sensor : layer::moving;
		body.mMotionType = motion == Motion::Static ? JPH::EMotionType::Static : motion == Motion::Dynamic ? JPH::EMotionType::Dynamic : JPH::EMotionType::Kinematic;
		body.mFriction = material.friction, body.mRestitution = material.bounce;
		body.mMotionQuality = material.fast ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;
		if (motion == Motion::Sensor)
		{
			// awake, it also sees the bodies at rest and the kinematic ones
			body.mIsSensor = body.mCollideKinematicVsNonDynamic = true;
			body.mAllowSleeping = false;
		}
		if (motion == Motion::Dynamic)
		{
			body.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
			body.mMassPropertiesOverride.mMass = material.mass;
			if (w.settings.plane)
				body.mAllowedDOFs = JPH::EAllowedDOFs::Plane2D;
		}

		JPH::BodyInterface& bodies = w.system.GetBodyInterface();
		group.serial = ++w.last_serial;				// from 1: the key 0 is the world
		group.bodies.reserve(places.size());
		JPH::ShapeRefC scaled = whole;
		float scale = 1.0f;							// of `scaled`: neighbours often have the same
		for (const Transform& place : group.places)
		{
			if (place.scale != scale)
				scaled = scale_shape(whole, scale = place.scale, error);
			JPH::Body* made = nullptr;
			if (scaled)
			{
				body.SetShape(scaled);
				body.mPosition = JPH::RVec3(place.at[0], place.at[1], place.at[2]);
				body.mRotation = JPH::Quat(place.turn[0], place.turn[1], place.turn[2], place.turn[3]);
				body.mUserData = Impl::key(group, (int)group.bodies.size());
				made = bodies.CreateBody(body);
			}
			if (!made)
			{
				bodies.DestroyBodies(group.bodies.data(), (int)group.bodies.size());
				return error.empty() ? "the world is full" : error;
			}
			group.bodies.push_back(made->GetID());
		}
		// adding sorts the identifiers: the group keeps its own order
		std::vector<JPH::BodyID> added = group.bodies;
		const JPH::BodyInterface::AddState state = bodies.AddBodiesPrepare(added.data(), (int)added.size());
		bodies.AddBodiesFinalize(added.data(), (int)added.size(), state, motion == Motion::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
		const auto entry = w.groups.emplace(name, std::move(group)).first;
		w.by_serial[entry->second.serial] = &*entry;
		return std::string();
	}

	bool World::remove(std::string_view name)
	{
		Impl& w = *_impl;
		const auto it = w.groups.find(name);
		if (it == w.groups.end())
		{
			const auto car = w.cars.find(name);
			if (car == w.cars.end())
				return false;
			w.drop(car);
			return true;
		}
		const uint32_t serial = it->second.serial;
		auto mine = [serial](uint64_t key) { return (uint32_t)(key >> 32) == serial; };
		for (auto join = w.joints.begin(); join != w.joints.end();)
		{
			const auto next = std::next(join);
			if (mine(join->second.a) || mine(join->second.b))
				w.drop(join);
			join = next;
		}
		for (auto car = w.cars.begin(); car != w.cars.end();)
		{
			const auto next = std::next(car);
			if (mine(car->second.body))
				w.drop(car);
			car = next;
		}
		std::erase_if(w.moves, [&](const auto& move) { return mine(move.first); });
		std::erase_if(w.contacts, [&](const Contact& c) { return c.a.group == it->first || c.b.group == it->first; });
		w.touches.forget(serial);
		// what rests on them must fall
		JPH::BodyInterface& bodies = w.system.GetBodyInterface();
		for (const JPH::BodyID& id : it->second.bodies)
			bodies.ActivateBodiesInAABox(bodies.GetTransformedShape(id).GetWorldSpaceBounds(), {}, {});
		bodies.RemoveBodies(it->second.bodies.data(), (int)it->second.bodies.size());
		bodies.DestroyBodies(it->second.bodies.data(), (int)it->second.bodies.size());
		if (const auto walker = w.walkers.find(name); walker != w.walkers.end())
			w.walkers.erase(walker);
		if (const auto sheet = w.sheets.find(name); sheet != w.sheets.end())
			w.sheets.erase(sheet);
		w.by_serial.erase(serial);
		w.groups.erase(it);
		return true;
	}

	bool World::has(std::string_view group) const { return _impl->find(group) || _impl->cars.contains(group); }

	std::span<const Transform> World::transforms(std::string_view group) const
	{
		const Impl::Group* found = _impl->find(group);
		if (const auto car = _impl->cars.find(group); car != _impl->cars.end())
			return car->second.wheels;
		return found ? std::span<const Transform>(found->places) : std::span<const Transform>();
	}

	std::optional<BodyState> World::body(BodyRef body) const
	{
		const JPH::BodyID* id = _impl->find(body);
		if (!id)
			return std::nullopt;
		const JPH::BodyInterface& bodies = _impl->system.GetBodyInterface();
		JPH::RVec3 at;
		JPH::Quat turn;
		JPH::Vec3 velocity, spin;
		bodies.GetPositionAndRotation(*id, at, turn);
		bodies.GetLinearAndAngularVelocity(*id, velocity, spin);
		if (const auto walker = _impl->walkers.find(body.group); walker != _impl->walkers.end())
			velocity = walker->second.character->GetLinearVelocity();
		return BodyState{ from_jolt(JPH::Vec3(at)), from_jolt(turn), from_jolt(velocity), from_jolt(spin), bodies.IsActive(*id) };
	}

	bool World::set(BodyRef body, const BodyChange& change)
	{
		Impl& w = *_impl;
		uint64_t key = 0;
		const JPH::BodyID* id = w.find(body, &key);
		std::optional<Quat> unit = change.turn;
		if (!id || (change.at && !is_finite(*change.at)) || (unit && !make_unit(*unit)) || (change.velocity && !is_finite(*change.velocity))
			|| (change.spin && !is_finite(*change.spin)))
			return false;
		Impl::Group& group = w.by_serial[(uint32_t)(key >> 32)]->second;
		JPH::BodyInterface& bodies = w.system.GetBodyInterface();
		const auto walker = w.walkers.find(body.group);
		const bool walks = walker != w.walkers.end();
		const auto sheet = w.sheets.find(body.group);
		const bool soft = sheet != w.sheets.end();
		if (change.at || unit)
		{
			JPH::RVec3 at;
			JPH::Quat turn;
			bodies.GetPositionAndRotation(*id, at, turn);
			if (const auto it = w.moves.find(key); it != w.moves.end())
				at = JPH::RVec3(it->second.at), turn = it->second.turn;
			if (change.at)
				at = JPH::RVec3(to_jolt(*change.at));
			if (unit)
				turn = to_jolt(*unit);
			if (group.motion == Motion::Kinematic && !walks)
				w.moves[key] = { JPH::Vec3(at), turn };
			else
			{
				bodies.SetPositionAndRotation(*id, at, turn, group.motion == Motion::Static ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
				Transform& place = group.places[body.index];
				JPH::Vec3(at).StoreFloat3((JPH::Float3*)place.at);
				turn.StoreFloat4((JPH::Float4*)place.turn);
				if (walks)
					walker->second.character->SetPosition(at), walker->second.depth = JPH::Vec3(at).GetZ();
				if (soft)
				{
					w.read_points(group, sheet->second);
					for (auto& [point, goal] : sheet->second.pins)
						goal = to_jolt(sheet->second.points[point]);
				}
			}
		}
		if (walks)
		{
			if (change.velocity)
				walker->second.character->SetLinearVelocity(to_jolt(*change.velocity));
		}
		else if (soft)
		{
			if (change.velocity)
			{
				const JPH::Vec3 velocity = bodies.GetRotation(*id).Conjugated() * to_jolt(*change.velocity);
				for (JPH::SoftBodyVertex& point : w.motion_of(group).GetVertices())
					point.mVelocity = velocity;
				bodies.ActivateBody(*id);
			}
		}
		else if (group.motion != Motion::Static)
		{
			if (change.velocity)
				bodies.SetLinearVelocity(*id, to_jolt(*change.velocity));
			if (change.spin)
				bodies.SetAngularVelocity(*id, to_jolt(*change.spin));
		}
		return true;
	}

	bool World::push(std::string_view name, const Push& push, int index)
	{
		const Impl::Group* group = _impl->find(name);
		if (!group || group->motion != Motion::Dynamic || index < -1 || index >= (int)group->bodies.size()
			|| !is_finite(push.force) || !is_finite(push.torque) || !is_finite(push.impulse))
			return false;
		const JPH::Vec3 force = to_jolt(push.force), torque = to_jolt(push.torque), impulse = to_jolt(push.impulse);
		// nothing to do must not wake the bodies up
		const bool lasting = !(force.IsNearZero(0.0f) && torque.IsNearZero(0.0f));
		bool sudden = !impulse.IsNearZero(0.0f);
		JPH::BodyInterface& bodies = _impl->system.GetBodyInterface();
		if (const auto sheet = _impl->sheets.find(name); sudden && sheet != _impl->sheets.end())
		{
			// shared between the points, which all have the same mass
			const JPH::BodyID id = group->bodies.front();
			const JPH::Vec3 change = bodies.GetRotation(id).Conjugated() * impulse * (sheet->second.inverse_mass / (float)sheet->second.points.size());
			for (JPH::SoftBodyVertex& point : _impl->motion_of(*group).GetVertices())
				point.mVelocity += change;
			bodies.ActivateBody(id);
			sudden = false;
		}
		const size_t first = index < 0 ? 0 : (size_t)index, last = index < 0 ? group->bodies.size() : first + 1;
		for (size_t i = first; i < last; i++)
		{
			if (lasting)
				bodies.AddForceAndTorque(group->bodies[i], force, torque);
			if (sudden)
				bodies.AddImpulse(group->bodies[i], impulse);
		}
		return true;
	}

	bool World::push(std::string_view name, std::span<const Force> forces)
	{
		const Impl::Group* group = _impl->find(name);
		if (!group || group->motion != Motion::Dynamic || forces.size() != group->bodies.size())
			return false;
		JPH::BodyInterface& bodies = _impl->system.GetBodyInterface();
		for (size_t i = 0; i < forces.size(); i++)
		{
			const JPH::Vec3 force(forces[i].force[0], forces[i].force[1], forces[i].force[2]), torque(forces[i].torque[0], forces[i].torque[1], forces[i].torque[2]);
			if (is_finite(forces[i].force) && is_finite(forces[i].torque) && !(force.IsNearZero(0.0f) && torque.IsNearZero(0.0f)))
				bodies.AddForceAndTorque(group->bodies[i], force, torque);
		}
		return true;
	}

	const std::vector<Contact>& World::contacts() const { return _impl->contacts; }

	Stats World::stats() const
	{
		const Impl& w = *_impl;
		return { (int)w.system.GetNumBodies(), (int)(w.system.GetNumActiveBodies(JPH::EBodyType::RigidBody) + w.system.GetNumActiveBodies(JPH::EBodyType::SoftBody)), (int)w.contacts.size(), w.milliseconds, w.full };
	}

	void World::step(double dt)
	{
		if (!(dt > 0.0) || !std::isfinite(dt))
			return;
		Impl& w = *_impl;
		const auto start = std::chrono::steady_clock::now();
		JPH::BodyInterface& bodies = w.system.GetBodyInterface();
		for (const auto& [key, move] : w.moves)
			bodies.MoveKinematic(w.id_of(key), JPH::RVec3(move.at), move.turn, (float)dt);
		w.move_characters((float)dt);				// after the moves: they follow what carries them
		w.drive_vehicles((float)dt);
		w.move_soft((float)dt);
		const int steps = std::clamp((int)std::ceil(dt * 60.0 * w.settings.precision - 1e-3), 1, 64);
		w.full = w.system.Update((float)dt, steps, &w.runtime->memory(), &w.runtime->jobs()) != JPH::EPhysicsUpdateError::None;
		for (const auto& [key, move] : w.moves)		// arrived: it stays there
			bodies.SetLinearAndAngularVelocity(w.id_of(key), JPH::Vec3::sZero(), JPH::Vec3::sZero());
		w.moves.clear();

		for (auto& [name, group] : w.groups)
			if (group.motion != Motion::Static)
				w.read_places(group);
		for (auto& [name, car] : w.cars)
			w.read_wheels(car);
		for (auto& [name, sheet] : w.sheets)
			w.read_points(w.groups.find(name)->second, sheet);
		w.touches.finish([&](const Touch& t) { return !bodies.IsActive(w.id_of(t.a)) && !bodies.IsActive(w.id_of(t.b)); });
		w.contacts.clear();
		for (const Touch& t : w.touches.touches())
			w.contacts.push_back({ w.name_of(t.a), w.name_of(t.b), from_jolt(t.at), from_jolt(t.normal), t.began, t.ended, t.sensor });
		w.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	}
}
