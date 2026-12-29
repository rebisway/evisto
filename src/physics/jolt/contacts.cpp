// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/contacts.h"
#include <Jolt/Physics/Body/Body.h>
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
