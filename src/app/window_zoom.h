// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Full screen and reduce for the windows of the application (document reader, script editor, library of widgets). Call
// zoom_begin() just before ImGui::Begin and zoom_button() inside the window; the window comes back where it was when it is reduced.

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
		bool fill = false;				// the window takes the whole work area at the next frame
		bool apply = false;				// `pos` and `size` are imposed at the next frame
		ImVec2 pos, size;				// of the window before it filled the screen
	};

	// Imposes, for one frame, the change asked by the button; the user keeps moving and resizing the window freely afterwards
	inline void zoom_begin(WindowZoom& zoom)
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		if (zoom.fill)
		{
			ImGui::SetNextWindowPos(vp->WorkPos, ImGuiCond_Always);
			ImGui::SetNextWindowSize(vp->WorkSize, ImGuiCond_Always);
			zoom.fill = false;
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
		// Full or not is read from the window itself: it may have been moved, resized or restored by its settings since the last press
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const bool full = ImGui::GetWindowSize().x >= vp->WorkSize.x - 2.0f && ImGui::GetWindowSize().y >= vp->WorkSize.y - 2.0f;
		const ImRect bar = window->TitleBarRect();
		const ImVec2 min(bar.Max.x - pad - size - g.Style.ItemInnerSpacing.x - size, bar.Min.y + g.Style.FramePadding.y);
		const ImRect box(min, ImVec2(min.x + size, min.y + size));
		const ImGuiID id = window->GetID("##zoom");
		bool hovered = false, held = false;
		ImGui::PushClipRect(bar.Min, bar.Max, false);
		const bool pressed = ImGui::ButtonBehavior(box, id, &hovered, &held, ImGuiButtonFlags_PressedOnClick);	// on the press: a release that lands elsewhere cannot lose it
		if (hovered)
			window->DrawList->AddCircleFilled(box.GetCenter(), size * 0.5f + 1.0f, ImGui::GetColorU32(held ? ImGuiCol_ButtonActive : ImGuiCol_ButtonHovered), 12);
		const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
		const ImVec2 c = box.GetCenter();
		const float r = size * 0.27f;
		if (full)
		{
			// two squares, one behind the other
			window->DrawList->AddRect(ImVec2(c.x - r, c.y - r + 2.0f), ImVec2(c.x + r - 2.0f, c.y + r), color, 0.0f, 0, 1.5f);
			window->DrawList->AddRect(ImVec2(c.x - r + 2.0f, c.y - r), ImVec2(c.x + r, c.y + r - 2.0f), color, 0.0f, 0, 1.5f);
		}
		else
			window->DrawList->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), color, 0.0f, 0, 1.5f);
		ImGui::PopClipRect();
		if (hovered)
			ImGui::SetTooltip("%s", full ? TR("WIN_REDUCE") : TR("WIN_FULL"));
		if (!pressed)
			return false;
		if (full)
		{
			// back to the size it had, or to most of the screen when it never had another one
			if (zoom.size.x < 1.0f || zoom.size.x >= vp->WorkSize.x - 2.0f)
				zoom.pos = ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.1f, vp->WorkPos.y + vp->WorkSize.y * 0.1f), zoom.size = ImVec2(vp->WorkSize.x * 0.8f, vp->WorkSize.y * 0.8f);
			zoom.apply = true;
		}
		else
		{
			zoom.pos = ImGui::GetWindowPos();
			zoom.size = ImGui::GetWindowSize();
			zoom.fill = true;
		}
		return true;
	}
}

#endif
