// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Timeline of the appearances of a slide: when each widget comes into view after its step, and how long it takes

#include "app/app.h"
#include "common/i18n.h"
#include <algorithm>
#include <cmath>

namespace ui
{
	void App::timeline_window()
	{
		if (!_show_timeline || _presenting)
			return;
		const float unit = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(unit * 40.0f, unit * 18.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("DLG_TIMELINE")) + "###timeline").c_str(), &_show_timeline))
		{
			ImGui::End();
			return;
		}
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
		{
			ImGui::TextDisabled("%s", TR("TIMELINE_EMPTY"));
			ImGui::End();
			return;
		}
		model::Slide& slide = _presentation.slides[_slide];
		const std::vector<int> order = slide.step_order();

		// the step which brings each widget: itself, or the next step after it; 0: the arrival on the slide
		std::vector<int> brought(slide.widgets.size(), 0);
		int count = 0;
		std::vector<int> waiting;
		for (int i : order)
		{
			waiting.push_back(i);
			if (slide.widgets[i]->focusable && slide.widgets[i]->visible)
			{
				count++;
				for (int w : waiting)
					brought[w] = count;
				waiting.clear();
			}
		}
		std::vector<int> rows;
		for (int i : order)
			if (slide.widgets[i]->appear != model::Appear::None)
				rows.push_back(i);
		if (rows.empty())
		{
			ImGui::TextWrapped("%s", TR("TIMELINE_EMPTY"));
			ImGui::End();
			return;
		}
		std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) { return brought[a] < brought[b]; });

		// plays the appearances of a step, or all of them, on the canvas
		auto play = [&](int step) {
			for (int i : rows)
				if (step < 0 || brought[i] == step)
					slide.widgets[i]->appear_start = opening_clock() + slide.widgets[i]->appear_delay;
		};
		if (ImGui::Button(TR("TIMELINE_PLAY")))
			play(-1);
		ImGui::SameLine();
		ImGui::TextDisabled("%s", TR("TIMELINE_HINT"));

		float span = 2.0f;									// seconds shown
		for (int i : rows)
			span = std::max(span, slide.widgets[i]->appear_delay + slide.widgets[i]->appear_duration + 0.5f);
		// the scale stays still while a bar is dragged
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && _timeline_span > 0.0f)
			span = _timeline_span;
		_timeline_span = span;

		if (ImGui::BeginTable("##timeline", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn(TR("TIMELINE_STEP"), ImGuiTableColumnFlags_WidthFixed, unit * 4.0f);
			ImGui::TableSetupColumn("Widget", ImGuiTableColumnFlags_WidthFixed, unit * 12.0f);
			ImGui::TableSetupColumn(TR("TIMELINE_SECONDS"), ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();
			for (int i : rows)
			{
				model::Widget& widget = *slide.widgets[i];
				ImGui::PushID(i);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				const std::string step = brought[i] > 0 ? std::to_string(brought[i]) : std::string(TR("TIMELINE_ARRIVAL"));
				if (ImGui::SmallButton((step + "##play").c_str()))
					play(brought[i]);
				ImGui::TableNextColumn();
				if (ImGui::Selectable(widget_label(widget).c_str(), i == _widget))
					go_to(_slide, i);
				ImGui::TableNextColumn();
				const ImVec2 at = ImGui::GetCursorScreenPos();
				const float width = std::max(ImGui::GetContentRegionAvail().x, unit * 4.0f), height = ImGui::GetTextLineHeight();
				const float per_second = width / span;
				const float x0 = at.x + widget.appear_delay * per_second, x1 = x0 + std::max(widget.appear_duration * per_second, unit * 0.5f);
				ImDrawList* list = ImGui::GetWindowDrawList();
				for (int s = 1; s < (int)span + 1; s++)
					list->AddLine(ImVec2(at.x + s * per_second, at.y), ImVec2(at.x + s * per_second, at.y + height), ImGui::GetColorU32(ImGuiCol_Border));
				// the bar moves the delay, its right end changes the duration
				const bool locked = is_locked(_slide, i);
				ImGui::BeginDisabled(locked);
				ImGui::SetCursorScreenPos(ImVec2(x1 - unit * 0.4f, at.y));
				ImGui::InvisibleButton("##end", ImVec2(unit * 0.8f, height));
				const bool end_active = ImGui::IsItemActive(), end_hovered = ImGui::IsItemHovered();
				const bool end_start = ImGui::IsItemActivated();
				ImGui::SetCursorScreenPos(ImVec2(x0, at.y));
				ImGui::InvisibleButton("##bar", ImVec2(std::max(x1 - x0 - unit * 0.4f, unit * 0.3f), height));
				const bool bar_active = ImGui::IsItemActive(), bar_hovered = ImGui::IsItemHovered();
				if (end_start || ImGui::IsItemActivated())
					_timeline_grab = end_active ? widget.appear_duration : widget.appear_delay;
				ImGui::EndDisabled();
				if (end_active || bar_active)
				{
					const float moved = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0f).x / per_second;
					const float value = std::round((_timeline_grab + moved) * 20.0f) / 20.0f;		// steps of 50 ms
					float& target = end_active ? widget.appear_duration : widget.appear_delay;
					const float next = std::clamp(value, end_active ? 0.05f : 0.0f, end_active ? 10.0f : 30.0f);
					if (next != target)
						target = next, touch();
				}
				if (end_hovered || end_active)
					ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
				if (end_hovered || end_active || bar_hovered || bar_active)
					ImGui::SetTooltip("+%.2f s, %.2f s", widget.appear_delay, widget.appear_duration);
				list->AddRectFilled(ImVec2(x0, at.y + 1.0f), ImVec2(x1, at.y + height - 1.0f),
					ImGui::GetColorU32(bar_hovered || bar_active || end_active ? ImGuiCol_SliderGrabActive : ImGuiCol_SliderGrab), unit * 0.2f);
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		ImGui::End();
	}
}
