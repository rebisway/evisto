// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "app/export_manager.h"
#include "model/recording.h"
#include "imgui_app_render.h"
#include "imgui_internal.h"
#include "devices/media/encoder.h"

namespace ui
{
	inline constexpr int settling = 4;					// frames drawn before the first picture: sizes, fonts, textures

	struct ExportManager::Movie
	{
		std::string path, part;							// the file asked, and the one written until it is complete
		int width = 0, height = 0, fps = 30;
		bool vertical = false, margins = false;			// 9:16 picture; content kept out of the zones the social networks cover
		std::string music;								// sound file looped under the video; empty = none
		bool synthetic = false;							// the durations come from the content: the recording of the user is put back at the end
		model::Recording kept;
		int settle = settling;
		int64_t done = 0, total = 0;					// pictures
		double started = 0.0;							// real time
		bool cancelled = false;
		media::Encoder encoder;
		std::unique_ptr<imgui_app::render::Target> target;	// the picture of the video, drawn off screen
		ImDrawList overlay{ ImGui::GetDrawListSharedData() };	// what the window shows
		ImVec2 window{ 0.0f, 0.0f };
	};

}
