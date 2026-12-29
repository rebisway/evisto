// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/impl.h"
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/SoftBody/SoftBodyCreationSettings.h>
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace physics
{
	namespace
	{
		constexpr float air_drag = 0.7f;			// half the density of the air by the drag of a flat plate, in kg/m3
	}

	Soft cloth(float width, float height, int columns, int rows, float mass, const Vec& at, const Quat& turn, float stretch, float stiffness, float gravity)
	{
		Soft soft;
		const JPH::Quat turned = to_jolt(turn);
		const float weight = std::max(std::fabs(gravity), 1.0f) * mass / (float)(columns * rows);
		const float step = 0.5f * (width / (float)(columns - 1) + height / (float)(rows - 1));
		// the threads of a row carry those below: rows / 2 on average
		soft.mass = mass, soft.stretch = 2.0f * stretch * step / (weight * (float)rows);
		if (stiffness > 0.0f)
			soft.bend = 0.01f / (weight * step) * (1.0f / stiffness - 1.0f);
		auto uv = [&](int column, int row) { return std::array{ (float)column / (float)(columns - 1), (float)row / (float)(rows - 1) }; };
		for (int row = 0; row < rows; row++)
			for (int column = 0; column < columns; column++)
			{
				const auto [u, v] = uv(column, row);
				soft.points.push_back(from_jolt(to_jolt(at) + turned * JPH::Vec3((u - 0.5f) * width, (0.5f - v) * height, 0.0f)));
			}
		for (int row = 0; row + 1 < rows; row++)
			for (int column = 0; column + 1 < columns; column++)
				for (const auto [x, y] : { std::pair(0, 0), std::pair(1, 1), std::pair(0, 1), std::pair(0, 0), std::pair(1, 0), std::pair(1, 1) })
				{
					soft.triangles.push_back((uint32_t)((row + y) * columns + column + x));
					soft.uvs.push_back(uv(column + x, row + y));
				}
		return soft;
	}

	Soft balloon(float radius, int detail, float mass, const Vec& at, float hardness, float gravity)
	{
		// an icosahedron whose triangles are cut in four: the points are evenly spread
		const float g = 1.618034f;
		std::vector<JPH::Vec3> points;
		for (const auto& [x, y, z] : { Vec{ -1, g, 0 }, Vec{ 1, g, 0 }, Vec{ -1, -g, 0 }, Vec{ 1, -g, 0 }, Vec{ 0, -1, g }, Vec{ 0, 1, g },
			Vec{ 0, -1, -g }, Vec{ 0, 1, -g }, Vec{ g, 0, -1 }, Vec{ g, 0, 1 }, Vec{ -g, 0, -1 }, Vec{ -g, 0, 1 } })
			points.push_back(JPH::Vec3(x, y, z).Normalized());
		std::vector<uint32_t> triangles = { 0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
			3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1 };
		for (int i = 0; i < detail; i++)
		{
			std::map<std::pair<uint32_t, uint32_t>, uint32_t> middles;
			auto middle = [&](uint32_t a, uint32_t b) {
				const auto [it, made] = middles.try_emplace(std::minmax(a, b), (uint32_t)points.size());
				if (made)
					points.push_back((points[a] + points[b]).Normalized());
				return it->second;
			};
			std::vector<uint32_t> cut;
			for (size_t t = 0; t < triangles.size(); t += 3)
			{
				const uint32_t a = triangles[t], b = triangles[t + 1], c = triangles[t + 2], ab = middle(a, b), bc = middle(b, c), ca = middle(c, a);
				cut.insert(cut.end(), { a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca });
			}
			triangles = std::move(cut);
		}

		Soft soft;
		soft.mass = mass, soft.thickness = 0.0f, soft.bounce = 0.3f;
		// under its weight it flattens on a disc of about a third of its radius
		soft.pressure = 3.0f * hardness * mass * std::max(std::fabs(gravity), 1.0f) / (radius * radius);
		for (size_t t = 0; t < triangles.size(); t += 3)
		{
			std::array<float, 2> uvs[3];
			for (int k = 0; k < 3; k++)
			{
				const JPH::Vec3 p = points[triangles[t + k]];
				uvs[k] = { 0.5f + std::atan2(p.GetX(), -p.GetZ()) / (2.0f * JPH::JPH_PI), std::acos(std::clamp(p.GetY(), -1.0f, 1.0f)) / JPH::JPH_PI };
			}
			// a triangle does not go back through the whole picture where its sides meet, and a pole has the longitude of its neighbours
			for (int k = 1; k < 3; k++)
				uvs[k][0] -= std::round(uvs[k][0] - uvs[0][0]);
			for (int k = 0; k < 3; k++)
				if (std::fabs(points[triangles[t + k]].GetY()) > 0.9999f)
					uvs[k][0] = 0.5f * (uvs[(k + 1) % 3][0] + uvs[(k + 2) % 3][0]);
			soft.uvs.insert(soft.uvs.end(), uvs, uvs + 3);
		}
		for (const JPH::Vec3& point : points)
			soft.points.push_back(from_jolt(to_jolt(at) + radius * point));
		soft.triangles = std::move(triangles);
		return soft;
	}

	std::string World::add_soft(std::string_view name, const Soft& soft)
	{
		Impl& w = *_impl;
		const size_t count = soft.points.size();
		if (name.empty())
			return "a group has a name";
		if (has(name))
			return "the group " + std::string(name) + " exists already";
		if (w.settings.plane)
			return "a plane world has no soft body";
		if (w.system.GetNumBodies() >= (JPH::uint)w.settings.bodies)
			return "the world is full: " + std::to_string(w.settings.bodies) + " bodies at most";
		if (count < 3 || count > 65536 || soft.triangles.empty() || soft.triangles.size() % 3 != 0
			|| std::any_of(soft.triangles.begin(), soft.triangles.end(), [count](uint32_t i) { return i >= count; })
			|| (!soft.uvs.empty() && soft.uvs.size() != soft.triangles.size()))
			return "a soft body has 3 to 65536 points, joined by triangles";
		if (std::any_of(soft.pins.begin(), soft.pins.end(), [count](int i) { return i < 0 || i >= (int)count; }))
			return "a pin is the number of a point, from 0";
		if (!std::all_of(soft.points.begin(), soft.points.end(), [](const Vec& p) { return is_finite(p); })
			|| !is_finite(std::array{ soft.mass, soft.stretch, soft.bend.value_or(0.0f), soft.pressure, soft.friction, soft.bounce, soft.thickness })
			|| !(soft.mass > 0.0f) || soft.stretch < 0.0f || soft.bend.value_or(0.0f) < 0.0f || soft.pressure < 0.0f || soft.friction < 0.0f || soft.bounce < 0.0f
			|| soft.thickness < 0.0f)
			return "a soft body has a mass above 0, and its other settings are 0 or more";

		JPH::AABox box;
		for (const Vec& point : soft.points)
			box.Encapsulate(to_jolt(point));
		const JPH::Vec3 center = box.GetCenter();
		Impl::Sheet sheet{ soft.points, soft.triangles, soft.uvs, soft.thickness, (float)count / soft.mass };
		for (const int pin : soft.pins)
			sheet.pins[pin] = to_jolt(soft.points[pin]);

		JPH::Ref<JPH::SoftBodySharedSettings> shared = new JPH::SoftBodySharedSettings;
		shared->mVertices.reserve(count);
		for (size_t i = 0; i < count; i++)
		{
			JPH::Float3 at;
			(to_jolt(soft.points[i]) - center).StoreFloat3(&at);
			shared->mVertices.emplace_back(at, JPH::Float3(0, 0, 0), sheet.pins.contains((int)i) ? 0.0f : sheet.inverse_mass);
		}
		float volume = 0.0f;
		for (size_t t = 0; t < soft.triangles.size(); t += 3)
		{
			const uint32_t* const i = &soft.triangles[t];
			const JPH::SoftBodySharedSettings::Face face(i[0], i[1], i[2]);
			if (face.IsDegenerate())
				return "the three points of a triangle are different";
			shared->AddFace(face);
			volume += (to_jolt(soft.points[i[0]]) - center).Cross(to_jolt(soft.points[i[1]]) - center).Dot(to_jolt(soft.points[i[2]]) - center) / 6.0f;
		}
		using Threads = JPH::SoftBodySharedSettings;
		// a second set of threads, from the pins, keeps what hangs from getting longer than it is
		const Threads::VertexAttributes threads(soft.stretch, soft.stretch, soft.bend.value_or(FLT_MAX),
			sheet.pins.empty() || soft.stretch > 0.0f ? Threads::ELRAType::None : Threads::ELRAType::GeodesicDistance, 1.01f);
		shared->CreateConstraints(&threads, 1, soft.bend ? Threads::EBendType::Dihedral : Threads::EBendType::None);
		shared->Optimize();

		Impl::Group group;
		group.serial = ++w.last_serial, group.motion = Motion::Dynamic, group.places.resize(1);
		JPH::SoftBodyCreationSettings settings(shared, JPH::RVec3(center), JPH::Quat::sIdentity(), layer::soft);
		settings.mUserData = Impl::key(group, 0);
		settings.mNumIterations = 12;				// fewer: what falls on a cloth opens its threads; more: it never comes to rest
		settings.mFriction = soft.friction, settings.mRestitution = soft.bounce;
		settings.mPressure = soft.pressure * std::max(volume, 0.0f);
		settings.mVertexRadius = soft.thickness;
		settings.mFacesDoubleSided = soft.thickness > 0.0f;
		const JPH::BodyID id = w.system.GetBodyInterface().CreateAndAddSoftBody(settings, JPH::EActivation::Activate);
		if (id.IsInvalid())
			return "the world is full";
		group.bodies.push_back(id);
		w.read_places(group);
		const auto entry = w.groups.emplace(name, std::move(group)).first;
		w.by_serial[entry->second.serial] = &*entry;
		w.sheets.emplace(name, std::move(sheet));
		return std::string();
	}

	std::optional<Skin> World::skin(std::string_view name) const
	{
		const auto it = _impl->sheets.find(name);
		if (it == _impl->sheets.end())
			return std::nullopt;
		return Skin{ it->second.points, it->second.triangles, it->second.uvs, it->second.thickness };
	}

	bool World::pin(std::string_view name, int point, const std::optional<Vec>& at)
	{
		const auto it = _impl->sheets.find(name);
		if (it == _impl->sheets.end() || point < 0 || point >= (int)it->second.points.size() || (at && !is_finite(*at)))
			return false;
		const Impl::Group& group = *_impl->find(name);
		it->second.pins[point] = to_jolt(at.value_or(it->second.points[point]));
		JPH::SoftBodyVertex& held = _impl->motion_of(group).GetVertex(point);
		held.mInvMass = 0.0f, held.mVelocity = JPH::Vec3::sZero();
		_impl->system.GetBodyInterface().ActivateBody(group.bodies.front());
		return true;
	}

	bool World::unpin(std::string_view name, int point)
	{
		const auto it = _impl->sheets.find(name);
		if (it == _impl->sheets.end())
			return false;
		const Impl::Group& group = *_impl->find(name);
		const size_t freed = std::erase_if(it->second.pins, [&](const auto& pin) {
			if (point >= 0 && pin.first != point)
				return false;
			_impl->motion_of(group).GetVertex(pin.first).mInvMass = it->second.inverse_mass;
			return true;
		});
		if (freed)
			_impl->system.GetBodyInterface().ActivateBody(group.bodies.front());
		return freed > 0;
	}

	bool World::wind(const Vec& velocity)
	{
		if (!is_finite(velocity))
			return false;
		_impl->air = to_jolt(velocity);
		return true;
	}

	JPH::SoftBodyMotionProperties& World::Impl::motion_of(const Group& group) const
	{
		// a world belongs to one thread: nothing else touches the body between two steps
		return static_cast<JPH::SoftBodyMotionProperties&>(*system.GetBodyLockInterfaceNoLock().TryGetBody(group.bodies.front())->GetMotionProperties());
	}

	void World::Impl::read_points(const Group& group, Sheet& sheet) const
	{
		const JPH::RMat44 place = system.GetBodyInterfaceNoLock().GetCenterOfMassTransform(group.bodies.front());
		const JPH::Array<JPH::SoftBodyVertex>& points = motion_of(group).GetVertices();
		for (size_t i = 0; i < points.size(); i++)
			sheet.points[i] = from_jolt(JPH::Vec3(place * points[i].mPosition));
	}

	void World::Impl::move_soft(float dt)
	{
		JPH::BodyInterface& bodies = system.GetBodyInterface();
		for (auto& [name, sheet] : sheets)
		{
			const Group& group = groups.find(name)->second;
			const JPH::BodyID id = group.bodies.front();
			if (!air.IsNearZero())
				bodies.ActivateBody(id);
			if (!bodies.IsActive(id))
				continue;
			JPH::SoftBodyMotionProperties& motion = motion_of(group);
			const JPH::Quat back = bodies.GetRotation(id).Conjugated();
			for (const auto& [point, goal] : sheet.pins)
				motion.GetVertex(point).mVelocity = back * (goal - to_jolt(sheet.points[point])) / dt;
			blow(sheet, motion, back * air, dt);
		}
	}

	void World::Impl::blow(const Sheet& sheet, JPH::SoftBodyMotionProperties& motion, JPH::Vec3Arg flow, float dt)
	{
		const float strength = air_drag * dt * sheet.inverse_mass / 3.0f * (sheet.thickness > 0.0f ? 1.0f : 0.5f);		// closed: half of it is sheltered
		for (size_t t = 0; t < sheet.triangles.size(); t += 3)
		{
			JPH::SoftBodyVertex* const points[] = { &motion.GetVertex(sheet.triangles[t]), &motion.GetVertex(sheet.triangles[t + 1]), &motion.GetVertex(sheet.triangles[t + 2]) };
			const JPH::Vec3 across = 0.5f * (points[1]->mPosition - points[0]->mPosition).Cross(points[2]->mPosition - points[0]->mPosition);
			const float area = across.Length();
			if (area < 1e-9f)
				continue;
			const JPH::Vec3 normal = across / area;
			const float speed = (flow - (points[0]->mVelocity + points[1]->mVelocity + points[2]->mVelocity) / 3.0f).Dot(normal);
			// the air never pushes further than its own velocity: a point has six triangles or so
			const JPH::Vec3 change = normal * (speed * std::min(strength * area * std::fabs(speed), 0.16f));
			for (JPH::SoftBodyVertex* const point : points)
				if (point->mInvMass > 0.0f)
					point->mVelocity += change;
		}
	}
}
