// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "physics/jolt/shapes.h"
#include "physics/world.h"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <algorithm>
#include <cmath>

namespace physics
{
	namespace
	{
		JPH::ShapeRefC finish(const JPH::ShapeSettings::ShapeResult& result, std::string& error)
		{
			if (result.IsValid())
				return result.Get();
			error = result.HasError() ? result.GetError().c_str() : "the shape cannot be made";
			return nullptr;
		}

		// Jolt rounds the edges by this much, which must fit in the shape
		float rounding(float smallest) { return std::min(JPH::cDefaultConvexRadius, 0.1f * smallest); }

		JPH::ShapeRefC make_mesh(const std::vector<float>& points, const std::vector<uint32_t>& indices, std::string& error)
		{
			JPH::VertexList vertices;
			vertices.reserve(points.size() / 3);
			for (size_t i = 0; i + 2 < points.size(); i += 3)
				vertices.emplace_back(points[i], points[i + 1], points[i + 2]);
			JPH::IndexedTriangleList triangles;
			const size_t corners = indices.empty() ? vertices.size() : indices.size();
			auto corner = [&](size_t i) { return indices.empty() ? (JPH::uint32)i : indices[i]; };
			triangles.reserve(corners / 3);
			for (size_t i = 0; i + 2 < corners; i += 3)
			{
				if (std::max({ corner(i), corner(i + 1), corner(i + 2) }) >= vertices.size())
				{
					error = "an index is beyond the points";
					return nullptr;
				}
				triangles.emplace_back(corner(i), corner(i + 1), corner(i + 2), 0);
			}
			return finish(JPH::MeshShapeSettings(std::move(vertices), std::move(triangles)).Create(), error);
		}

		JPH::ShapeRefC make_relief(const Shape& shape, std::string& error)
		{
			const int columns = shape.columns, rows = columns > 1 ? (int)(shape.points.size() / columns) : 0;
			if (rows < 2 || (size_t)rows * columns != shape.points.size())
			{
				error = "a relief takes two rows of two heights or more, all of the same length";
				return nullptr;
			}
			std::vector<float> points;
			std::vector<uint32_t> indices;
			points.reserve(shape.points.size() * 3);
			indices.reserve((size_t)(rows - 1) * (columns - 1) * 6);
			for (int z = 0; z < rows; z++)
				for (int x = 0; x < columns; x++)
				{
					points.insert(points.end(), { shape.size[0] * ((float)x / (columns - 1) - 0.5f), shape.size[1] * shape.points[(size_t)z * columns + x],
						shape.size[2] * ((float)z / (rows - 1) - 0.5f) });
					if (x + 1 == columns || z + 1 == rows)
						continue;
					const uint32_t a = (uint32_t)(z * columns + x), b = a + columns;
					indices.insert(indices.end(), { a, b, b + 1, a, b + 1, a + 1 });
				}
			return make_mesh(points, indices, error);
		}
	}

	JPH::ShapeRefC make_shape(const Shape& shape, std::string& error)
	{
		const Vec& size = shape.size;
		auto positive = [&](int count) {
			const bool ok = std::all_of(size.begin(), size.begin() + count, [](float v) { return std::isfinite(v) && v > 0.0f; });
			if (!ok)
				error = "the dimensions of a shape are above 0";
			return ok;
		};
		if (!std::all_of(shape.points.begin(), shape.points.end(), [](float v) { return std::isfinite(v); }))
		{
			error = "a point of the shape is not a number";
			return nullptr;
		}
		switch (shape.kind)
		{
		case Shape::Kind::Box:
			if (!positive(3))
				return nullptr;
			return finish(JPH::BoxShapeSettings(0.5f * JPH::Vec3(size[0], size[1], size[2]), rounding(std::min({ size[0], size[1], size[2] }))).Create(), error);
		case Shape::Kind::Sphere:
			return positive(1) ? finish(JPH::SphereShapeSettings(size[0]).Create(), error) : nullptr;
		case Shape::Kind::Capsule:
			if (!positive(2))
				return nullptr;
			if (size[1] <= 2.0f * size[0])
				return finish(JPH::SphereShapeSettings(size[0]).Create(), error);
			return finish(JPH::CapsuleShapeSettings(0.5f * size[1] - size[0], size[0]).Create(), error);
		case Shape::Kind::Cylinder:
			return positive(2) ? finish(JPH::CylinderShapeSettings(0.5f * size[1], size[0], rounding(std::min(2.0f * size[0], size[1]))).Create(), error) : nullptr;
		case Shape::Kind::Hull:
		{
			JPH::Array<JPH::Vec3> points;
			for (size_t i = 0; i + 2 < shape.points.size(); i += 3)
				points.emplace_back(shape.points[i], shape.points[i + 1], shape.points[i + 2]);
			return finish(JPH::ConvexHullShapeSettings(points).Create(), error);
		}
		case Shape::Kind::Mesh:
			return make_mesh(shape.points, shape.indices, error);
		case Shape::Kind::Relief:
			return positive(3) ? make_relief(shape, error) : nullptr;
		}
		return nullptr;
	}

	JPH::ShapeRefC scale_shape(const JPH::ShapeRefC& shape, float scale, std::string& error)
	{
		return scale == 1.0f ? shape : finish(shape->ScaleShape(JPH::Vec3::sReplicate(scale)), error);
	}
}
