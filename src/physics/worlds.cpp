// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/worlds.h"
#include "physics/world.h"

namespace physics
{
	Worlds::Worlds() = default;
	Worlds::~Worlds() = default;

	World* Worlds::find(const std::string& name) const
	{
		const auto it = _worlds.find(name);
		return it == _worlds.end() ? nullptr : it->second.world.get();
	}

	World& Worlds::open(const std::string& name, const Settings& settings, const void* owner, bool& created, bool manual)
	{
		Entry& entry = _worlds[name];
		created = !entry.world;
		if (created)
			entry = { std::make_unique<World>(settings), owner, manual, false };
		return *entry.world;
	}

	bool Worlds::owned(const std::string& name, const void* owner) const
	{
		const auto it = _worlds.find(name);
		return it != _worlds.end() && it->second.owner == owner;
	}

	bool Worlds::is_manual(const std::string& name) const
	{
		const auto it = _worlds.find(name);
		return it != _worlds.end() && it->second.manual;
	}

	bool Worlds::remove(const std::string& name) { return _worlds.erase(name) > 0; }

	void Worlds::freeze(const void* owner, bool frozen)
	{
		for (auto& [name, entry] : _worlds)
			if (entry.owner == owner)
				entry.frozen = frozen;
	}

	void Worlds::release(const void* owner)
	{
		std::erase_if(_worlds, [owner](const auto& world) { return world.second.owner == owner; });
	}

	void Worlds::clear() { _worlds.clear(); }

	void Worlds::step(double dt)
	{
		for (auto& [name, entry] : _worlds)
			if (!entry.manual && !entry.frozen)
				entry.world->step(dt);
	}
}
