// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Presenter screen: a second window (another monitor when there is one) with the timer, the current and next positions
// and the notes of the slide. Its keys move along the presentation as those of the main window do.

#include "app/app.h"
#include "app/annotations.h"
#include "app/rehearsal.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "common/i18n.h"
#include "common/logger.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <ctime>

namespace ui
{
	using Ink = Annotations::Ink;

	static const ImU32 highlight_color = IM_COL32(90, 160, 255, 255);

	static ImU32 to_imgui(uint32_t rgba)
	{
		return IM_COL32(rgba >> 24 & 0xFF, rgba >> 16 & 0xFF, rgba >> 8 & 0xFF, rgba & 0xFF);
	}

	void App::toggle_presenter()
	{
		_prefs.presenter_screen = !_presenter.is_open();
		_presenter_failed = false;
		save_preferences();
	}

	void App::presenter()
	{
		if (_presenter.close_requested())
		{
			_presenter.close();
			_prefs.presenter_screen = false;
			save_preferences();
		}
		if (!_prefs.presenter_screen)
		{
			_presenter.close();
			return;
		}
		if (!_presenter.is_open())
		{
			if (_presenter_failed)
				return;
			// another monitor when there is one: the main window shows the slides to the audience
			const int monitor = imgui_app::SecondWindow::monitor_count() > 1 ? (window_monitor() == 0 ? 1 : 0) : -1;
			if (!_presenter.open(_window, TR("MENU_PRESENTER"), monitor))
			{
				_presenter_failed = true;
				Logger::error("cannot create the presenter window");
				status(TR("MSG_PRESENTER_FAILED"), true);
				return;
			}
			set_icon(_presenter.handle());
			_talk_start = glfwGetTime();
		}
		_presenter.frame([this] { presenter_ui(); });
	}

