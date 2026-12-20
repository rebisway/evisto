// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Live scripts of the slides: each script widget large enough and upright on screen gets an ImGui window over its
// panel, at the zoom of the camera, in which its Python code draws. Scripts run once allowed; their risks are read from
// their syntax tree, and one frame of a script can be recorded to be read step by step.

#include "ui/app.h"
#include "ui/presentation_player.h"
#include "ui/channel_manager.h"
#include "script/pyscript.h"
#include "imgui_internal.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/sha256.h"
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace ui
{
	// Height in pixels of the text of a live script: under the first one only its panel is drawn, under the second one its
	// controls are drawn but do not take the mouse
	static constexpr float min_script_px = 0.4f, min_usable_px = 7.0f;

	void App::script_windows()
	{
		_script_hover = false;
		_live_controls.clear();
		media::sound::update();
		if (_player->transition().kind == model::Transition::Fly && !_export && _page_frame != ImGui::GetFrameCount())	// the views of a fade or a page are pictures
			live_windows(_camera, _slide, _widget, !_editing, false);
	}

	void App::live_windows(const view::Camera& camera, int slide, int widget, bool talk, bool page)
	{
		pyscript::set_muted(!talk || page);
		const bool keyboard = talk && !page && !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
		ImFont* font = _window.font("text");
		const ImGuiStyle& style = ImGui::GetStyle();
		const float base = ImGui::GetFontSize();
		const ImVec2 vp = camera.viewport_pos(), vs = camera.viewport_size();
		// another widget highlighted: the controls fade with the rest
		const model::Highlight* highlight = talk && slide >= 0 && slide < (int)_presentation.slides.size() && widget >= 0
			&& widget < (int)_presentation.slides[slide].widgets.size() ? &_presentation.highlight_of(*_presentation.slides[slide].widgets[widget]) : nullptr;
		const float veil = highlight ? std::clamp(std::max(highlight->dim * 0.8f, highlight->blur * 0.85f), 0.0f, 1.0f) : 0.0f;	// they cannot be blurred

		for (int i = 0; i < (int)_presentation.slides.size() && i < (int)_layout.centers.size(); i++)
		{
			if (_presentation.slides[i].hidden)
				continue;
			const view::Camera cam = _layout.seen_from(i, camera);
			const float camera_degrees = cam.angle() * 180.0f / 3.14159265f, scale = cam.scale();
			const auto& widgets = _presentation.slides[i].widgets;
			for (int k = 0; k < (int)widgets.size(); k++)
			{
				const bool is_form = widgets[k]->type() == model::WidgetType::Form, is_control = widgets[k]->type() == model::WidgetType::Control;
				if ((widgets[k]->type() != model::WidgetType::Script && !is_form && !is_control) || widgets[k]->hidden || widgets[k]->unbuilt)
					continue;
				const model::Widget& w = *widgets[k];
				// a control has no text of its own: the size of a text of a panel decides when it is too small to be used
				const float text_size = is_control ? 30.0f : is_form ? static_cast<const model::FormWidget&>(w).size : static_cast<const model::ScriptWidget&>(w).size;
				// upright on screen: the controls of ImGui cannot turn
				const float net = std::remainder(w.angle + camera_degrees, 360.0f);
				if (std::fabs(net) > 0.5f)
					continue;
				// slide that appears: its controls grow with it
				const float shown = i < (int)_layout.shown.size() ? _layout.shown[i] : 1.0f;
				const float grown = scale * shown * _renderer.highlight_zoom(_presentation, i, k);
				const float px = text_size * grown;
				const ImVec2 size(w.frame.w * grown, w.frame.h * grown);
				if (px < min_script_px || size.y < px * 1.5f)
					continue;
				ImVec2 c = cam.to_screen(_layout.widget_center(i, w.frame));
				const ImVec2 sc = cam.to_screen(_layout.centers[i]);
				c = ImVec2(sc.x + (c.x - sc.x) * shown, sc.y + (c.y - sc.y) * shown);
				const ImVec2 lo(c.x - size.x * 0.5f, c.y - size.y * 0.5f), hi(lo.x + size.x, lo.y + size.y);
				if (hi.x < vp.x || hi.y < vp.y || lo.x > vp.x + vs.x || lo.y > vp.y + vs.y)
					continue;

				const float f = px / base;
				char id[48];
				std::snprintf(id, sizeof(id), "##script%p", (const void*)&w);
				ImGui::SetNextWindowPos(lo);
				ImGui::SetNextWindowSize(size);
				ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, is_control ? ImVec2(0.0f, 0.0f) : ImVec2(px * 0.5f, px * 0.4f));
				ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
				ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
				ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground
					| ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav
					| ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar;
				// creation mode: the widget is moved, not used; too small to be used: a click frames the slide
				if (!talk || page || px < min_usable_px)
					flags |= ImGuiWindowFlags_NoInputs;
				const bool open = ImGui::Begin(id, nullptr, flags);
				ImGui::PopStyleVar(3);
				if (open)
				{
					_live_controls.push_back({ i, k, ImGui::GetCurrentWindow() });
					ImGui::BringWindowToDisplayBack(ImGui::GetCurrentWindow());	// under the panels of the interface
					ImGui::PushClipRect(vp, ImVec2(vp.x + vs.x, vp.y + vs.y), true);
					ImGui::PushFont(font, px);
					ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x * f, style.FramePadding.y * f));
					ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x * f, style.ItemSpacing.y * f));
					ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(style.ItemInnerSpacing.x * f, style.ItemInnerSpacing.y * f));
					ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, style.FrameRounding * f);
					ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, style.GrabMinSize * f);
					ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, style.GrabRounding * f);
					const bool faded = highlight && !(slide == i && widget == k);
					const bool seen = w.visible && _presentation.slides[i].visible;
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, (faded ? 1.0f - veil : 1.0f) * (seen || talk ? 1.0f : 0.3f) * shown);
					pyscript::set_active(keyboard && slide == i && !_overview_shown);
					if (talk && !page && slide == i && !_overview_shown)
						media::sound::keep(&w);
					std::string error;
					char name[48];
					std::snprintf(name, sizeof(name), "slide %d, element %d", i + 1, k + 1);
					if (is_control)
						use_control(static_cast<const model::ControlWidget&>(w), lo, hi, talk && !page);
					else if (is_form)
						draw_form(static_cast<const model::FormWidget&>(w));
					else if (!_scripts_allowed)
					{
						if (!page)
						ImGui::TextWrapped("%s", TR("SCRIPT_LOCKED"));
						if (talk && !page && ImGui::Button(TR("BTN_REVIEW_SCRIPTS")))
							_open_scripts_dialog = true;
					}
					else if (!pyscript::draw(&w, name, static_cast<const model::ScriptWidget&>(w).code, error))
					{
						ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 110, 100, 255));
						ImGui::PushFont(_window.font("mono"), px * 0.6f);
						ImGui::TextWrapped("%s", error.c_str());
						ImGui::PopFont();
						ImGui::PopStyleColor();
					}
					if (talk && !page && ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
					{
						// a press that comes at once on a control (touch screen) was taken by the view first
						_scripts_used = true, _used_in_creation |= _editing;
						_pressed = _dragged = false;
					}
					ImGui::PopStyleVar(7);
					ImGui::PopFont();
					ImGui::PopClipRect();
					// over the window but not over a control: the view takes the mouse (zoom, click)
					if (!page && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && !ImGui::IsAnyItemActive())
						_script_hover = true;
				}
				ImGuiWindow* window = ImGui::GetCurrentWindow();
				ImGui::End();
				if (page)
					window->Hidden = true;						// drawn, but left out of the screen
			}
		}
	}

	void App::keep_script_data(bool now)
	{
		if (_player->playback().playing)
			return;											// the forms are filled by the recording
		// not while the examples only fill their first values
		if (pyscript::data_changed(_presentation.script_data, now))
			(_used_in_creation ? _modified : _talk_changed) |= _scripts_used;
	}

	void App::mark_used()
	{
		(_editing ? _modified : _talk_changed) = true;
	}

	std::string App::talk_key() const
	{
		std::error_code ec;
		const std::u8string path = std::filesystem::weakly_canonical(std::filesystem::u8path(document()), ec).generic_u8string();
		return ec ? document() : std::string(path.begin(), path.end());
	}

	void App::keep_talk_state()
	{
		keep_script_data(true);
		if (!_talk_changed || document().empty())
			return;
		TalkState state{ _presentation.script_data, {} };
		for (const auto& slide : _presentation.slides)
			for (const auto& w : slide.widgets)
				if (w->type() == model::WidgetType::Poll)
					state.votes[static_cast<const model::PollWidget&>(*w).id] = static_cast<const model::PollWidget&>(*w).counts;
		_talk_states[talk_key()] = std::move(state);
	}

	void App::restore_talk_state()
	{
		const auto found = _talk_states.find(talk_key());
		if (found == _talk_states.end())
			return;
		_presentation.script_data = found->second.data;
		for (auto& slide : _presentation.slides)
			for (auto& w : slide.widgets)
				if (w->type() == model::WidgetType::Poll)
					if (const auto votes = found->second.votes.find(static_cast<model::PollWidget&>(*w).id); votes != found->second.votes.end())
						static_cast<model::PollWidget&>(*w).counts = votes->second;
		_talk_changed = true;
	}

	void App::leave_talk_state()
	{
		if (_talk_changed && !_modified)
			add_version("auto");
	}

	void App::update_fields()
	{
		// ten times a second: the values are read again as a whole
		const double now = ImGui::GetTime();
		if (_channels->refresh_due(now))
		{
			bool used = false;
			for (const auto& slide : _presentation.slides)
				for (const auto& w : slide.widgets)
				{
					used |= !w->visible_if.empty() || w->type() == model::WidgetType::Form || w->type() == model::WidgetType::Control
						|| w->type() == model::WidgetType::Instrument;
					if (w->type() == model::WidgetType::Qr)
						used |= static_cast<const model::QrWidget&>(*w).text.find("{{") != std::string::npos;
					if (w->type() == model::WidgetType::Text)
						used |= static_cast<const model::TextWidget&>(*w).markdown.find("{{") != std::string::npos;
					else if (w->type() == model::WidgetType::Shape)
						used |= static_cast<const model::ShapeWidget&>(*w).text.find("{{") != std::string::npos;
				}
			if (used)
				refresh_fields();
		}
		update_hidden(!_editing);
	}

	void App::update_hidden(bool talk, int at_slide, int at_widget, bool animate)
	{
		const double now = opening_clock();
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
		{
			model::Slide& slide = _presentation.slides[i];
			slide.hidden = talk && !slide.visible && i != _slide;
			// the step that brings each widget: itself, or the next step after it; -1 = the arrival on the slide
			int trigger = -1;
			std::vector<int> brought(slide.widgets.size(), -1);
			for (int j = (int)slide.widgets.size() - 1; j >= 0; j--)
			{
				if (slide.widgets[j]->focusable && slide.widgets[j]->visible)
					trigger = j;
				brought[j] = trigger;
			}
			for (int j = 0; j < (int)slide.widgets.size(); j++)
			{
				model::Widget& w = *slide.widgets[j];
				w.hidden = talk && (!w.visible || (!w.visible_if.empty() && !_channels->fields().holds(w.visible_if)));
				// the slides before the current one are complete, the ones after it not started
				const bool unbuilt = talk && w.appear != model::Appear::None && at_slide >= 0 && (i > at_slide || (i == at_slide && at_widget < brought[j]));
				if (!unbuilt && w.unbuilt && animate)
					w.appear_start = now;
				else if (unbuilt || !animate || w.appear_start > now)		// later than now: left by another clock, or by a playback gone back
					w.appear_start = -1.0;
				w.unbuilt = unbuilt;
				w.appear_progress = w.appear_start < 0.0 ? 1.0f : (float)std::clamp((now - w.appear_start) / w.appear_duration, 0.0, 1.0);
				// a countdown or a stopwatch runs while the talk is on its slide; a rendered page leaves it as it is
				if (w.type() == model::WidgetType::Clock && animate)
				{
					auto& clock = static_cast<model::ClockWidget&>(w);
					if (talk && i == _slide && !w.unbuilt)
					{
						if (clock.started < 0.0)
							clock.started = now;
						clock.elapsed = (float)(now - clock.started);
					}
					else
						clock.started = -1.0, clock.elapsed = 0.0f;
				}
			}
		}
	}

	void App::script_requests()
	{
		keep_script_data(false);
		pyscript::Move move;
		if (!pyscript::take_move(move) || _editing)
			return;
		_channels->invalidate();									// the slide reached shows the last values
		switch (move.kind)
		{
		case pyscript::Move::Next: step(1); break;
		case pyscript::Move::Previous: step(-1); break;
		case pyscript::Move::Overview: overview(true); break;
		default:
			if (move.slide <= 0)
			{
				const auto& slides = _presentation.slides;
				const auto it = std::find_if(slides.begin(), slides.end(), [&](const model::Slide& s) { return s.title == move.title; });
				if (it == slides.end())
				{
					Logger::error("ui.goto: no slide \"" + move.title + "\"");
					return;
				}
				move.slide = (int)(it - slides.begin()) + 1;
			}
			go_to(move.slide - 1, move.element - 1);
		}
	}

	std::string App::scripts_hash() const
	{
		std::string all;
		for (const auto& slide : _presentation.slides)
			for (const auto& w : slide.widgets)
				if (w->type() == model::WidgetType::Script)
					all += static_cast<const model::ScriptWidget&>(*w).code, all += '\0';
		return sha256::hex(all);
	}

	// The scripts as they are now, allowed for good (the prefs are saved by the caller)
	void App::trust_scripts()
	{
		if (!_scripts_allowed || !_scripts_trusted || script_count() == 0)
			return;
		const std::string hash = scripts_hash();
		if (_prefs.trusts(hash))
			return;
		std::string title = _presentation.title;
		if (title.empty())
		{
			const std::u8string name = std::filesystem::u8path(document()).filename().u8string();
			title.assign(name.begin(), name.end());
		}
		_prefs.trust(hash, title);
		Logger::log("Scripts trusted: " + hash);
	}

	int App::script_count() const
	{
		int n = 0;
		for (const auto& slide : _presentation.slides)
			for (const auto& w : slide.widgets)
				n += w->type() == model::WidgetType::Script;
		return n;
	}

	const std::vector<pyscript::Finding>& App::script_findings(const std::string& code)
	{
		auto it = _findings.find(code);
		if (it != _findings.end())
			return it->second;
		if (_findings.size() > 64)
			_findings.clear();								// codes typed one key after another
		std::vector<pyscript::Finding> found;
		std::string error;
		if (!pyscript::analyze(code, found, error))
			found.push_back({ 0, 1, "unavailable", error });
		return _findings[code] = std::move(found);
	}

	// Red, orange, green, darker on the light windows of the light theme
	static ImVec4 risk_color(int level)
	{
		if (ImGui::GetStyleColorVec4(ImGuiCol_WindowBg).x > 0.5f)
			return level >= 2 ? ImVec4(0.70f, 0.12f, 0.10f, 1.0f) : level == 1 ? ImVec4(0.60f, 0.35f, 0.0f, 1.0f) : ImVec4(0.10f, 0.45f, 0.18f, 1.0f);
		return level >= 2 ? ImVec4(0.95f, 0.42f, 0.38f, 1.0f) : level == 1 ? ImVec4(1.0f, 0.75f, 0.3f, 1.0f) : ImVec4(0.45f, 0.8f, 0.5f, 1.0f);
	}

	static const char* risk_key(int level)
	{
		return level >= 2 ? "RISK_HIGH" : level == 1 ? "RISK_MEDIUM" : "RISK_NONE";
	}

	// What the analysis of a script has found, one line each, coloured by risk
	void App::findings_list(const std::vector<pyscript::Finding>& findings)
	{
		if (findings.empty())
		{
			ImGui::TextColored(risk_color(0), "%s", TR("RISK_NOTHING"));
			return;
		}
		ImGui::PushTextWrapPos(0.0f);
		for (const pyscript::Finding& f : findings)
		{
			std::string key = "RISK_" + f.kind;
			std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::toupper(c); });
			const std::string text = i18n::fmt(TR(key.c_str()), f.detail.c_str());
			if (f.line > 0)
				ImGui::TextColored(risk_color(f.level), "%s %d : %s", TR("SCRIPT_LINE"), f.line, text.c_str());
			else
				ImGui::TextColored(risk_color(f.level), "%s", text.c_str());
		}
		ImGui::PopTextWrapPos();
	}

	// Every script of the presentation with its risks and its code, to allow them or keep them disabled
	void App::scripts_dialog()
	{
		if (_open_scripts_dialog)
		{
			_open_scripts_dialog = false;
			ImGui::OpenPopup("###scripts");
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(ImGui::GetFontSize() * 40.0f, vp->WorkSize.x * 0.9f), std::min(ImGui::GetFontSize() * 30.0f, vp->WorkSize.y * 0.85f)), ImGuiCond_Appearing);
		const std::string title = std::string(TR("SCRIPTS_TITLE")) + "###scripts";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings))
		{
			_close_scripts_dialog = false;
			return;
		}
		// answered by a test script, or another presentation without scripts opened meanwhile
		if (_close_scripts_dialog || script_count() == 0)
		{
			_close_scripts_dialog = false;
			ImGui::CloseCurrentPopup();
		}
		const int count = script_count();
		ImGui::TextWrapped("%s", i18n::fmt(TR(_scripts_allowed ? "SCRIPTS_INTRO_ALLOWED" : "SCRIPTS_INTRO"), std::to_string(count).c_str()).c_str());
		ImGui::PushStyleColor(ImGuiCol_Text, risk_color(1));
		ImGui::TextWrapped("%s", TR("SCRIPTS_WARNING"));
		ImGui::PopStyleColor();
		ImGui::Spacing();

		const float buttons = ImGui::GetFrameHeightWithSpacing() * (_scripts_allowed ? 1.0f : 2.0f) + ImGui::GetStyle().ItemSpacing.y;
		ImGui::BeginChild("##list", ImVec2(0.0f, -buttons), ImGuiChildFlags_Borders);
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
		{
			const auto& widgets = _presentation.slides[i].widgets;
			for (int k = 0; k < (int)widgets.size(); k++)
			{
				if (widgets[k]->type() != model::WidgetType::Script)
					continue;
				const auto& sc = static_cast<const model::ScriptWidget&>(*widgets[k]);
				const std::vector<pyscript::Finding>& found = script_findings(sc.code);
				const int level = std::max(pyscript::risk(found), 0);
				ImGui::PushID(widgets[k].get());
				ImGui::PushStyleColor(ImGuiCol_Text, risk_color(level));
				const std::string head = i18n::fmt(TR("SCRIPTS_ITEM"), std::to_string(i + 1).c_str(), std::to_string(k + 1).c_str(), TR(risk_key(level)));
				const bool open = ImGui::TreeNodeEx("##item", level > 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0, "%s", head.c_str());
				ImGui::PopStyleColor();
				if (open)
				{
					findings_list(found);
					if (ImGui::TreeNode(TR("SCRIPTS_CODE")))
					{
						ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
						std::istringstream lines(sc.code);
						std::string line;
						for (int n = 1; std::getline(lines, line); n++)
							ImGui::Text("%3d  %s", n, line.c_str());
						ImGui::PopFont();
						ImGui::TreePop();
					}
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
		}
		ImGui::EndChild();

		if (!_scripts_allowed)
		{
			ImGui::Checkbox(TR("SCRIPTS_TRUST"), &_trust_scripts_choice);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("SCRIPTS_TRUST_TIP"));
			if (ImGui::Button(TR("BTN_ALLOW_SCRIPTS")))
			{
				_scripts_allowed = true;
				for (const std::string& code : script_codes())
					_unreviewed.erase(code);
				Logger::warning("Scripts allowed for " + document());
				if (_trust_scripts_choice)
				{
					_scripts_trusted = true;
					trust_scripts();
					save_preferences();
				}
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button(TR("BTN_KEEP_DISABLED")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
				ImGui::CloseCurrentPopup();
		}
		else
		{
			if (ImGui::Button(TR("BTN_DISABLE_SCRIPTS")))
			{
				_scripts_allowed = false;
				pyscript::forget_all();
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button(TR("BTN_CLOSE")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
				ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	void App::script_test(model::ScriptWidget& script, bool with_code)
	{
		const void* key = &script;
		findings_list(script_findings(script.code));
		if (!_scripts_allowed)
		{
			ImGui::TextDisabled("%s", TR("SCRIPT_LOCKED"));
			if (ImGui::Button(TR("BTN_REVIEW_SCRIPTS")))
				_open_scripts_dialog = true;
			return;
		}
		const bool paused = pyscript::paused(key);
		if (ImGui::Button(TR(paused ? "BTN_SCRIPT_RESUME" : "BTN_SCRIPT_PAUSE")))
			pyscript::set_paused(key, !paused);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_SCRIPT_PAUSE_TIP"));
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_SCRIPT_RECORD")))
		{
			pyscript::record(key);
			_step_key = key;
			_step = 0;
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_SCRIPT_RECORD_TIP"));
		if (pyscript::recording(key))
			ImGui::TextDisabled("%s", TR("SCRIPT_RECORDING"));

		const std::vector<pyscript::Step>* steps = _step_key == key ? pyscript::steps(key) : nullptr;
		if (!steps)
			return;
		const int n = (int)steps->size();
		_step = std::clamp(_step, 0, n - 1);
		if (ImGui::ArrowButton("##previous", ImGuiDir_Left) && _step > 0)
			_step--;
		ImGui::SameLine();
		if (ImGui::ArrowButton("##next", ImGuiDir_Right) && _step < n - 1)
			_step++;
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		int shown = _step + 1;
		const std::string format = "%d / " + std::to_string(n);
		if (ImGui::SliderInt("##step", &shown, 1, n, format.c_str()))
			_step = shown - 1;
		const pyscript::Step& step = (*steps)[_step];
		ImGui::Text("%s", i18n::fmt(TR("SCRIPT_STEP"), std::to_string(step.line).c_str(), step.function.c_str()).c_str());

		// the line run, between its neighbours
		ImGui::PushFont(_window.font("mono"), ImGui::GetFontSize());
		std::istringstream lines(with_code ? script.code : std::string());
		std::string line;
		for (int l = 1; std::getline(lines, line); l++)
		{
			if (l < step.line - 2 || l > step.line + 2)
				continue;
			if (l == step.line)
				ImGui::TextColored(risk_color(1), "> %3d  %s", l, line.c_str());
			else
				ImGui::TextDisabled("  %3d  %s", l, line.c_str());
		}
		ImGui::PopFont();

		// the values at that moment: the locals of the function, then the globals of the script
		if (ImGui::BeginTable("##values", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp))
		{
			ImGui::TableSetupColumn(TR("SCRIPT_NAME"), ImGuiTableColumnFlags_WidthStretch, 0.35f);
			ImGui::TableSetupColumn(TR("SCRIPT_VALUE"), ImGuiTableColumnFlags_WidthStretch, 0.65f);
			ImGui::TableHeadersRow();
			auto rows = [](const std::vector<std::pair<std::string, std::string>>& values, bool global) {
				for (const auto& v : values)
				{
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					if (global)
						ImGui::TextDisabled("%s", v.first.c_str());
					else
						ImGui::TextUnformatted(v.first.c_str());
					ImGui::TableNextColumn();
					ImGui::TextWrapped("%s", v.second.c_str());
				}
			};
			rows(step.locals, false);
			rows(step.globals, true);
			ImGui::EndTable();
		}
	}
}
