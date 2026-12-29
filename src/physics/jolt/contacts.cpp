// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/contacts.h"
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/SoftBody/SoftBodyManifold.h>
#include <algorithm>

namespace physics
{
	void Contacts::OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings)
	{
		Touch touch;
		touch.a = a.GetUserData(), touch.b = b.GetUserData();
		touch.at = JPH::Vec3(manifold.GetWorldSpaceContactPointOn1(0));
		touch.normal = manifold.mWorldSpaceNormal;
		touch.sensor = settings.mIsSensor;
		report(touch);
	}

	void Contacts::report(Touch touch)
	{
		if (touch.a > touch.b)
		{
			std::swap(touch.a, touch.b);
			touch.normal = -touch.normal;
		}
		const std::lock_guard guard(_lock);
		_reported.push_back(touch);
	}

	void Contacts::OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings)
	{
		OnContactAdded(a, b, manifold, settings);
	}

	void Contacts::OnSoftBodyContactAdded(const JPH::Body& soft, const JPH::SoftBodyManifold& manifold)
	{
		const JPH::RMat44 place = soft.GetCenterOfMassTransform();
		std::vector<JPH::BodyID> met;				// one point per body is enough
		for (const JPH::SoftBodyVertex& point : manifold.GetVertices())
		{
			const JPH::BodyID other = manifold.GetContactBodyID(point);
			if (other.IsInvalid() || std::find(met.begin(), met.end(), other) != met.end())
				continue;
			met.push_back(other);
			report({ soft.GetUserData(), _bodies.GetUserData(other), JPH::Vec3(place * manifold.GetLocalContactPoint(point)),
				place.Multiply3x3(manifold.GetContactNormal(point)) });
		}
		for (JPH::uint i = 0; i < manifold.GetNumSensorContacts(); i++)
			report({ soft.GetUserData(), _bodies.GetUserData(manifold.GetSensorContactBodyID(i)), JPH::Vec3(place.GetTranslation()), JPH::Vec3::sAxisY(), true });
	}

	void Contacts::sort()
	{
		// a pair is reported once per part of its shapes; the place decides which one stays, whatever the order of the workers
		std::sort(_reported.begin(), _reported.end(), [](const Touch& x, const Touch& y) {
			if (!x.same(y))
				return x.before(y);
			for (int k = 0; k < 3; k++)
				if (x.at[k] != y.at[k])
					return x.at[k] < y.at[k];
			return false;
		});
		_reported.erase(std::unique(_reported.begin(), _reported.end(), [](const Touch& x, const Touch& y) { return x.same(y); }), _reported.end());
	}

	void Contacts::forget(uint32_t group)
	{
		std::erase_if(_touches, [group](const Touch& t) { return (uint32_t)(t.a >> 32) == group || (uint32_t)(t.b >> 32) == group; });
	}
}
