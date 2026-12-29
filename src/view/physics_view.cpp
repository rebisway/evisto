// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/physics_view.h"
#include "common/body_layout.h"
#include "gpu/camera.h"
#include "gpu/meshes.h"
#include "gpu/scene.h"
#include "model/widgets/physics.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace view
{
	namespace
	{
		using Body = model::PhysicsWidget::Body;

		const char meshes_owner = 0;

		// The mesh of a shape, shared by the bodies and the widgets which have the same
		int mesh_of(const Body& body)
		{
			struct Kept { int mesh = 0, frame = 0; };
			static std::map<std::tuple<int, float, float, float>, Kept> kept;
			const int frame = ImGui::GetFrameCount();
			// a size being dragged leaves many behind
			if (kept.size() > 200)
				std::erase_if(kept, [frame](const auto& entry) {
					const bool old = frame - entry.second.frame > 60;
					if (old)
						gpu::release_mesh(&meshes_owner, entry.second.mesh);
					return old;
				});
			const bool box = body.shape == Body::Shape::Box;
			const float a = (float)body.size[0], b = body.shape == Body::Shape::Sphere ? 0.0f : (float)body.size[1], c = box ? (float)body.size[2] : 0.0f;
			Kept& k = kept[{ (int)body.shape, a, b, c }];
			// the graphics card may have lost it
			if (!k.mesh || !gpu::find_mesh(&meshes_owner, k.mesh))
				k.mesh = gpu::upload_shape(&meshes_owner, (gpu::Shape)body.shape, a, b, c);
			k.frame = frame;
			return k.mesh;
		}
	}

	gpu::SolidView physics_camera(const model::PhysicsWidget& w)
	{
		gpu::SolidView view;
		view.turn = (float)w.turn, view.tilt = (float)w.tilt, view.distance = (float)w.distance;
		for (int k = 0; k < 3; k++)
			view.target[k] = (float)w.target[k];
		return view;
	}

	std::string draw_physics(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::PhysicsWidget& w, const BodyPlaces& places, bool own_shader)
	{
		if (b.x - a.x < 8.0f || b.y - a.y < 8.0f)
			return {};
		gpu::SolidView camera = physics_camera(w);
		CameraState state = w.view_state;			// `w` may be a passing copy
		// in first person, the target of the settings is where the walk starts from
		if (w.camera == (int)gpu::SolidCamera::Fps)
			for (int k = 0; k < 3; k++)
				state.move[k] += camera.target[k];
		gpu::place_camera((gpu::SolidCamera)w.camera, state, camera);
		gpu::SceneView scene;
		scene.target = camera.target, scene.fov = camera.fov;
		float distance = camera.distance;
		if (camera.ortho)
		{
			// from very far and through a narrow angle, the lines stay parallel to the eye
			constexpr float half = 3.14159265f / 360.0f, narrow = 10.0f;
			distance *= std::tan(camera.fov * half) / std::tan(narrow * half);
			scene.fov = narrow;
		}
		if (camera.eye)
			scene.eye = *camera.eye;
		else
		{
			// straight down, the picture would have no top
			float axes[3][3];
			gpu::camera_axes(camera.turn, std::clamp(camera.tilt, 0.01f, 0.99f), axes);
			for (int k = 0; k < 3; k++)
				scene.eye[k] = scene.target[k] - distance * axes[2][k];
		}
		scene.near_at = std::max(0.05f, camera.ortho ? distance * 0.5f : distance * 0.005f);
		scene.far_at = distance * 2.0f + 500.0f;
		scene.background = w.background, scene.time = ImGui::GetTime();
		if (own_shader)
			scene.code = w.code;

		std::vector<std::vector<Transform>> starts;	// read by draw_scene()
		starts.reserve(w.bodies.size());
		for (const Body& body : w.bodies)
		{
			if (!(body.color & 0xFF))				// transparent: a sensor nobody sees
				continue;
			gpu::SceneDraw& draw = scene.draws.emplace_back();
			draw.mesh = mesh_of(body), draw.color = body.color;
			std::span<const Transform> now = places ? places(w.world, body.name) : std::span<const Transform>();
			if (now.empty())
				now = starts.emplace_back(body_places(body.at, body.turn, body.count, body.gap));
			draw.instances = now;
		}
		return gpu::draw_scene(dl, a, b, scene, &meshes_owner, &w);
	}
}
