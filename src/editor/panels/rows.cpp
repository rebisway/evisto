// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/rows.h"
#include "editor/panels/panel_host.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cfloat>
#include <string>

namespace w = imgui_widgets;

namespace ui
{
	float label_column()
	{
		return 150.0f * ImGui::GetFontSize() / 16.0f;
	}

	void label_row(const char* key)
	{
		const char* label = TR(key);
		w::row(label);
		// the label is still the last item
		if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
			return;
		const std::string tip = std::string(key) + "_TIP";
		const char* text = TR(tip.c_str());
		const bool explained = tip != text;					// a missing key answers itself
		if (!explained && ImGui::GetItemRectSize().x <= label_column())
			return;
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
		ImGui::TextUnformatted(explained ? text : label);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
		ImGui::SetNextItemWidth(-FLT_MIN);						// asked by the row, and lost to the tooltip
	}

	bool color_edit(const char* id, uint32_t& rgba, ImGuiColorEditFlags flags)
	{
		float c[4] = { (rgba >> 24 & 0xFF) / 255.0f, (rgba >> 16 & 0xFF) / 255.0f, (rgba >> 8 & 0xFF) / 255.0f, (rgba & 0xFF) / 255.0f };
		if (!ImGui::ColorEdit4(id, c, ImGuiColorEditFlags_AlphaBar | flags))
			return false;
		auto byte = [](float v) { return (uint32_t)std::clamp((int)(v * 255.0f + 0.5f), 0, 255); };
		rgba = byte(c[0]) << 24 | byte(c[1]) << 16 | byte(c[2]) << 8 | byte(c[3]);
		return true;
	}

	// Colour behind a picture; alpha 0 = transparent
	bool background_rows(uint32_t& color)
	{
		bool changed = false, on = (color & 0xFF) != 0;
		label_row("PROP_BACKGROUND_COLOR");
		if (ImGui::Checkbox("##has_background", &on))
			color = on ? 0xFFFFFFFF : 0, changed = true;
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_BACKGROUND_COLOR_TIP"));
		if (on)
		{
			w::row("");
			if (color_edit("##background", color))
				color |= 1, changed = true;				// the field stays while its opacity goes through 0
		}
		return changed;
	}

	bool number(const char* id, float& value, float speed, double lo, double hi, const char* format, const char* unit)
	{
		double v = value;
		if (!w::number(id, v, speed, lo, hi, format, unit))
			return false;
		value = (float)v;
		return true;
	}

	// A multiline field on a std::string, grown as the text grows
	bool multiline_field(const char* id, std::string& text, const ImVec2& size)
	{
		auto grow = [](ImGuiInputTextCallbackData* data) {
			if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
			{
				auto* s = static_cast<std::string*>(data->UserData);
				s->resize((size_t)data->BufTextLen);
				data->Buf = s->data();
			}
			return 0;
		};
		return ImGui::InputTextMultiline(id, text.data(), text.capacity() + 1, size, ImGuiInputTextFlags_CallbackResize, grow, &text);
	}

	bool path_button(const char* id, const std::string& path)
	{
		ImGui::PushID(id);
		std::string shown = path.empty() ? "-" : path;
		const float button = ImGui::CalcTextSize("...").x + 2.0f * ImGui::GetStyle().FramePadding.x;
		ImGui::SetNextItemWidth(std::max(1.0f, ImGui::GetContentRegionAvail().x - button - ImGui::GetStyle().ItemSpacing.x));
		ImGui::InputText("##path", shown.data(), shown.size() + 1, ImGuiInputTextFlags_ReadOnly);
		if (!path.empty())
			ImGui::SetItemTooltip("%s", path.c_str());
		ImGui::SameLine();
		const bool choose = ImGui::Button("...");
		ImGui::SetItemTooltip("%s", TR("BTN_CHOOSE"));
		ImGui::PopID();
		return choose;
	}

	bool transition_combo(const char* id, model::Transition& t, bool with_default)
	{
		const char* names[] = { TR("TRANSITION_DEFAULT"), TR("TRANSITION_FLY"), TR("TRANSITION_FADE"), TR("TRANSITION_PAGE"),
			TR("TRANSITION_FLIP"), TR("TRANSITION_ZOOM") };
		const int first = with_default ? 0 : 1;
		int k = (int)t - first;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (!ImGui::Combo(id, &k, names + first, IM_ARRAYSIZE(names) - first))
			return false;
		t = (model::Transition)(k + first);
		return true;
	}

	bool generated_row(PanelHost& host, std::string& file)
	{
		const std::vector<std::string> names = host.generated_names();
		if (names.empty())
			return false;
		label_row("PROP_IMAGE_GENERATED");
		std::vector<std::string> choices = { TR("GEN_NONE") };
		int chosen = 0;
		for (const std::string& name : names)
		{
			if (file == "gen:" + name)
				chosen = (int)choices.size();
			choices.push_back(name);
		}
		if (!w::combo("##generated", choices, chosen) || chosen < 0)
			return false;
		file = chosen ? "gen:" + choices[chosen] : "";
		return true;
	}
}
