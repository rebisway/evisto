// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Rehearsal: the talk is timed slide by slide, the times are kept with the presentation and guide the next talks

#include "app/app.h"
#include "common/i18n.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ui
{
	std::string App::duration_text(double seconds)
	{
		const int s = (int)(seconds + 0.5);
		char text[24];
		if (s >= 3600)
			std::snprintf(text, sizeof(text), "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
		else
			std::snprintf(text, sizeof(text), "%d:%02d", s / 60, s % 60);
		return text;
	}

	// Time on the current slide against its rehearsal, and how far ahead or behind the rehearsed talk is
	void App::presenter_pace()
	{
		const int count = (int)_presentation.slides.size();
		ImGui::BeginGroup();
		if (_rehearsing)
		{
			ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.29f, 1.0f), "%s", TR("PRESENTER_REHEARSING"));
			if (_slide >= 0 && _slide < count)
				ImGui::SameLine(0.0f, ImGui::GetFontSize());
		}
		if (_slide >= 0 && _slide < count)
		{
			const double here = glfwGetTime() - _slide_shown_since;
			const float rehearsed = _presentation.slides[_slide].rehearsed;
			std::string line = i18n::fmt(TR("PRESENTER_ON_SLIDE"), duration_text(here).c_str());
			if (rehearsed > 0.0f)
				line += "  ·  " + i18n::fmt(TR("PRESENTER_REHEARSED"), duration_text(rehearsed).c_str());
			ImGui::TextUnformatted(line.c_str());
			// where the rehearsal was when it left this slide, against where the talk is now
			double before = 0.0;
			bool known = true;
			for (int i = 0; i < _slide; i++)
				before += _presentation.slides[i].rehearsed, known = known && _presentation.slides[i].rehearsed > 0.0f;
			if (known && rehearsed > 0.0f)
			{
				const double late = (glfwGetTime() - _talk_start) - (before + std::min(here, (double)rehearsed));
				if (std::abs(late) >= 5.0)
					ImGui::TextColored(late > 0.0 ? ImVec4(1.0f, 0.48f, 0.48f, 1.0f) : ImVec4(0.3f, 0.76f, 0.54f, 1.0f), "%s",
						i18n::fmt(TR(late > 0.0 ? "PRESENTER_BEHIND" : "PRESENTER_AHEAD"), duration_text(std::abs(late)).c_str()).c_str());
				else
					ImGui::TextDisabled("%s", TR("PRESENTER_ON_TIME"));
			}
		}
		ImGui::EndGroup();
	}

	void App::start_rehearsal()
	{
		start_presenting(true);
		if (!_presenting)
			return;
		_rehearsing = true;
		_rehearse_times.assign(_presentation.slides.size(), 0.0);
		_rehearse_slide = -1;
		_rehearse_since = _rehearse_start = glfwGetTime();
		_talk_start = _rehearse_start;
	}

	// The time since the last frame goes to the slide that was shown
	void App::rehearse_tick()
	{
		const double now = glfwGetTime();
		if (_presenting && _slide != _rehearse_slide)
			_slide_shown_since = now;
		if (_rehearsing && _rehearse_slide >= 0 && _rehearse_slide < (int)_rehearse_times.size())
			_rehearse_times[_rehearse_slide] += now - _rehearse_since;
		_rehearse_slide = _slide;
		_rehearse_since = now;
	}

	void App::finish_rehearsal()
	{
		if (!_rehearsing)
			return;
		rehearse_tick();
		_rehearsing = false;
		_rehearse_total = glfwGetTime() - _rehearse_start;
		// a slide that was not reached keeps the time of an earlier rehearsal
		for (size_t i = 0; i < _rehearse_times.size() && i < _presentation.slides.size(); i++)
			if (_rehearse_times[i] >= 0.5)
				_presentation.slides[i].rehearsed = (float)_rehearse_times[i];
		touch();
		_show_rehearsal = true;
	}

	// The times of the last rehearsal, slide by slide, against the planned duration
	void App::rehearsal_window()
	{
		if (!_show_rehearsal || _presenting)
			return;
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(em * 30.0f, em * 28.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("DLG_REHEARSAL")) + "###rehearsal").c_str(), &_show_rehearsal))
		{
			ImGui::End();
			return;
		}
		double total = 0.0, longest = 1.0;
		for (const auto& s : _presentation.slides)
			total += s.rehearsed, longest = std::max(longest, (double)s.rehearsed);
		const double planned = _presentation.duration * 60.0;
		ImGui::Text("%s", i18n::fmt(TR("REHEARSAL_TOTAL"), duration_text(total).c_str()).c_str());
		if (planned > 0.0)
		{
			ImGui::SameLine();
			const bool over = total > planned;
			ImGui::TextColored(over ? ImVec4(1.0f, 0.48f, 0.48f, 1.0f) : ImVec4(0.3f, 0.76f, 0.54f, 1.0f), "%s",
				i18n::fmt(TR(over ? "REHEARSAL_OVER" : "REHEARSAL_UNDER"), duration_text(std::abs(total - planned)).c_str(), duration_text(planned).c_str()).c_str());
		}
		ImGui::Separator();
		if (ImGui::BeginTable("##times", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing())))
		{
			ImGui::TableSetupColumn("##slide", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("##bar", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("##time", ImGuiTableColumnFlags_WidthFixed, em * 4.0f);
			// the share of the planned duration each slide may take, when there is one
			const double fair = planned > 0.0 && !_presentation.slides.empty() ? planned / _presentation.slides.size() : 0.0;
			for (int i = 0; i < (int)_presentation.slides.size(); i++)
			{
				const auto& s = _presentation.slides[i];
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::PushID(i);
				if (ImGui::Selectable((std::to_string(i + 1) + ". " + i18n::local(s.title)).c_str(), _slide == i, ImGuiSelectableFlags_SpanAllColumns))
					go_to(i, -1);
				ImGui::PopID();
				ImGui::TableNextColumn();
				const ImVec2 at = ImGui::GetCursorScreenPos();
				const float w = ImGui::GetContentRegionAvail().x * (float)(s.rehearsed / longest);
				const bool long_one = fair > 0.0 && s.rehearsed > fair * 1.5;
				ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(at.x, at.y + em * 0.2f), ImVec2(at.x + w, at.y + em * 0.9f),
					long_one ? IM_COL32(255, 122, 122, 200) : IM_COL32(90, 160, 255, 200), em * 0.2f);
				ImGui::TableNextColumn();
				if (s.rehearsed > 0.0f)
					ImGui::TextUnformatted(duration_text(s.rehearsed).c_str());
				else
					ImGui::TextDisabled("-");
			}
			ImGui::EndTable();
		}
		if (ImGui::Button(TR("MENU_REHEARSE")))
			_show_rehearsal = false, start_rehearsal();
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_CLEAR_TIMES")))
		{
			for (auto& s : _presentation.slides)
				s.rehearsed = 0.0f;
			touch();
		}
		ImGui::End();
	}
}
