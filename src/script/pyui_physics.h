// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The physics of the scripts: the same functions in ui and in io, on the worlds of the presentation

#pragma once

#ifdef EVISTO_PYTHON
#include "common/transform.h"
#include "script/python_api.h"
#include <span>

namespace physics
{
	class Worlds;
}

namespace pyscript
{
	// Those of the simulation; null: the functions raise an exception
	void set_worlds(physics::Worlds* worlds);
	PyMethodDef* physics_methods();

	// While it lives, the worlds opened belong to `owner`: a widget which draws, or the state of a step()
	class PhysicsOwner
	{
	public:
		explicit PhysicsOwner(const void* owner);
		~PhysicsOwner();
		PhysicsOwner(const PhysicsOwner&) = delete;
		PhysicsOwner& operator=(const PhysicsOwner&) = delete;

	private:
		const void* _previous;
	};
	void release_worlds(const void* owner);
	void freeze_worlds(const void* owner, bool frozen);

	// Places of the bodies of "world/group", valid until the next step or change; empty when there is no such group
	std::span<const Transform> bodies_of(const char* name);
}
#endif
