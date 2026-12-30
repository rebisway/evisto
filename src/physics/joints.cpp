// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/impl.h"
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/PulleyConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <cfloat>
#include <cmath>

namespace physics
{
	bool JointFilter::CanCollide(const JPH::CollisionGroup& a, const JPH::CollisionGroup& b) const
	{
		auto key = [](const JPH::CollisionGroup& g) { return (uint64_t)g.GetGroupID() << 32 | g.GetSubGroupID(); };
		return !pairs.contains(pair(key(a), key(b)));
	}

	void World::Impl::drop(std::map<std::string, Join, std::less<>>::iterator join)
	{
		const Join& j = join->second;
		JPH::BodyInterface& bodies = system.GetBodyInterface();
		bodies.ActivateConstraint(j.constraint);
		system.RemoveConstraint(j.constraint);
		if (j.apart)
		{
			filter->pairs.erase(filter->pairs.find(JointFilter::pair(j.a, j.b)));
			bodies.InvalidateContactCache(id_of(j.a));
		}
		joints.erase(join);
	}

	std::string World::join(std::string_view name, const Joint& joint)
	{
		Impl& w = *_impl;
		if (name.empty())
			return "a joint has a name";
		if (w.joints.contains(name))
			return "the joint " + std::string(name) + " exists already";
		Impl::Join made;
		made.kind = joint.kind;
		const JPH::BodyID* a = w.find(joint.a, &made.a);
		const JPH::BodyID* b = w.find(joint.b, &made.b);
		if (!a || (!b && !joint.b.group.empty()))
			return "a joint holds two bodies, or a body and the world";
		if (w.sheets.contains(joint.a.group) || w.sheets.contains(joint.b.group))
			return "a joint holds rigid bodies";
		if (made.a == made.b)
			return "a joint holds two different bodies";
		const JPH::Vec3 axis = to_jolt(joint.axis).NormalizedOr(JPH::Vec3::sZero());
		if (!is_finite(joint.at) || !is_finite(joint.to) || !is_finite(joint.axis) || axis.IsNearZero())
			return "a joint has a point and an axis";
		if (!(joint.spring >= 0.0f && joint.damping >= 0.0f && std::isfinite(joint.spring) && std::isfinite(joint.damping)))
			return "spring and damping are 0 or more";
		const bool around_zero = joint.kind == Joint::Kind::Hinge || joint.kind == Joint::Kind::Slider;
		if (joint.limits)
		{
			const auto [low, high] = *joint.limits;
			if (!is_finite(*joint.limits) || low > high || (around_zero && (low > 0.0f || high < 0.0f)) || (!around_zero && low < 0.0f))
				return "the limits go from the lowest to the highest, around 0 for a hinge or a slider";
		}

		if (joint.kind == Joint::Kind::Pulley && !(is_finite(joint.over[0]) && is_finite(joint.over[1]) && joint.ratio > 0.0f && std::isfinite(joint.ratio)))
			return "a pulley has two points above the bodies, and a ratio above 0";

		// the first body of Jolt is b: angles and positions are those of a, seen from b
		const JPH::RVec3 at(to_jolt(joint.at));
		const JPH::SpringSettings spring(JPH::ESpringMode::FrequencyAndDamping, joint.spring, joint.damping);
		JPH::Ref<JPH::TwoBodyConstraintSettings> settings;
		switch (joint.kind)
		{
		case Joint::Kind::Fixed:
		{
			auto* s = new JPH::FixedConstraintSettings;
			s->mPoint1 = s->mPoint2 = at;
			settings = s;
			break;
		}
		case Joint::Kind::Point:
		{
			auto* s = new JPH::PointConstraintSettings;
			s->mPoint1 = s->mPoint2 = at;
			settings = s;
			break;
		}
		case Joint::Kind::Hinge:
		{
			auto* s = new JPH::HingeConstraintSettings;
			s->mPoint1 = s->mPoint2 = at;
			s->mHingeAxis1 = s->mHingeAxis2 = axis;
			s->mNormalAxis1 = s->mNormalAxis2 = axis.GetNormalizedPerpendicular();
			if (joint.limits)
				s->mLimitsMin = std::max((*joint.limits)[0], -JPH::JPH_PI), s->mLimitsMax = std::min((*joint.limits)[1], JPH::JPH_PI);
			s->mLimitsSpringSettings = spring;
			settings = s;
			break;
		}
		case Joint::Kind::Slider:
		{
			auto* s = new JPH::SliderConstraintSettings;
			s->mPoint1 = s->mPoint2 = at;
			s->mSliderAxis1 = s->mSliderAxis2 = axis;
			s->mNormalAxis1 = s->mNormalAxis2 = axis.GetNormalizedPerpendicular();
			if (joint.limits)
				s->mLimitsMin = (*joint.limits)[0], s->mLimitsMax = (*joint.limits)[1];
			s->mLimitsSpringSettings = spring;
			settings = s;
			break;
		}
		case Joint::Kind::Distance:
		{
			auto* s = new JPH::DistanceConstraintSettings;
			s->mPoint1 = JPH::RVec3(to_jolt(joint.to)), s->mPoint2 = at;
			if (joint.limits)
				s->mMinDistance = (*joint.limits)[0], s->mMaxDistance = (*joint.limits)[1];
			s->mLimitsSpringSettings = spring;
			settings = s;
			break;
		}
		case Joint::Kind::Pulley:
		{
			auto* s = new JPH::PulleyConstraintSettings;
			s->mBodyPoint1 = JPH::RVec3(to_jolt(joint.to)), s->mBodyPoint2 = at;
			s->mFixedPoint1 = JPH::RVec3(to_jolt(joint.over[1])), s->mFixedPoint2 = JPH::RVec3(to_jolt(joint.over[0]));
			s->mRatio = joint.ratio;
			s->mMinLength = joint.limits ? (*joint.limits)[0] : 0.0f;		// a rope pulls, and never pushes
			s->mMaxLength = joint.limits ? (*joint.limits)[1] : -1.0f;
			settings = s;
			break;
		}
		}
		JPH::BodyInterface& bodies = w.system.GetBodyInterface();
		made.constraint = bodies.CreateConstraint(settings, b ? *b : JPH::BodyID(), *a);
		if (!made.constraint)
			return "the joint cannot be made";
		if (b && !joint.collide)
		{
			made.apart = true;
			w.filter->pairs.insert(JointFilter::pair(made.a, made.b));
			for (const uint64_t key : { made.a, made.b })
			{
				bodies.SetCollisionGroup(w.id_of(key), JPH::CollisionGroup(w.filter, (JPH::uint32)(key >> 32), (JPH::uint32)key));
				bodies.InvalidateContactCache(w.id_of(key));
			}
		}
		w.system.AddConstraint(made.constraint);
		bodies.ActivateConstraint(made.constraint);
		w.joints.emplace(name, std::move(made));
		return std::string();
	}

