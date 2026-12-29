// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Gathers the contacts which the workers report during a step

#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/SoftBody/SoftBodyContactListener.h>
#include <cstdint>
#include <mutex>
#include <vector>

namespace JPH
{
	class BodyInterface;
}

namespace physics
{
	// Bodies by their keys: the serial number of the group, then the index. a < b
	struct Touch
	{
		uint64_t a = 0, b = 0;
		JPH::Vec3 at = JPH::Vec3::sZero(), normal = JPH::Vec3::sZero();		// from a to b
		bool sensor = false, began = false, ended = false;

		bool same(const Touch& other) const { return a == other.a && b == other.b; }
		bool before(const Touch& other) const { return a != other.a ? a < other.a : b < other.b; }
	};

	class Contacts final : public JPH::ContactListener, public JPH::SoftBodyContactListener
	{
	public:
		// `bodies` takes no lock: it is read during the steps
		explicit Contacts(const JPH::BodyInterface& bodies) : _bodies(bodies) {}
		// The pairs which touch after a step, sorted, then marks those which began or ended. `rests` tells that a pair which
		// was not reported is only asleep
		template<class Rests> void finish(Rests&& rests);
		const std::vector<Touch>& touches() const { return _touches; }
		// Before a group goes away
		void forget(uint32_t group);

	private:
		void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings) override;
		void OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings) override;
		void OnSoftBodyContactAdded(const JPH::Body& soft, const JPH::SoftBodyManifold& manifold) override;
		void report(Touch touch);
		void sort();

		const JPH::BodyInterface& _bodies;
		std::mutex _lock;
		std::vector<Touch> _reported, _touches, _merged;
	};

	template<class Rests> void Contacts::finish(Rests&& rests)
	{
		sort();
		_merged.clear();
		auto old = _touches.begin();
		auto now = _reported.begin();
		while (old != _touches.end() || now != _reported.end())
		{
			if (now == _reported.end() || (old != _touches.end() && old->before(*now)))
			{
				if (!old->ended)
				{
					Touch& touch = _merged.emplace_back(*old);
					touch.began = false;
					touch.ended = !rests(touch);
				}
				++old;
				continue;
			}
			const bool known = old != _touches.end() && old->same(*now);
			_merged.emplace_back(*now).began = !known || old->ended;
			if (known)
				++old;
			++now;
		}
		_touches.swap(_merged);
		_reported.clear();
	}
}
