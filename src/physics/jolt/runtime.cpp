// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/runtime.h"
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/RegisterTypes.h>
#include <algorithm>
#include <thread>

namespace physics
{
	std::shared_ptr<Runtime> Runtime::get()
	{
		static std::weak_ptr<Runtime> shared;
		std::shared_ptr<Runtime> runtime = shared.lock();
		if (!runtime)
			shared = runtime = std::make_shared<Runtime>();
		return runtime;
	}

	Runtime::Runtime()
	{
		JPH::RegisterDefaultAllocator();
		JPH::Factory::sInstance = new JPH::Factory();
		JPH::RegisterTypes();
		_memory = std::make_unique<JPH::TempAllocatorImplWithMallocFallback>(8 * 1024 * 1024);
		// the thread which steps works too, and one core stays free for the picture
		const int workers = std::clamp((int)std::thread::hardware_concurrency() - 2, 1, 8);
		_jobs = std::make_unique<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, workers);
	}

	Runtime::~Runtime()
	{
		_jobs.reset();
		_memory.reset();
		JPH::UnregisterTypes();
		delete JPH::Factory::sInstance;
		JPH::Factory::sInstance = nullptr;
	}
}
