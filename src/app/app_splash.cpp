// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Splash screen: the icon of the application comes to life (its slides gather on the wheel), then the view dives into
// its first slide and the window appears behind. A click or a key skips it.

#include "app/app.h"
#include "imgui_internal.h"
#include "common/version.h"
#include <algorithm>
#include <cmath>
#include <cfloat>

namespace ui
{
	static constexpr float splash_time = 2.1f;				// seconds
	static constexpr float dive_start = 1.5f;				// the end of the splash: the dive into the first slide

	// Progress from 0 to 1 between two times, slow at the end
	static float progress(float t, float from, float to)
	{
		const float u = 1.0f - std::clamp((t - from) / (to - from), 0.0f, 1.0f);
		return 1.0f - u * u * u;
	}

	static ImU32 faded(ImU32 color, float alpha)
	{
		const ImU32 a = (ImU32)((float)(color >> IM_COL32_A_SHIFT) * std::clamp(alpha, 0.0f, 1.0f));
		return (color & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
	}

	void App::show_splash()
	{
		_splash = 0.0f;
	}

	void App::splash_screen()
	{
		if (_splash < 0.0f)
			return;
		const ImGuiViewport& viewport = *ImGui::GetMainViewport();
		const ImVec2 lo = viewport.Pos, size = viewport.Size, hi(lo.x + size.x, lo.y + size.y);

		// takes the mouse: a click that skips the splash does nothing to what it hides
		ImGui::SetNextWindowPos(lo);
		ImGui::SetNextWindowSize(size);
		ImGui::SetNextWindowFocus();
		ImGui::Begin("##splash", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_NoBackground);
		ImGui::End();

		bool skip = ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right);
		for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_GamepadStart; key++)
			skip |= ImGui::IsKeyPressed((ImGuiKey)key, false);
		if (skip)
			_splash = std::max(_splash, dive_start);

		const float t = _splash;
		// the first frames are long, while everything loads: they must not eat the animation
		if (!_splash_held)
			_splash += std::min(ImGui::GetIO().DeltaTime, 1.0f / 30.0f);
		if (t >= splash_time)
		{
			_splash = -1.0f;
			return;
		}

		ImDrawList& draw = *ImGui::GetForegroundDrawList(ImGui::GetMainViewport());
		const float dive = std::clamp((t - dive_start) / (splash_time - dive_start), 0.0f, 1.0f);
		const float unit = std::min(size.x, size.y) * 0.5f;		// side of the icon
		const float zoom = 1.0f + 14.0f * dive * dive * dive;
		const float shown = 1.0f - dive * dive;					// opacity of the whole
		const float ring = unit * 0.33f, disc = unit * 0.085f;
		// the first slide, at the top of the wheel, comes to the middle of the window during the dive
		const ImVec2 middle(lo.x + size.x * 0.5f, lo.y + size.y * 0.5f - unit * 0.12f);
		const float slide_y = -ring * (1.0f - (1.0f - dive) * (1.0f - dive));
		auto place = [&](float x, float y) {
			return ImVec2(middle.x + x * zoom, middle.y + (y - slide_y) * zoom + unit * 0.12f * dive);
		};

		draw.PushClipRect(lo, hi);
		draw.AddRectFilled(lo, hi, faded(IM_COL32(27, 30, 38, 255), shown));

		const ImVec2 center = place(0.0f, 0.0f);
		draw.PathArcTo(center, ring * zoom, -IM_PI * 0.5f, -IM_PI * 0.5f + 2.0f * IM_PI * progress(t, 0.1f, 0.9f), 96);
		draw.PathStroke(faded(IM_COL32(58, 64, 80, 255), shown), ImDrawFlags_None, unit * 0.018f * zoom);

		constexpr int count = 8;
		for (int i = count - 1; i >= 0; i--)					// the first one over the others
		{
			const float come = progress(t, 0.05f * i, 0.05f * i + 0.7f);
			const float angle = -IM_PI * 0.5f + 2.0f * IM_PI * i / count - (1.0f - come) * 2.4f;
			const float away = ring * (1.0f + 2.2f * (1.0f - come));
			const float radius = disc * (i == 0 ? 1.6f : 1.0f) * (0.3f + 0.7f * come);
			const ImVec2 p = place(std::cos(angle) * away, std::sin(angle) * away);
			draw.AddCircleFilled(p, radius * zoom, faded(i == 0 ? IM_COL32(90, 160, 255, 255) : IM_COL32(112, 124, 150, 255), come * shown), 64);
			if (i == 0)
				for (int line = 0; line < 3; line++)				// its lines of text
				{
					const float width = radius * (line == 0 ? 0.62f : line == 1 ? 0.8f : 0.5f) * progress(t, 0.6f + 0.1f * line, 0.95f + 0.1f * line) * zoom;
					const float y = p.y + radius * 0.32f * (line - 1) * zoom, half = radius * 0.07f * zoom;
					if (width > half)
						draw.AddRectFilled(ImVec2(p.x - width, y - half), ImVec2(p.x + width, y + half), faded(IM_COL32(235, 242, 255, 255), shown), half);
				}
		}
		// the title of the talk, in the middle of the wheel
		const float beat = progress(t, 0.45f, 0.95f);
		draw.AddCircleFilled(center, unit * 0.1f * beat * zoom, faded(IM_COL32(255, 200, 70, 255), shown), 64);

		// the name and the version leave first
		const float name = progress(t, 0.6f, 1.1f) * (1.0f - std::min(dive * 3.0f, 1.0f));
		if (name > 0.0f)
		{
			ImFont* font = ImGui::GetFont();
			auto centered = [&](const char* text, float px, float y, ImU32 color) {
				const float w = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text).x;
				draw.AddText(font, px, ImVec2(middle.x - w * 0.5f, y), faded(color, name), text);
			};
			const float top = middle.y + unit * 0.5f + unit * 0.06f * (1.0f - name);
			centered("Evisto", unit * 0.2f, top, IM_COL32(235, 235, 240, 255));
			centered(EVISTO_VERSION, unit * 0.055f, top + unit * 0.22f, IM_COL32(140, 150, 172, 255));
		}
		draw.PopClipRect();
	}
}
