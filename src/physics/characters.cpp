// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/impl.h"
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <algorithm>
#include <cmath>

namespace physics
{
	namespace
	{
		constexpr float air_control = 20.0f;		// change of the horizontal velocity in the air, in m/s2
	}

	std::string World::add_character(std::string_view name, const Character& c, const Vec& at)
	{
		if (!is_finite(std::array{ c.radius, c.height, c.mass, c.strength, c.step, c.slope }) || !(c.radius > 0.0f) || !(c.height > 2.0f * c.radius))
			return "a character is higher than twice its radius";
		if (!(c.mass > 0.0f) || c.strength < 0.0f || c.step < 0.0f || c.slope < 0.0f || c.slope >= 1.57f)
			return "a character has a mass above 0, a strength and a step of 0 or more, and a slope below a right angle";
		const Transform place{ { at[0], at[1], at[2] } };
		const std::string error = spawn(name, { Shape::Kind::Capsule, { c.radius, c.height, 0.0f } }, { &place, 1 }, Motion::Kinematic);
		if (!error.empty())
			return error;
		Impl& w = *_impl;
		JPH::CharacterVirtualSettings settings;
		settings.mShape = new JPH::CapsuleShape(0.5f * c.height - c.radius, c.radius);
		settings.mMass = c.mass, settings.mMaxStrength = c.strength, settings.mMaxSlopeAngle = c.slope;
		// only what touches the lower half-sphere carries it
		settings.mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), 0.5f * c.height - c.radius);
		Impl::Walker walker;
		walker.character = new JPH::CharacterVirtual(&settings, JPH::RVec3(to_jolt(at)), JPH::Quat::sIdentity(), 0, &w.system);
		walker.step = c.step, walker.depth = at[2];
		w.walkers.emplace(name, std::move(walker));
		return std::string();
	}

	bool World::walk(std::string_view name, const Vec& velocity, float jump)
	{
		const auto it = _impl->walkers.find(name);
		if (it == _impl->walkers.end() || !is_finite(velocity) || !std::isfinite(jump) || jump < 0.0f)
			return false;
		it->second.wanted = JPH::Vec3(velocity[0], 0.0f, _impl->settings.plane ? 0.0f : velocity[2]);
		it->second.jump = std::max(it->second.jump, jump);		// kept until a step, whatever is asked in between
		return true;
	}

	bool World::on_ground(std::string_view name) const
	{
		const auto it = _impl->walkers.find(name);
		return it != _impl->walkers.end() && it->second.character->GetGroundState() == JPH::CharacterBase::EGroundState::OnGround;
	}

	void World::Impl::move_characters(float dt)
	{
		const JPH::Vec3 gravity = system.GetGravity(), up = JPH::Vec3::sAxisY();
		const int steps = std::clamp((int)std::ceil(dt * 60.0f - 1e-3f), 1, 64);
		const float part = dt / (float)steps;
		JPH::BodyInterface& bodies = system.GetBodyInterface();
		for (auto& [name, walker] : walkers)
		{
			JPH::CharacterVirtual& character = *walker.character;
			Group& group = groups.find(name)->second;
			const JPH::BodyID own = group.bodies.front();
			const JPH::IgnoreSingleBodyFilter others(own);
			JPH::CharacterVirtual::ExtendedUpdateSettings way;
			way.mWalkStairsStepUp = walker.step * up, way.mStickToFloorStepDown = -walker.step * up;
			for (int i = 0; i < steps; i++)
			{
				character.UpdateGroundVelocity();
				const JPH::Vec3 ground = character.GetGroundVelocity();
				JPH::Vec3 velocity = character.GetLinearVelocity();
				// not when it has just been thrown up
				if (character.GetGroundState() == JPH::CharacterBase::EGroundState::OnGround && velocity.GetY() - ground.GetY() < 0.1f)
				{
					velocity = ground + walker.wanted;
					if (walker.jump > 0.0f)
						velocity += std::sqrt(2.0f * std::max(-gravity.GetY(), 0.0f) * walker.jump) * up;
				}
				else
				{
					JPH::Vec3 change = walker.wanted - velocity;
					change.SetY(0.0f);
					const float length = change.Length(), most = air_control * part;
					velocity += length > most ? change * (most / length) : change;
				}
				walker.jump = 0.0f;
				character.SetLinearVelocity(velocity + gravity * part);
				character.ExtendedUpdate(part, gravity, way, {}, OnlySolid(), others, {}, runtime->memory());
				if (settings.plane)
				{
					JPH::RVec3 at = character.GetPosition();
					at.SetZ(walker.depth);
					character.SetPosition(at);
				}
			}
			bodies.SetPosition(own, character.GetPosition(), JPH::EActivation::Activate);
		}
	}
}
