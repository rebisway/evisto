// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What all the worlds share of Jolt: its types, its workers and its scratch memory. Made with the first world, freed with the last

#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <memory>

namespace physics
{
	class Runtime
	{
	public:
		static std::shared_ptr<Runtime> get();
		Runtime();
		~Runtime();
		Runtime(const Runtime&) = delete;
		Runtime& operator=(const Runtime&) = delete;

		JPH::TempAllocator& memory() { return *_memory; }
		JPH::JobSystem& jobs() { return *_jobs; }

	private:
		std::unique_ptr<JPH::TempAllocatorImplWithMallocFallback> _memory;
		std::unique_ptr<JPH::JobSystemThreadPool> _jobs;
	};

	// Which bodies meet: the still ones and the sensors only what moves, the soft ones everything else
	namespace layer
	{
		constexpr JPH::ObjectLayer still = 0, moving = 1, sensor = 2, soft = 3;
	}

	class Layers final : public JPH::BroadPhaseLayerInterface, public JPH::ObjectVsBroadPhaseLayerFilter, public JPH::ObjectLayerPairFilter
	{
	public:
		JPH::uint GetNumBroadPhaseLayers() const override { return 4; }
		JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer l) const override { return JPH::BroadPhaseLayer((JPH::BroadPhaseLayer::Type)l); }
		bool ShouldCollide(JPH::ObjectLayer a, JPH::BroadPhaseLayer b) const override { return meet(a, (JPH::BroadPhaseLayer::Type)b); }
		bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override { return meet(a, b); }

	private:
		static bool meet(int a, int b) { return a == layer::moving || b == layer::moving || (a == layer::soft) != (b == layer::soft); }
	};
}
