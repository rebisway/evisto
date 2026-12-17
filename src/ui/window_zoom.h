// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Full screen and reduce for the windows of the application (document reader, script editor). Call zoom_begin() just before
// ImGui::Begin and zoom_button() inside the window; the window comes back where it was when it is reduced.

#pragma once
#ifndef _WINDOW_ZOOM_H
#define _WINDOW_ZOOM_H

#include "imgui.h"
#include "common/i18n.h"

namespace ui
{
	struct WindowZoom
	{
		bool full = false;
		bool apply = false;				// the position and the size are imposed at the next frame
		ImVec2 pos, size;				// of the window before it filled the screen
	};

	// Imposes the position and the size while the window is full, and when it is reduced again
	inline void zoom_begin(WindowZoom& zoom)
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		if (zoom.full)
		{
			ImGui::SetNextWindowPos(vp->WorkPos, ImGuiCond_Always);
			ImGui::SetNextWindowSize(vp->WorkSize, ImGuiCond_Always);
		}
		else if (zoom.apply)
		{
			ImGui::SetNextWindowPos(zoom.pos, ImGuiCond_Always);
			ImGui::SetNextWindowSize(zoom.size, ImGuiCond_Always);
			zoom.apply = false;
		}
	}

	// Button that switches between the two; returns true when it was pressed
	inline bool zoom_button(WindowZoom& zoom)
	{
		if (!ImGui::Button(zoom.full ? TR("WIN_REDUCE") : TR("WIN_FULL")))
			return false;
		if (!zoom.full)
		{
			zoom.pos = ImGui::GetWindowPos();
			zoom.size = ImGui::GetWindowSize();
		}
		else
			zoom.apply = true;
		zoom.full = !zoom.full;
		return true;
	}
}

#endif
