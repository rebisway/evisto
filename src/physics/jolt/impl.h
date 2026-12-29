// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What a World holds; for the sources of src/physics/ only

#pragma once
#include "physics/world.h"
#include "physics/jolt/contacts.h"
#include "physics/jolt/runtime.h"
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/GroupFilter.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <functional>
#include <map>
#include <set>
#include <unordered_map>
#include <utility>

namespace physics
{
	inline JPH::Vec3 to_jolt(const Vec& v) { return JPH::Vec3(v[0], v[1], v[2]); }
	inline JPH::Quat to_jolt(const Quat& q) { return JPH::Quat(q[0], q[1], q[2], q[3]); }
	inline Vec from_jolt(JPH::Vec3Arg v) { return { v.GetX(), v.GetY(), v.GetZ() }; }
	inline Quat from_jolt(JPH::QuatArg q) { return { q.GetX(), q.GetY(), q.GetZ(), q.GetW() }; }
	bool is_finite(std::span<const float> values);
	// Makes it a unit quaternion; false when it cannot be one
	bool make_unit(std::span<float, 4> turn);

	// The pairs of joined bodies which go through each other
	class JointFilter final : public JPH::GroupFilter
	{
	public:
		using Pair = std::pair<uint64_t, uint64_t>;
		static Pair pair(uint64_t a, uint64_t b) { return a < b ? Pair(a, b) : Pair(b, a); }
		bool CanCollide(const JPH::CollisionGroup& a, const JPH::CollisionGroup& b) const override;

		std::multiset<Pair> pairs;
	};

	class NoSensor final : public JPH::ObjectLayerFilter
	{
	public:
		bool ShouldCollide(JPH::ObjectLayer l) const override { return l != layer::sensor; }
	};

	// What characters and wheels stand on: they go through sensors, and push the soft bodies aside
	class OnlySolid final : public JPH::ObjectLayerFilter
	{
	public:
		bool ShouldCollide(JPH::ObjectLayer l) const override { return l != layer::sensor && l != layer::soft; }
	};

	struct World::Impl
	{
		struct Group
		{
			uint32_t serial = 0;
			Motion motion = Motion::Static;
			std::vector<JPH::BodyID> bodies;
			std::vector<Transform> places;
		};
		struct Join
		{
			JPH::Ref<JPH::TwoBodyConstraint> constraint;
			Joint::Kind kind = Joint::Kind::Point;
			uint64_t a = 0, b = 0;					// keys; 0: the world
			bool apart = false;						// the pair is in the filter
		};
		// Beside the body of its group, which follows it
		struct Walker
		{
			JPH::Ref<JPH::CharacterVirtual> character;
			float step = 0.0f, depth = 0.0f;		// highest step; z it keeps in a plane world
			JPH::Vec3 wanted = JPH::Vec3::sZero();	// horizontal velocity
			float jump = 0.0f;						// height; 0: none
		};
		struct Car
		{
			JPH::Ref<JPH::VehicleConstraint> constraint;
			uint64_t body = 0;						// key
			float steer = 0.0f, grip = 0.0f, length = 0.0f;		// greatest angle; from the front wheels to the rear ones
			float turn = 0.0f;						// present place of the steering wheel
			Pedals pedals;
			std::vector<Transform> wheels;
		};
		// Beside the body of its group
		struct Sheet
		{
			std::vector<Vec> points;				// in the world, as the last step left them
			std::vector<uint32_t> triangles;
			std::vector<std::array<float, 2>> uvs;
			float thickness = 0.0f, inverse_mass = 0.0f;		// of a point
			std::map<int, JPH::Vec3> pins;			// and where they go
		};
		struct Move { JPH::Vec3 at; JPH::Quat turn; };

		explicit Impl(const Settings& s);
		static uint64_t key(const Group& group, int index) { return (uint64_t)group.serial << 32 | (uint32_t)index; }
		const Group* find(std::string_view group) const;
		// Null when there is no such body
		const JPH::BodyID* find(BodyRef body, uint64_t* key = nullptr) const;
		JPH::BodyID id_of(uint64_t key) const;
		BodyRef name_of(uint64_t key) const;
		void read_places(Group& group);
		void move_characters(float dt);
		void drive_vehicles(float dt);
		static void read_wheels(Car& car);
		// The pins and the wind, before a step
		void move_soft(float dt);
		// `flow`: velocity of the air, seen by the body
		static void blow(const Sheet& sheet, JPH::SoftBodyMotionProperties& motion, JPH::Vec3Arg flow, float dt);
		void read_points(const Group& group, Sheet& sheet) const;
		JPH::SoftBodyMotionProperties& motion_of(const Group& group) const;		// of a soft body
		void drop(std::map<std::string, Car, std::less<>>::iterator car);
		void drop(std::map<std::string, Join, std::less<>>::iterator join);

		Settings settings;
		std::shared_ptr<Runtime> runtime = Runtime::get();		// goes last
		Layers layers;
		JPH::Ref<JointFilter> filter = new JointFilter;
		JPH::PhysicsSystem system;
		Contacts touches{ system.GetBodyInterfaceNoLock() };
		std::map<std::string, Group, std::less<>> groups;
		std::unordered_map<uint32_t, std::pair<const std::string, Group>*> by_serial;
		std::map<std::string, Join, std::less<>> joints;
		std::map<std::string, Walker, std::less<>> walkers;		// by the name of their group
		std::map<std::string, Car, std::less<>> cars;
		std::map<std::string, Sheet, std::less<>> sheets;		// by the name of their group
		JPH::Vec3 air = JPH::Vec3::sZero();			// velocity of the wind
		std::map<uint64_t, Move> moves;				// of kinematic bodies, for the next step
		std::vector<Contact> contacts;
		uint32_t last_serial = 0;
		double milliseconds = 0.0;
		bool full = false;
	};
}
