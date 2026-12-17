// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Full screen and reduce for the windows of the application (document reader, script editor). Call zoom_begin() just before
// ImGui::Begin and zoom_button() inside the window; the window comes back where it was when it is reduced.

#pragma once
#ifndef _WINDOW_ZOOM_H
#define _WINDOW_ZOOM_H

#include "imgui.h"
#include "imgui_internal.h"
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

	// Button in the title bar, beside the one that closes the window, that switches between the two; returns true when it was pressed
	inline bool zoom_button(WindowZoom& zoom)
	{
		ImGuiContext& g = *GImGui;
		ImGuiWindow* window = ImGui::GetCurrentWindow();
		const float size = g.FontSize, pad = g.Style.FramePadding.x;
		const ImRect bar = window->TitleBarRect();
		const ImVec2 min(bar.Max.x - pad - size - g.Style.ItemInnerSpacing.x - size, bar.Min.y + g.Style.FramePadding.y);
		const ImRect box(min, ImVec2(min.x + size, min.y + size));
		const ImGuiID id = window->GetID("##zoom");
		bool hovered = false, held = false;
		ImGui::PushClipRect(bar.Min, bar.Max, false);
		const bool pressed = ImGui::ButtonBehavior(box, id, &hovered, &held);
		if (hovered)
			window->DrawList->AddCircleFilled(box.GetCenter(), size * 0.5f + 1.0f, ImGui::GetColorU32(held ? ImGuiCol_ButtonActive : ImGuiCol_ButtonHovered), 12);
		const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
		const ImVec2 c = box.GetCenter();
		const float r = size * 0.27f;
		if (zoom.full)
		{
			// two squares, one behind the other
			window->DrawList->AddRect(ImVec2(c.x - r, c.y - r + 2.0f), ImVec2(c.x + r - 2.0f, c.y + r), color, 0.0f, 0, 1.5f);
			window->DrawList->AddRect(ImVec2(c.x - r + 2.0f, c.y - r), ImVec2(c.x + r, c.y + r - 2.0f), color, 0.0f, 0, 1.5f);
		}
		else
			window->DrawList->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), color, 0.0f, 0, 1.5f);
		ImGui::PopClipRect();
		if (hovered)
			ImGui::SetTooltip("%s", zoom.full ? TR("WIN_REDUCE") : TR("WIN_FULL"));
		if (!pressed)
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
