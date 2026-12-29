// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The physics of the scripts: the same functions in ui and in io, on the worlds of the presentation

#pragma once

#ifdef EVISTO_PYTHON
#include "common/skin.h"
#include "common/transform.h"
#include "script/python_api.h"
#include <span>
#include <vector>

namespace physics
{
	class Worlds;
}

namespace pyscript
{
	// Those of the simulation; null: the functions raise an exception
	void set_worlds(physics::Worlds* worlds);
	PyMethodDef* physics_methods();

	// The computations of the graphics card, which the application gives (pyui_gpu.cpp): the core runs without them
	struct GpuLink
	{
		PyMethodDef* methods;									// also given to step(io)
		const std::vector<float>* (*read)(const char* name);	// last values of a buffer, empty until they arrive; null: unknown
		void (*release)(const void* owner);
	};
	// The link outlives its use; null: none
	void set_gpu(const GpuLink* link);
	const GpuLink* gpu_link();

	// While it lives, the worlds and the buffers opened belong to `owner`: a widget which draws, or the state of a step()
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
	const void* script_owner();						// the one which lives; null: none
	void release_worlds(const void* owner);			// and the buffers
	void freeze_worlds(const void* owner, bool frozen);

	// Places of the bodies of "world/group", valid until the next step or change; empty when there is no such group
	std::span<const Transform> bodies_of(const char* name);
	// The same for a soft body
	Skin skin_of(const char* name);
}
#endif