	void App::presenter_ui()
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->Pos);
		ImGui::SetNextWindowSize(vp->Size);
		ImGui::Begin("##presenter", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_NoBringToFrontOnFocus);

		// keys of the presenter: the same steps as in the main window
		if (!ImGui::GetIO().WantTextInput)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_PageDown))
				step(1, ImGui::GetIO().KeyAlt);
			if (ImGui::IsKeyPressed(ImGuiKey_Space))
				jump_slide(ImGui::GetIO().KeyCtrl ? -1 : 1);
			if (ImGui::GetIO().KeyAlt && ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false))
				come_back();
			else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_PageUp))
				step(-1);
			if (ImGui::IsKeyPressed(ImGuiKey_Home, false) || ImGui::IsKeyPressed(ImGuiKey_C, false))
				overview(true);
			if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, false))
				change_level(1);
			if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, false))
				change_level(-1);
			if (!_overview_shown && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) && !activate(_slide, _widget))
				activate(_slide, -1);
			if (_annotations->available() && !ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyAlt)
				for (const auto& [key, ink] : { std::pair(ImGuiKey_P, Ink::Pen), std::pair(ImGuiKey_H, Ink::Highlighter), std::pair(ImGuiKey_E, Ink::Eraser) })
					if (ImGui::IsKeyPressed(key, false))
						_annotations->toggle(ink);
			if (_presenting && !_annotations->just_put_away() && ImGui::IsKeyPressed(ImGuiKey_F5, false))
				_stop_presenting = true;
		}

		// top bar: elapsed time, clock, position, buttons
		const float base = ImGui::GetFontSize();
		const int elapsed = (int)(glfwGetTime() - _talk_start);
		char timer[32];
		std::snprintf(timer, sizeof(timer), "%d:%02d:%02d", elapsed / 3600, elapsed / 60 % 60, elapsed % 60);
		const std::time_t now = std::time(nullptr);
		std::tm local{};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif
		char clock[16];
		std::strftime(clock, sizeof(clock), "%H:%M", &local);
		const double planned = _presentation.duration * 60.0;
		if (_prefs.presenter_timer)
		{
			ImGui::PushFont(nullptr, base * 2.2f);
			if (planned > 0.0 && elapsed > planned)
				ImGui::TextColored(ImVec4(1.0f, 0.48f, 0.48f, 1.0f), "%s", timer);
			else
				ImGui::TextUnformatted(timer);
			if (planned > 0.0)
			{
				ImGui::SameLine(0.0f, base * 0.4f);
				ImGui::TextDisabled("/ %s", duration_text(planned).c_str());
			}
			ImGui::SameLine(0.0f, base * 2.0f);
			ImGui::TextDisabled("%s", clock);
			ImGui::PopFont();
			ImGui::SameLine(0.0f, base * 2.0f);
			_rehearsal->draw_pace(_presentation, _slide, _talk_start);
			ImGui::SameLine(0.0f, base * 2.0f);
		}
		ImGui::BeginGroup();
		const int count = (int)_presentation.slides.size();
		if (_slide >= 0 && _slide < count)
		{
			const int widgets = (int)_presentation.slides[_slide].widgets.size();
			ImGui::Text("%s", i18n::fmt(TR("PRESENTER_POSITION"), _slide + 1, count).c_str());
			if (_widget >= 0)
				ImGui::TextDisabled("%s", i18n::fmt(TR("PRESENTER_WIDGET"), _widget + 1, widgets).c_str());
		}
		else
			ImGui::TextDisabled("%s", TR("PRESENTER_OVERVIEW"));
		ImGui::EndGroup();
		ImGui::SameLine(0.0f, base * 2.0f);
		if (ImGui::ArrowButton("##previous", ImGuiDir_Left))
			step(-1);
		ImGui::SameLine();
		if (ImGui::ArrowButton("##next", ImGuiDir_Right))
			step(1);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_OVERVIEW")))
			overview(true);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_RESET_TIMER")))
			_talk_start = glfwGetTime();
		ImGui::SameLine();
		if (ImGui::Button(TR("INK_PEN")))
			_annotations->set(_annotations->ink() == Ink::Off ? Ink::Pen : Ink::Off);
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_PRESENTER_KEYS")))
			_prefs.presenter_keys = !_prefs.presenter_keys, save_preferences();
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_PRESENTER_LAYOUT")))
			ImGui::OpenPopup("##layout");
		if (ImGui::BeginPopup("##layout"))
		{
			bool changed = ImGui::Checkbox(TR("PRESENTER_TIMER"), &_prefs.presenter_timer);
			changed |= ImGui::Checkbox(TR("PRESENTER_NEXT"), &_prefs.presenter_next);
			changed |= ImGui::Checkbox(TR("PRESENTER_NOTES"), &_prefs.presenter_notes);
			ImGui::SetNextItemWidth(base * 12.0f);
			ImGui::SliderFloat(TR("PRESENTER_SPLIT"), &_prefs.presenter_split, 0.3f, 0.8f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			changed |= ImGui::IsItemDeactivatedAfterEdit();
			ImGui::SetNextItemWidth(base * 12.0f);
			ImGui::SliderFloat(TR("PRESENTER_NOTES_SIZE"), &_prefs.presenter_notes_size, 1.0f, 3.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
			changed |= ImGui::IsItemDeactivatedAfterEdit();
			if (changed)
				save_preferences();
			ImGui::EndPopup();
		}
		ImGui::Separator();
		if (_prefs.presenter_keys)
			presenter_keys();

		// current position on the left, next one and the notes on the right
		const ImVec2 area_pos = ImGui::GetCursorScreenPos();
		const ImVec2 area = ImGui::GetContentRegionAvail();
		const float gap = base;
		// the next position and the notes share the right side; alone, the current position takes the whole width
		const bool side = _prefs.presenter_next || _prefs.presenter_notes;
		const float left_w = side ? area.x * _prefs.presenter_split : area.x, right_w = area.x - left_w - gap;
		presenter_view(TR("PRESENTER_CURRENT"), area_pos, ImVec2(left_w, area.y), _slide, _widget, true);

		int next_slide = -1, next_widget = -1;
		const ImVec2 next_pos(area_pos.x + left_w + gap, area_pos.y);
		const float next_h = !_prefs.presenter_next ? 0.0f : _prefs.presenter_notes ? area.y * 0.45f : area.y;
		if (_prefs.presenter_next)
		{
			if (neighbour(1, next_slide, next_widget))
				presenter_view(TR("PRESENTER_NEXT"), next_pos, ImVec2(right_w, next_h), next_slide, next_widget, false);
			else
			{
				ImGui::SetCursorScreenPos(next_pos);
				ImGui::TextDisabled("%s", TR("PRESENTER_END"));
			}
		}

		// notes of the current slide, large
		if (_prefs.presenter_notes)
		{
			const float used = _prefs.presenter_next ? next_h + gap : 0.0f;
			ImGui::SetCursorScreenPos(ImVec2(next_pos.x, next_pos.y + used));
			ImGui::BeginChild("##notes", ImVec2(right_w, area.y - used), ImGuiChildFlags_Borders);
			ImGui::TextDisabled("%s", TR("PRESENTER_NOTES"));
			ImGui::PushFont(nullptr, base * _prefs.presenter_notes_size);
			const std::string notes = _slide >= 0 && _slide < count ? i18n::local(_presentation.slides[_slide].notes) : "";
			if (notes.empty())
				ImGui::TextDisabled("%s", TR("PRESENTER_NO_NOTES"));
			else
				ImGui::TextWrapped("%s", notes.c_str());
			ImGui::PopFont();
			ImGui::EndChild();
		}
		ImGui::End();
	}

	// The keys of the talk on as many lines as needed: "key;action|key;action"
	void App::presenter_keys()
	{
		const float em = ImGui::GetFontSize(), pad = em * 0.35f;
		const std::string keys = TR("PRESENTER_KEYS");
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const float right = origin.x + ImGui::GetContentRegionAvail().x, line = em * 1.6f;
		ImDrawList* dl = ImGui::GetWindowDrawList();
		ImVec2 at = origin;
		for (size_t from = 0; from < keys.size();)
		{
			const size_t end = std::min(keys.find('|', from), keys.size()), cut = std::min(keys.find(';', from), end);
			const std::string key = keys.substr(from, cut - from), action = cut < end ? keys.substr(cut + 1, end - cut - 1) : "";
			const float key_w = ImGui::CalcTextSize(key.c_str()).x + pad * 2.0f, width = key_w + pad + ImGui::CalcTextSize(action.c_str()).x;
			if (at.x > origin.x && at.x + width > right)
				at = ImVec2(origin.x, at.y + line);
			dl->AddRectFilled(at, ImVec2(at.x + key_w, at.y + em * 1.3f), ImGui::GetColorU32(ImGuiCol_FrameBg), em * 0.25f);
			dl->AddText(ImVec2(at.x + pad, at.y + em * 0.15f), ImGui::GetColorU32(ImGuiCol_Text), key.c_str());
			dl->AddText(ImVec2(at.x + key_w + pad, at.y + em * 0.15f), ImGui::GetColorU32(ImGuiCol_TextDisabled), action.c_str());
			at.x += width + em * 1.2f;
			from = end + 1;
		}
		ImGui::Dummy(ImVec2(0.0f, at.y - origin.y + line));
	}

	void App::presenter_view(const char* label, const ImVec2& pos, const ImVec2& size, int slide, int widget, bool highlight)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const float label_h = ImGui::GetTextLineHeightWithSpacing();
		dl->AddText(pos, ImGui::GetColorU32(ImGuiCol_TextDisabled), label);
		const ImVec2 a(pos.x, pos.y + label_h), b(pos.x + size.x, pos.y + size.y);
		if (b.x - a.x < 10.0f || b.y - a.y < 10.0f)
			return;
		dl->AddRectFilled(a, b, to_imgui(_prefs.background));
		_renderer->draw_background(dl, _presentation, _textures, a, b);

		// a camera of its own, framed at once on the slide (whole) or on the wheel when there is no position yet
		view::Camera cam;
		cam.set_viewport(a, ImVec2(b.x - a.x, b.y - a.y));
		const bool valid = slide >= 0 && slide < (int)_presentation.slides.size();
		const ImVec2 lo = valid ? _layout.slide_min(slide) : _layout.bounds_min, hi = valid ? _layout.slide_max(slide) : _layout.bounds_max;
		const view::View whole = cam.fit(lo, hi, 0.03f);
		cam.set(valid ? _layout.real_view(slide, whole) : whole);
		// the next position is a widget: it is framed itself, as the audience will see it
		const auto* widgets = valid ? &_presentation.slides[slide].widgets : nullptr;
		const bool has_widget = widgets && widget >= 0 && widget < (int)widgets->size();
		if (has_widget && !highlight)
		{
			const model::Widget::Place at = (*widgets)[widget]->place();
			cam.set(_layout.real_view(slide, cam.fit(_layout.widget_min(slide, at.frame), _layout.widget_max(slide, at.frame), 0.05f, at.angle)));
		}

		dl->PushClipRect(a, b, true);
		_renderer->draw(dl, cam, _layout, _presentation, _textures, _prefs.background, false);
		_annotations->draw(dl, cam);
		// the current widget, outlined on its whole slide
		if (has_widget && highlight)
		{
			const view::Camera seen = _layout.seen_from(slide, cam);
			ImVec2 corners[4];
			_layout.widget_corners(slide, *(*widgets)[widget], corners);
			for (ImVec2& corner : corners)
				corner = seen.to_screen(corner);
			dl->AddPolyline(corners, 4, highlight_color, ImDrawFlags_Closed, 2.0f);
		}
		dl->PopClipRect();
	}
}
