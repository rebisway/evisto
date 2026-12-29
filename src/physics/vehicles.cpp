// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/impl.h"
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <algorithm>
#include <cmath>

namespace physics
{
	namespace
	{
		constexpr float steering_speed = 4.0f;		// of the steering wheel, whose places go from -1 to 1, per second
		constexpr float turning = 1.0f;				// greatest sideways acceleration the steering asks for, in weights, at a grip of 1

		JPH::WheeledVehicleController& controller_of(JPH::VehicleConstraint& constraint)
		{
			return *static_cast<JPH::WheeledVehicleController*>(constraint.GetController());
		}

		float speed_of(const JPH::VehicleConstraint& constraint)
		{
			const JPH::Body& body = *constraint.GetVehicleBody();
			return body.GetLinearVelocity().Dot(body.GetRotation().RotateAxisZ());
		}
	}

	std::string World::add_vehicle(std::string_view name, const Vehicle& v)
	{
		Impl& w = *_impl;
		if (name.empty() || has(name))
			return "a vehicle has a name of its own";
		Impl::Car car;
		const JPH::BodyID* id = w.find(v.body, &car.body);
		if (!id || w.by_serial[(uint32_t)(car.body >> 32)]->second.motion != Motion::Dynamic || w.sheets.contains(v.body.group) || w.settings.plane)
			return "a vehicle has a dynamic body, in a world which is not a plane";
		if (std::any_of(w.cars.begin(), w.cars.end(), [&](const auto& other) { return other.second.body == car.body; }))
			return "this body has wheels already";
		if (v.wheels.size() < 3 || v.wheels.size() > 32 || !std::all_of(v.wheels.begin(), v.wheels.end(), [](const Vec& at) { return is_finite(at); }))
			return "a vehicle has 3 to 32 wheels, each one at (x, y, z)";
		if (!is_finite(std::array{ v.radius, v.width, v.steer, v.torque, v.travel, v.suspension, v.grip }) || !(v.radius > 0.0f) || !(v.width > 0.0f)
			|| !(v.travel > 0.0f) || !(v.suspension > 0.0f) || !(v.grip > 0.0f) || v.torque < 0.0f || v.steer < 0.0f || v.steer >= 1.57f)
			return "radius, width, travel, suspension and grip are above 0, torque is 0 or more, and steer below a right angle";

		// the axles: two wheels face to face, or one alone
		struct Axle { int one, other; float z; };
		std::vector<Axle> axles;
		std::vector<bool> taken(v.wheels.size());
		float front = v.wheels[0][2], rear = front, height = 0.0f;
		for (size_t i = 0; i < v.wheels.size(); i++)
		{
			const Vec& at = v.wheels[i];
			front = std::max(front, at[2]), rear = std::min(rear, at[2]), height += at[1] / (float)v.wheels.size();
			if (taken[i])
				continue;
			Axle axle{ (int)i, -1, at[2] };
			for (size_t k = i + 1; k < v.wheels.size() && axle.other < 0; k++)
				if (!taken[k] && std::fabs(v.wheels[k][2] - at[2]) < 0.5f * v.radius && v.wheels[k][0] * at[0] < 0.0f)
					axle.other = (int)k, taken[k] = true;
			axles.push_back(axle);
		}
		const float middle = 0.5f * (front + rear);
		car.length = front - rear;
		if (car.length < v.radius)
			return "the wheels are along the z of the body, some in front of the others";
		auto ahead = [&](float z) { return z > middle + 0.1f * car.length; };
		auto behind = [&](float z) { return z < middle - 0.1f * car.length; };

		float mass = 0.0f;
		{
			const JPH::BodyLockRead lock(w.system.GetBodyLockInterface(), *id);
			mass = 1.0f / lock.GetBody().GetMotionProperties()->GetInverseMass();
		}
		// Jolt's settings suit a car of 1500 kg on wheels of 0.3 m
		const float size = mass / 1500.0f, lever = size * v.radius / 0.3f;
		const float weight = std::fabs(w.system.GetGravity().GetY());
		// how far the weight presses the springs, out of their whole travel
		const float pulse = 2.0f * JPH::JPH_PI * v.suspension;
		const float sag = std::min(weight / (pulse * pulse), 0.6f * v.travel);
		JPH::VehicleConstraintSettings settings;
		for (const Vec& at : v.wheels)
		{
			auto* wheel = new JPH::WheelSettingsWV;
			wheel->mPosition = to_jolt(at) + JPH::Vec3(0.0f, v.travel - sag, 0.0f);
			wheel->mSuspensionMinLength = 0.0f, wheel->mSuspensionMaxLength = v.travel;
			wheel->mSuspensionSpring = JPH::SpringSettings(JPH::ESpringMode::FrequencyAndDamping, v.suspension, 0.5f);
			wheel->mRadius = v.radius, wheel->mWidth = v.width;
			wheel->mInertia *= size * (v.radius / 0.3f) * (v.radius / 0.3f);
			wheel->mMaxSteerAngle = ahead(at[2]) ? v.steer : 0.0f;
			wheel->mMaxBrakeTorque *= lever;
			wheel->mMaxHandBrakeTorque *= behind(at[2]) ? lever : 0.0f;
			for (JPH::LinearCurve* curve : { &wheel->mLongitudinalFriction, &wheel->mLateralFriction })
				for (JPH::LinearCurve::Point& point : curve->mPoints)
					point.mY *= v.grip;
			settings.mWheels.push_back(wheel);
		}
		// no anti-roll bars: those of Jolt make heavy vehicles bounce, then roll over
		auto* controller = new JPH::WheeledVehicleControllerSettings;
		settings.mController = controller;
		controller->mEngine.mMaxTorque = v.torque > 0.0f ? v.torque : 300.0f * lever;		// just below what makes the wheels spin
		controller->mEngine.mInertia *= size;
		controller->mTransmission.mClutchStrength *= size;
		for (const Axle& axle : axles)
		{
			if (v.drive == Vehicle::Drive::Front ? !ahead(axle.z) : v.drive == Vehicle::Drive::Rear && !behind(axle.z))
				continue;
			JPH::VehicleDifferentialSettings& driven = controller->mDifferentials.emplace_back();
			driven.mLeftWheel = axle.one, driven.mRightWheel = axle.other;
		}
		for (JPH::VehicleDifferentialSettings& driven : controller->mDifferentials)
			driven.mEngineTorqueRatio = 1.0f / (float)controller->mDifferentials.size();

		// a low centre of mass: it does not roll over in a bend
		JPH::BodyInterface& bodies = w.system.GetBodyInterface();
		const JPH::ShapeRefC shape = bodies.GetShape(*id);
		const JPH::Vec3 center = shape->GetCenterOfMass(), lower(0.0f, std::min(height - center.GetY(), 0.0f), 0.0f);
		bodies.SetShape(*id, new JPH::OffsetCenterOfMassShape(shape, lower), false, JPH::EActivation::Activate);
		for (auto& [joint, join] : w.joints)
			join.constraint->NotifyShapeChanged(*id, lower);
		{
			const JPH::BodyLockWrite lock(w.system.GetBodyLockInterface(), *id);
			car.constraint = new JPH::VehicleConstraint(lock.GetBody(), settings);
		}
		static const OnlySolid only_solid;
		JPH::Ref<JPH::VehicleCollisionTester> tester = new JPH::VehicleCollisionTesterCastCylinder(layer::moving);
		tester->SetObjectLayerFilter(&only_solid);
		car.constraint->SetVehicleCollisionTester(tester);
		w.system.AddConstraint(car.constraint);
		w.system.AddStepListener(car.constraint);
		car.steer = v.steer, car.grip = v.grip;
		car.wheels.resize(v.wheels.size());
		w.read_wheels(car);
		w.cars.emplace(name, std::move(car));
		return std::string();
	}

