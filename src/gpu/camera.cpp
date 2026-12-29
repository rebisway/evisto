// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "gpu/camera.h"
#include "gpu/solid.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace gpu
{
	static constexpr float pi = 3.14159265f;

	void camera_axes(float turn, float tilt, float (&r)[3][3])
	{
		const float yaw = 2.0f * pi * turn, angle = -(tilt - 0.5f) * pi;
		const float cy = std::cos(yaw), sy = std::sin(yaw), ct = std::cos(angle), st = std::sin(angle);
		const float axes[3][3] = { { cy, 0.0f, sy }, { st * sy, ct, -st * cy }, { -ct * sy, st, ct * cy } };
		std::copy(&axes[0][0], &axes[0][0] + 9, &r[0][0]);
	}

	void place_camera(SolidCamera camera, CameraState& state, SolidView& view)
	{
		if (camera == SolidCamera::Fps)
		{
			// starts where the orbit camera would be, then looks around from there
			float r[3][3];
			camera_axes(view.turn, view.tilt, r);
			for (int k = 0; k < 3; k++)
				state.eye[k] = state.move[k] - view.distance * r[2][k];
			view.turn += state.turn;
			view.tilt = std::clamp(view.tilt + state.tilt, 0.02f, 0.98f);
			camera_axes(view.turn, view.tilt, r);
			for (int k = 0; k < 3; k++)
				view.target[k] = state.eye[k] + r[2][k];
			view.eye = &state.eye;
			return;
		}
		view.distance *= state.zoom;
		for (int k = 0; k < 3; k++)
			view.target[k] += state.move[k];
		if (camera == SolidCamera::Iso)
		{
			// seen from 30 degrees above, on a corner; turns by quarters
			view.turn = std::round((view.turn + state.turn) * 4.0f) / 4.0f + 0.125f;
			view.tilt = 0.5f + 30.0f / 180.0f;
			view.ortho = true;
		}
		else
		{
			view.turn += state.turn;
			view.tilt = std::clamp(view.tilt + state.tilt, 0.0f, 1.0f);
		}
	}

	void camera_on_path(const std::vector<CameraStep>& steps, float at, SolidView& view, std::array<float, 3>& eye)
	{
		// Catmull-Rom
		const int n = (int)steps.size();
		const float along = std::isfinite(at) ? std::clamp(at, 0.0f, 1.0f) * (float)(n - 1) : 0.0f;
		const int i = std::min((int)along, n - 2);
		const float t = along - (float)i;
		for (int k = 0; k < 6; k++)
		{
			const float a0 = steps[std::max(i - 1, 0)][k], a1 = steps[i][k], a2 = steps[i + 1][k], a3 = steps[std::min(i + 2, n - 1)][k];
			const float value = a1 + 0.5f * t * (a2 - a0 + t * (2.0f * a0 - 5.0f * a1 + 4.0f * a2 - a3 + t * (3.0f * (a1 - a2) + a3 - a0)));
			(k < 3 ? eye[k] : view.target[k - 3]) = value;
		}
		view.eye = &eye;
	}

	void follow_camera(const void* key, float seconds, SolidView& view, std::array<float, 3>& eye)
	{
		if (!(seconds > 0.0f))
			return;
		static std::map<const void*, CameraStep> places;
		const CameraStep wanted{ eye[0], eye[1], eye[2], view.target[0], view.target[1], view.target[2] };
		auto [place, first] = places.try_emplace(key, wanted);
		const float part = first ? 1.0f : 1.0f - std::exp(-ImGui::GetIO().DeltaTime / seconds);
		for (int k = 0; k < 6; k++)
			place->second[k] += (wanted[k] - place->second[k]) * part;
		for (int k = 0; k < 3; k++)
			eye[k] = place->second[k], view.target[k] = place->second[k + 3];
	}

	bool camera_key(SolidCamera camera, ImGuiKey key)
	{
		const bool sideways = key == ImGuiKey_LeftArrow || key == ImGuiKey_RightArrow || key == ImGuiKey_A || key == ImGuiKey_Q || key == ImGuiKey_D;
		if (camera == SolidCamera::Iso)
			return sideways;
		return camera == SolidCamera::Fps && (sideways || key == ImGuiKey_UpArrow || key == ImGuiKey_DownArrow || key == ImGuiKey_W || key == ImGuiKey_Z || key == ImGuiKey_S);
	}

	void drive_camera(SolidCamera camera, CameraState& state, const SolidView& view, float height, bool held, bool over)
	{
		const ImGuiIO& io = ImGui::GetIO();
		// a press is not a drag, even where the pointer jumps to it (touch screens)
		const ImVec2 delta = io.MouseClicked[0] || io.MouseClicked[1] ? ImVec2(0.0f, 0.0f) : io.MouseDelta;
		const bool left = held && ImGui::IsMouseDown(ImGuiMouseButton_Left), right = held && ImGui::IsMouseDown(ImGuiMouseButton_Right);
		float r[3][3];
		camera_axes(view.turn, view.tilt, r);
		// units of the scene per pixel, at the point looked at
		const float unit = 2.0f * view.distance * std::tan(view.fov * pi / 360.0f) / std::max(height, 1.0f);
		auto move = [&state](const float* way, float by) {
			for (int k = 0; k < 3; k++)
				state.move[k] += way[k] * by;
		};
		// the drag turns by 0.008 radian per pixel: a turn is 2 pi, the whole tilt is pi
		if ((camera == SolidCamera::Orbit && left) || (camera == SolidCamera::Fps && (left || right)))
		{
			state.turn -= delta.x * 0.00127f;
			state.tilt = std::clamp(state.tilt + delta.y * 0.00255f, -1.0f, 1.0f);
		}
		// the flat direction the camera looks to
		const float ahead[3] = { -r[0][2], 0.0f, r[0][0] };
		if (camera == SolidCamera::Orbit && right)
		{
			move(r[0], -delta.x * unit);
			move(r[1], delta.y * unit);
		}
		else if (camera == SolidCamera::Iso && (left || right))
		{
			move(r[0], -delta.x * unit);
			move(ahead, delta.y * unit / 0.5f);		// the ground is seen at 30 degrees
		}
		if (camera != SolidCamera::Fps && over && io.MouseWheel != 0.0f)
			state.zoom = std::clamp(state.zoom * std::pow(0.88f, io.MouseWheel), 0.05f, 20.0f);
		if (camera == SolidCamera::Iso)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) || ImGui::IsKeyPressed(ImGuiKey_A, false) || ImGui::IsKeyPressed(ImGuiKey_Q, false))
				state.turn -= 0.25f;
			if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) || ImGui::IsKeyPressed(ImGuiKey_D, false))
				state.turn += 0.25f;
		}
		else if (camera == SolidCamera::Fps)
		{
			const float step = 2.0f * io.DeltaTime;
			auto down = [](ImGuiKey a, ImGuiKey b, ImGuiKey c) { return ImGui::IsKeyDown(a) || ImGui::IsKeyDown(b) || ImGui::IsKeyDown(c); };
			// arrows, WASD or ZQSD
			move(ahead, step * (down(ImGuiKey_UpArrow, ImGuiKey_W, ImGuiKey_Z) - down(ImGuiKey_DownArrow, ImGuiKey_S, ImGuiKey_S)));
			move(r[0], step * (down(ImGuiKey_RightArrow, ImGuiKey_D, ImGuiKey_D) - down(ImGuiKey_LeftArrow, ImGuiKey_A, ImGuiKey_Q)));
		}
	}
}