	bool World::unjoin(std::string_view name)
	{
		const auto it = _impl->joints.find(name);
		if (it == _impl->joints.end())
			return false;
		_impl->drop(it);
		return true;
	}

	bool World::drive(std::string_view name, const Motor& motor)
	{
		const auto it = _impl->joints.find(name);
		if (it == _impl->joints.end() || !std::isfinite(motor.target) || !(motor.limit >= 0.0f) || !(motor.spring > 0.0f && std::isfinite(motor.spring))
			|| !(motor.damping >= 0.0f && std::isfinite(motor.damping)))
			return false;
		const JPH::EMotorState state = motor.mode == Motor::Mode::Off ? JPH::EMotorState::Off
			: motor.mode == Motor::Mode::Speed ? JPH::EMotorState::Velocity : JPH::EMotorState::Position;
		const float limit = motor.limit > 0.0f ? motor.limit : FLT_MAX;
		JPH::TwoBodyConstraint* constraint = it->second.constraint;
		auto apply = [&](JPH::MotorSettings& settings) {
			settings.mSpringSettings = JPH::SpringSettings(JPH::ESpringMode::FrequencyAndDamping, motor.spring, motor.damping);
			settings.SetForceLimit(limit), settings.SetTorqueLimit(limit);
		};
		if (it->second.kind == Joint::Kind::Hinge)
		{
			auto* hinge = static_cast<JPH::HingeConstraint*>(constraint);
			apply(hinge->GetMotorSettings());
			hinge->SetMotorState(state);
			hinge->SetTargetAngularVelocity(motor.target), hinge->SetTargetAngle(motor.target);
		}
		else if (it->second.kind == Joint::Kind::Slider)
		{
			auto* slider = static_cast<JPH::SliderConstraint*>(constraint);
			apply(slider->GetMotorSettings());
			slider->SetMotorState(state);
			slider->SetTargetVelocity(motor.target), slider->SetTargetPosition(motor.target);
		}
		else
			return false;
		if (state != JPH::EMotorState::Off)
			_impl->system.GetBodyInterface().ActivateConstraint(constraint);
		return true;
	}

	bool World::reel(std::string_view name, float length)
	{
		const auto it = _impl->joints.find(name);
		if (it == _impl->joints.end() || !(length >= 0.0f && std::isfinite(length)))
			return false;
		JPH::TwoBodyConstraint* constraint = it->second.constraint;
		if (it->second.kind == Joint::Kind::Distance)
			static_cast<JPH::DistanceConstraint*>(constraint)->SetDistance(0.0f, length);
		else if (it->second.kind == Joint::Kind::Pulley)
			static_cast<JPH::PulleyConstraint*>(constraint)->SetLength(0.0f, length);
		else
			return false;
		_impl->system.GetBodyInterface().ActivateConstraint(constraint);
		return true;
	}

	std::optional<float> World::joint_value(std::string_view name) const
	{
		const auto it = _impl->joints.find(name);
		if (it == _impl->joints.end())
			return std::nullopt;
		const JPH::TwoBodyConstraint* constraint = it->second.constraint;
		if (it->second.kind == Joint::Kind::Hinge)
			return static_cast<const JPH::HingeConstraint*>(constraint)->GetCurrentAngle();
		if (it->second.kind == Joint::Kind::Slider)
			return static_cast<const JPH::SliderConstraint*>(constraint)->GetCurrentPosition();
		if (it->second.kind == Joint::Kind::Pulley)
			return static_cast<const JPH::PulleyConstraint*>(constraint)->GetCurrentLength();
		if (it->second.kind == Joint::Kind::Distance)
		{
			const JPH::RVec3 a = constraint->GetBody1()->GetCenterOfMassTransform() * constraint->GetConstraintToBody1Matrix().GetTranslation();
			const JPH::RVec3 b = constraint->GetBody2()->GetCenterOfMassTransform() * constraint->GetConstraintToBody2Matrix().GetTranslation();
			return (float)(b - a).Length();
		}
		return std::nullopt;
	}
}