	bool World::pilot(std::string_view name, const Pedals& pedals)
	{
		const auto it = _impl->cars.find(name);
		if (it == _impl->cars.end() || !is_finite(std::array{ pedals.gas, pedals.turn, pedals.brake, pedals.handbrake }))
			return false;
		it->second.pedals = { std::clamp(pedals.gas, -1.0f, 1.0f), std::clamp(pedals.turn, -1.0f, 1.0f), std::clamp(pedals.brake, 0.0f, 1.0f),
			std::clamp(pedals.handbrake, 0.0f, 1.0f) };
		return true;
	}

	std::optional<VehicleState> World::vehicle(std::string_view name) const
	{
		const auto it = _impl->cars.find(name);
		if (it == _impl->cars.end())
			return std::nullopt;
		JPH::VehicleConstraint& constraint = *it->second.constraint;
		JPH::WheeledVehicleController& controller = controller_of(constraint);
		const JPH::Wheels& wheels = constraint.GetWheels();
		return VehicleState{ speed_of(constraint), controller.GetEngine().GetCurrentRPM(), controller.GetTransmission().GetCurrentGear(),
			(int)std::count_if(wheels.begin(), wheels.end(), [](const JPH::Wheel* wheel) { return wheel->HasContact(); }) };
	}

	void World::Impl::drop(std::map<std::string, Car, std::less<>>::iterator car)
	{
		system.GetBodyInterface().ActivateBody(id_of(car->second.body));
		system.RemoveStepListener(car->second.constraint);
		system.RemoveConstraint(car->second.constraint);
		cars.erase(car);
	}

	void World::Impl::drive_vehicles(float dt)
	{
		for (auto& [name, car] : cars)
		{
			const float speed = speed_of(*car.constraint);
			Pedals now = car.pedals;
			if (now.gas * speed < 0.0f && std::fabs(speed) > 0.5f)
				now.brake = std::max(now.brake, std::fabs(now.gas)), now.gas = 0.0f;
			if (now.handbrake > 0.0f)
				now.gas = 0.0f;
			// the faster, the less the wheels turn: more would only make them slide
			const float most = std::atan(turning * car.grip * std::fabs(system.GetGravity().GetY()) * car.length / std::max(speed * speed, 1e-3f));
			const float wanted = now.turn * (car.steer > 0.0f ? std::min(most / car.steer, 1.0f) : 0.0f);
			car.turn += std::clamp(wanted - car.turn, -steering_speed * dt, steering_speed * dt);
			// the right of Jolt is towards -x
			controller_of(*car.constraint).SetDriverInput(now.gas, -car.turn, now.brake, now.handbrake);
			if (now.gas != 0.0f || now.turn != 0.0f)
				system.GetBodyInterface().ActivateBody(id_of(car.body));
		}
	}

	void World::Impl::read_wheels(Car& car)
	{
		for (size_t i = 0; i < car.wheels.size(); i++)
		{
			const JPH::RMat44 place = car.constraint->GetWheelWorldTransform((JPH::uint)i, JPH::Vec3::sAxisY(), JPH::Vec3::sAxisX());
			JPH::Vec3(place.GetTranslation()).StoreFloat3((JPH::Float3*)car.wheels[i].at);
			place.GetQuaternion().Normalized().StoreFloat4((JPH::Float4*)car.wheels[i].turn);
		}
	}
}
