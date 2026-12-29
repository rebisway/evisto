// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/impl.h"
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <algorithm>
#include <cmath>

namespace physics
{
	namespace
	{
		class NoSensor final : public JPH::ObjectLayerFilter
		{
			bool ShouldCollide(JPH::ObjectLayer l) const override { return l != layer::sensor; }
		};
	}

	std::optional<Hit> World::ray(const Vec& from, const Vec& direction, float distance) const
	{
		const JPH::Vec3 way = to_jolt(direction).NormalizedOr(JPH::Vec3::sZero());
		if (!is_finite(from) || !is_finite(direction) || way.IsNearZero() || !(distance > 0.0f) || !std::isfinite(distance))
			return std::nullopt;
		const JPH::RRayCast ray(JPH::RVec3(to_jolt(from)), way * distance);
		JPH::RayCastResult result;
		if (!_impl->system.GetNarrowPhaseQuery().CastRay(ray, result, {}, NoSensor()))
			return std::nullopt;
		const JPH::BodyLockRead lock(_impl->system.GetBodyLockInterface(), result.mBodyID);
		if (!lock.Succeeded())
			return std::nullopt;
		const JPH::Body& body = lock.GetBody();
		const JPH::RVec3 at = ray.GetPointOnRay(result.mFraction);
		return Hit{ _impl->name_of(body.GetUserData()), result.mFraction * distance, from_jolt(JPH::Vec3(at)),
			from_jolt(body.GetWorldSpaceSurfaceNormal(result.mSubShapeID2, at)) };
	}

	std::vector<BodyRef> World::around(const Vec& center, float radius) const
	{
		if (!is_finite(center) || !(radius > 0.0f) || !std::isfinite(radius))
			return {};
		JPH::SphereShape sphere(radius);
		sphere.SetEmbedded();
		const JPH::RVec3 at(to_jolt(center));
		JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> found;
		_impl->system.GetNarrowPhaseQuery().CollideShape(&sphere, JPH::Vec3::sReplicate(1.0f), JPH::RMat44::sTranslation(at), JPH::CollideShapeSettings(), at, found, {}, NoSensor());
		std::vector<uint64_t> keys;
		const JPH::BodyInterface& bodies = _impl->system.GetBodyInterface();
		for (const JPH::CollideShapeResult& hit : found.mHits)
			keys.push_back(bodies.GetUserData(hit.mBodyID2));
		std::sort(keys.begin(), keys.end());
		keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
		std::vector<BodyRef> out;
		for (const uint64_t key : keys)
			out.push_back(_impl->name_of(key));
		return out;
	}
}
