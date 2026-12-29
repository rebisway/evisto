// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/slide_panel.h"
#include "editor/panels/panel_host.h"
#include "editor/panels/slide_host.h"
#include "editor/panels/rows.h"
#include "settings/preferences.h"
#include "view/layout.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cfloat>

namespace w = imgui_widgets;

namespace ui
{
	static constexpr float pi = 3.14159265358979f;

	void SlidePanel::draw(model::Slide& slide, const view::Layout& layout)
	{
		if (_slides.property_section(TR("PROP_SECTION_PLACEMENT###slide_placement"), _prefs.slide_sections.placement) && w::begin_form("##slide_placement", label_column()))
		{
			ImGui::BeginDisabled(slide.locked);
			const int index = (int)(&slide - _panels.presentation().slides.data());
			label_row("PROP_PLACEMENT");
			const char* placements[] = { TR("PROP_PLACEMENT_LINKED"), TR("LAYOUT_FREE") };
			int placement = slide.free_placement ? 1 : 0;
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::BeginDisabled(_panels.presentation().layout == model::LayoutKind::Free);
			if (ImGui::Combo("##placement", &placement, placements, IM_ARRAYSIZE(placements)))
			{
				if (placement == 1)
				{
					// Start at the position and size computed by the previous layout.
					const view::Layout current = view::Layout::compute(_panels.presentation());
					slide.x = current.centers[index].x, slide.y = current.centers[index].y;
					slide.scale = std::clamp(current.scales[index], model::Slide::min_scale, model::Slide::max_scale);
					slide.angle = current.turns[index] * 180.0f / pi;
					slide.placed = true;
				}
				slide.free_placement = placement == 1;
				_panels.touch();
			}
			ImGui::EndDisabled();
			if (slide.is_free(_panels.presentation().layout))
			{
				float x = slide.x, y = slide.y;
				if (!slide.placed && index < (int)layout.centers.size())
					x = layout.centers[index].x, y = layout.centers[index].y;
				w::row("X");
				bool changed = number("##x", x, 1.0f, -1e6, 1e6);
				w::row("Y");
				changed |= number("##y", y, 1.0f, -1e6, 1e6);
				if (changed)
					slide.x = x, slide.y = y, slide.placed = true, _panels.touch();
				// its own size; the diameter of the presentation is stored as none
				const float d = _panels.presentation().slide_diameter;
				for (auto [key, value] : { std::pair("PROP_WIDTH", &slide.width), std::pair("PROP_HEIGHT", &slide.height) })
				{
					float length = *value > 0.0f ? *value : d;
					label_row(key);
					ImGui::PushID(key);
					if (number("##size", length, 1.0f, 100.0, 10000.0))
						*value = length == d ? 0.0f : length, _panels.touch();
					ImGui::PopID();
				}
			}
			if (!slide.is_free(_panels.presentation().layout) && _panels.presentation().layout == model::LayoutKind::Star)
			{
				label_row("PROP_CENTER");
				if (ImGui::Checkbox("##center", &slide.center))
					_panels.touch();
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PROP_CENTER_TIP"));
			}
			if (_slides.slide_place_rows(slide))
				_panels.touch();
			ImGui::EndDisabled();
			w::end_form();
		}

		if (_slides.property_section(TR("PROP_SECTION_BEHAVIOR###slide_behavior"), _prefs.slide_sections.behavior) && w::begin_form("##slide_behavior", label_column()))
		{
			_slides.lock_rows(slide.visible, slide.locked);
			ImGui::BeginDisabled(slide.locked);
			label_row("PROP_STILL");
			if (ImGui::Checkbox("##still", &slide.still))
				_panels.touch();
			label_row("PROP_TRANSITION");
			if (transition_combo("##transition", slide.transition, true))
				_panels.touch();
			if (std::any_of(slide.widgets.begin(), slide.widgets.end(), [](const auto& w) { return w->body != model::Body::None; }))
			{
				label_row("PHYS_GRAVITY");
				if (number("##gravity", slide.gravity, 0.1f, -100.0, 100.0, "%.2f")) _panels.touch();
				label_row("PROP_SLIDE_CLOSED");
				if (ImGui::Checkbox("##closed", &slide.closed)) _panels.touch();
				ImGui::SetItemTooltip("%s", TR("PROP_SLIDE_CLOSED_TIP"));
			}
			// the wires which reach this slide; the first choice follows the preferences
			auto wire_combo = [&](const char* row, const char* id, int& value, std::initializer_list<const char*> keys) {
				label_row(row);
				std::string items = std::string(TR("TRANSITION_DEFAULT")) + '\0';
				for (const char* key : keys)
					items += std::string(TR(key)) + '\0';
				int item = value + 1;
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::Combo(id, &item, items.c_str()))
					value = item - 1, _panels.touch();
			};
			wire_combo("PREF_WIRE_STYLE", "##slide_wire_style", slide.wire_style, { "PREF_WIRE_CURVED", "PREF_WIRE_STRAIGHT", "PREF_WIRE_SQUARE", "PREF_WIRE_AROUND" });
			wire_combo("PREF_WIRE_LABELS", "##slide_wire_labels", slide.wire_labels, { "WIRE_LABELS_HIDDEN", "WIRE_LABELS_SHOWN" });
			label_row("PROP_OPENS");
			if (_slides.opens_row(slide.opens))
				_panels.touch();
			if (_slides.join_rows(slide))
				_panels.touch();
			ImGui::EndDisabled();
			w::end_form();
		}

		if (_slides.property_section(TR("PROP_SECTION_PARAMETERS###slide_parameters"), _prefs.slide_sections.parameters) && w::begin_form("##slide_parameters", label_column()))
		{
			ImGui::BeginDisabled(slide.locked);
			label_row("PROP_TITLE");
			if (w::input("##title", slide.title, TR("PROP_SLIDE_TITLE_HINT")))
				_panels.touch();
			label_row("PROP_ROUTES");
			if (w::input("##routes", slide.routes, TR("PROP_ROUTES_HINT")))
				_panels.touch();
			ImGui::SetItemTooltip("%s", TR("PROP_ROUTES_TIP"));
			if (_slides.steps_rows(slide))
				_panels.touch();
			label_row("PROP_NOTES");
			const float height = std::max(ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing(), ImGui::GetTextLineHeight() * 8.0f);
			if (notes.edit("##notes", slide.notes, ImVec2(-1.0f, height), &_checker, false))
				_panels.touch();
			ImGui::EndDisabled();
			w::end_form();
		}

	}
}
