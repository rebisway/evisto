// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The worlds of a presentation, shared by their names between the widgets and the scripts

#pragma once
#include <map>
#include <memory>
#include <string>

namespace physics
{
	class World;
	struct Settings;

	class Worlds
	{
	public:
		Worlds();
		~Worlds();
		Worlds(const Worlds&) = delete;
		Worlds& operator=(const Worlds&) = delete;

		World* find(const std::string& name) const;
		// The world of this name, made when there is none; `created` tells which. An existing one keeps its settings and its owner.
		// `manual`: step() leaves it to its owner
		World& open(const std::string& name, const Settings& settings, const void* owner, bool& created, bool manual = false);
		bool owned(const std::string& name, const void* owner) const;
		bool is_manual(const std::string& name) const;
		bool remove(const std::string& name);
		// Stops the worlds of an owner, or starts them again
		void freeze(const void* owner, bool frozen);
		void release(const void* owner);
		void clear();
		bool empty() const { return _worlds.empty(); }
		// Every world, except the manual and the frozen ones
		void step(double dt);

	private:
		struct Entry
		{
			std::unique_ptr<World> world;
			const void* owner = nullptr;
			bool manual = false, frozen = false;
		};
		std::map<std::string, Entry> _worlds;
	};
}
