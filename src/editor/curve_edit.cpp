// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/curve_edit.h"
#include "common/i18n.h"
#include "imgui.h"
#include <algorithm>
#include <cfloat>
#include <iterator>

namespace ui
{
	static constexpr Curve ready_made[] = {
		{ true, 0.0f, 0.0f, 1.0f, 1.0f },			// steady
		{ true, 0.55f, 0.0f, 1.0f, 0.45f },			// gathers speed
		{ true, 0.0f, 0.55f, 0.45f, 1.0f },			// slows down
		{ true, 0.83f, 0.0f, 0.17f, 1.0f },			// soft at both ends
		{ true, 0.34f, 1.56f, 0.64f, 1.0f },		// goes a little too far, then settles
	};

	bool curve_edit(const char* id, Curve& curve)
	{
		bool changed = false;
		ImGui::PushID(id);

		// 0: automatic, then the ready-made ones, then any other shape
		const char* names[] = { TR("CURVE_AUTO"), TR("CURVE_LINEAR"), TR("CURVE_IN"), TR("CURVE_OUT"), TR("CURVE_SOFT"), TR("CURVE_OVERSHOOT"), TR("CURVE_CUSTOM") };
		const int custom = (int)std::size(names) - 1;
		int k = curve.set ? custom : 0;
		for (int i = 0; curve.set && i < (int)std::size(ready_made); i++)
			if (curve.same_shape(ready_made[i]))
				k = i + 1;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::Combo("##curve", &k, names, (int)std::size(names)))
		{
			if (k == 0)
				curve.set = false;
			else if (k < custom)
				curve = ready_made[k - 1];
			else
				curve.set = true;							// the shape on screen, to be dragged
			changed = true;
		}
		ImGui::SetItemTooltip("%s", TR("CURVE_TIP"));
		if (!curve.set)
		{
			ImGui::PopID();
			return changed;
		}

		// the graph: the square from 0 to 1 takes 40 % of the height, the rest is for a curve that overshoots
		const float width = std::max(ImGui::GetContentRegionAvail().x, 40.0f), height = std::min(width, ImGui::GetFontSize() * 9.0f);
		const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + width, a.y + height);
		const float pad = ImGui::GetFontSize() * 0.6f, side = width - pad * 2.0f, unit = height * 0.4f;
		auto place = [&](float x, float y) { return ImVec2(a.x + pad + x * side, b.y - height * 0.3f - y * unit); };
		ImGui::InvisibleButton("##graph", ImVec2(width, height));
		const bool hovered = ImGui::IsItemHovered();
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		ImGuiStorage* storage = ImGui::GetStateStorage();
		const ImGuiID grabbed = ImGui::GetID("grabbed");
		if (ImGui::IsItemActivated())
		{
			// the nearest handle comes to the mouse
			const ImVec2 p = place(curve.x1, curve.y1), q = place(curve.x2, curve.y2);
			const float dp = (p.x - mouse.x) * (p.x - mouse.x) + (p.y - mouse.y) * (p.y - mouse.y);
			const float dq = (q.x - mouse.x) * (q.x - mouse.x) + (q.y - mouse.y) * (q.y - mouse.y);
			storage->SetInt(grabbed, dp <= dq ? 1 : 2);
		}
		if (ImGui::IsItemActive())
		{
			const bool first = storage->GetInt(grabbed, 1) == 1;
			float& x = first ? curve.x1 : curve.x2;
			float& y = first ? curve.y1 : curve.y2;
			const float nx = std::clamp((mouse.x - a.x - pad) / side, 0.0f, 1.0f);
			const float ny = std::clamp((b.y - height * 0.3f - mouse.y) / unit, Curve::min_y, Curve::max_y);
			changed |= nx != x || ny != y;
			x = nx, y = ny;
		}

		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->PushClipRect(a, b, true);
		dl->AddRectFilled(a, b, ImGui::GetColorU32(ImGuiCol_FrameBg), ImGui::GetStyle().FrameRounding);
		const ImU32 faint = ImGui::GetColorU32(ImGuiCol_Text, 0.2f), line = ImGui::GetColorU32(ImGuiCol_Text, 0.6f), mark = ImGui::GetColorU32(ImGuiCol_CheckMark);
		dl->AddRect(place(0.0f, 1.0f), place(1.0f, 0.0f), faint);
		dl->AddLine(place(0.0f, 0.0f), place(curve.x1, curve.y1), line);
		dl->AddLine(place(1.0f, 1.0f), place(curve.x2, curve.y2), line);
		dl->AddBezierCubic(place(0.0f, 0.0f), place(curve.x1, curve.y1), place(curve.x2, curve.y2), place(1.0f, 1.0f), mark, 2.0f);
		const float r = ImGui::GetFontSize() * 0.3f;
		dl->AddCircleFilled(place(curve.x1, curve.y1), r, mark);
		dl->AddCircleFilled(place(curve.x2, curve.y2), r, mark);
		if (hovered && !ImGui::IsItemActive())
		{
			// the pace itself: a dot goes across under the curve, with a pause at the end
			const float t = (float)(ImGui::GetTime() / 1.4 - (double)(long long)(ImGui::GetTime() / 1.4)) * 1.4f;
			dl->AddCircleFilled(ImVec2(place(curve.at(std::min(t, 1.0f)), 0.0f).x, b.y - r * 1.5f), r, line);
		}
		dl->PopClipRect();
		ImGui::PopID();
		return changed;
	}
}
