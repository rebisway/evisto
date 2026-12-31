// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Live scripts of the slides: each script widget large enough and upright on screen gets an ImGui window over its
// panel, at the zoom of the camera, in which its Python code draws. Scripts run once allowed; their risks are read from
// their syntax tree, and one frame of a script can be recorded to be read step by step.

#include "model/widgets/generative.h"
#include "model/widgets/physics.h"
#include "app/app.h"
#include "devices/media/sound.h"
#include "model/recording.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "common/portable.h"
#include "app/camera_controller.h"
#include "app/recording_manager.h"
#include "app/export_manager.h"
#include "app/script_manager.h"
#include "app/presentation_player.h"
#include "app/runtime/channel_manager.h"
#include "script/pyscript.h"
#include "imgui_internal.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/sha256.h"
#include "app/runtime/core_simulation.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/project.h"
#include "model/widgets/form.h"
#include "model/widgets/clock.h"
#include "model/widgets/control.h"
#include <GLFW/glfw3.h>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <cctype>
#include <cfloat>

namespace ui
{
	// Height in pixels of the text of a live script: under the first one only its panel is drawn, under the second one its
	// controls are drawn but do not take the mouse
	static constexpr float min_script_px = 0.4f, min_usable_px = 7.0f;

	void App::algorithm_controls(model::AlgorithmWidget& control, int slide, bool interactive)
	{
		if (slide < 0 || slide >= (int)_presentation.slides.size()) return;
		ImGui::TextUnformatted(TR(control.kind_key(control.kind)));
		const char* speeds[] = { TR("ALGO_SPEED_STEP"), TR("ALGO_SPEED_SLOW"), TR("ALGO_SPEED_NORMAL"), TR("ALGO_SPEED_INSTANT") };
		ImGui::BeginDisabled(!interactive);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::Combo("##algorithm_speed", &control.speed, speeds, 4)) { _simulation->command(_presentation, slide, control, nullptr); touch(); }
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!interactive);
		const char* button = ImGui::Button(TR("ALGO_RESET")) ? "reset" : nullptr;
		ImGui::SameLine();
		if (ImGui::Button(TR("ALGO_STEP"))) button = "step";
		ImGui::SameLine();
		if (ImGui::Button(TR(control.running ? "ALGO_STOP" : "ALGO_RUN"))) button = "run";
		ImGui::EndDisabled();
		if (button) _simulation->command(_presentation, slide, control, button);
		const auto algorithm = _simulation->algorithm(_presentation, slide, control);
		if (!algorithm.found) { ImGui::TextWrapped("%s", TR("ALGO_BAD_LINK")); return; }
		control.running = algorithm.state == "running";
		if (!algorithm.error.empty()) ImGui::TextWrapped("%s", TR(algorithm.error.c_str()));
		else if (algorithm.state == "done") ImGui::TextUnformatted(TR("ALGO_END"));
		else if (!algorithm.node.empty()) ImGui::TextUnformatted(algorithm.node.c_str());
		// Inspect the recorded values independently of the live execution, as in the Python step inspector.
		const int recorded = (int)algorithm.history.size();
		if (recorded && ImGui::CollapsingHeader(TR("ALGO_TRACE")))
		{
			int index = control.trace_index < 0 ? recorded : std::min(control.trace_index, recorded);
			if (ImGui::ArrowButton("##trace_previous",ImGuiDir_Left) && index > 0) --index;
			ImGui::SameLine();
			if (ImGui::ArrowButton("##trace_next",ImGuiDir_Right) && index < recorded) ++index;
			ImGui::SameLine();
			if (ImGui::Button(TR("ALGO_LIVE"))) index = recorded;
			control.trace_index = index == recorded ? -1 : index;
			if (control.trace_index >= 0) ImGui::Text("%d / %d - %s", index + 1, recorded, algorithm.history[index].node.c_str());
		}
		const bool past = control.trace_index >= 0 && control.trace_index < recorded;
		const auto& values = past ? algorithm.history[control.trace_index].variables : algorithm.variables;
		if (ImGui::BeginTable("##values", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp))
		{
			ImGui::TableSetupColumn(TR("SCRIPT_NAME")); ImGui::TableSetupColumn(TR("SCRIPT_VALUE")); ImGui::TableHeadersRow();
			for (const auto& entry : values)
			{
				ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(entry.first.c_str());
				ImGui::TableNextColumn(); ImGui::Text("%.8g", entry.second);
			}
			ImGui::EndTable();
		}
		if (!past && !algorithm.lists.empty() && ImGui::CollapsingHeader(TR("ALGO_LIST")))
			for (const auto& [name, text] : algorithm.lists)
			{
				ImGui::Text("%s [%d]", name.c_str(), std::atoi(text.c_str()));
				size_t at = text.find(':') + 1;
				for (int i = 0; at < text.size(); ++i)
				{
					const size_t end = text.find(',', at);
					ImGui::Text("  [%d] %s", i, text.substr(at, end - at).c_str());
					at = end + 1;
				}
			}
	}

	void App::script_windows()
	{
		_script_manager->script_hover = false;
		_live_controls.clear();
		media::sound::update();
		if (_player->transition().kind == model::Transition::Fly && !_export_manager->job && _page_frame != ImGui::GetFrameCount())	// the views of a fade or a page are pictures
			live_windows(_camera, _slide, _app_slide ? -1 : _widget, !_editing, false);
		run_background_apps();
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
				bool is_algorithm = false;
				if (widgets[k]->type() == model::WidgetType::Algorithm)
				{
					using Kind = model::AlgorithmWidget::Kind;
					const auto& node = static_cast<const model::AlgorithmWidget&>(*widgets[k]);
					is_algorithm = node.kind == Kind::Controller;
					if (node.kind == Kind::Start)
						is_algorithm = std::none_of(widgets.begin(), widgets.end(), [&](const auto& other) {
							if (other->type() != model::WidgetType::Algorithm) return false;
							const auto& controller = static_cast<const model::AlgorithmWidget&>(*other);
							return controller.kind == Kind::Controller && controller.program == node.program && (controller.next.empty() || controller.next == node.name);
						});
				}
				const bool is_project = widgets[k]->type() == model::WidgetType::Gantt || widgets[k]->type() == model::WidgetType::Kanban;
				const bool is_form = widgets[k]->type() == model::WidgetType::Form, is_control = widgets[k]->type() == model::WidgetType::Control;
				if ((widgets[k]->type() != model::WidgetType::Script && !is_form && !is_control && !is_algorithm && !is_project) || widgets[k]->hidden || widgets[k]->unbuilt)
					continue;
				const model::Widget& w = *widgets[k];
				const bool active = _channels->active(w);
				// a control has no text of its own: the size of a text of a panel decides when it is too small to be used
				const float text_size = is_project ? 23.0f : is_algorithm ? 24.0f : is_control ? 30.0f : is_form ? static_cast<const model::FormWidget&>(w).size : static_cast<const model::ScriptWidget&>(w).size;
				// upright on screen: the controls of ImGui cannot turn
				const float net = std::remainder(w.angle + camera_degrees, 360.0f);
				if (std::fabs(net) > 0.5f)
					continue;
				// slide that appears: its controls grow with it
				const float shown = i < (int)_layout.shown.size() ? _layout.shown[i] : 1.0f;
				const float grown = scale * shown * _renderer->highlight_zoom(_presentation, i, k);
				float px = text_size * grown;
				ImVec2 size(w.frame.w * grown, w.frame.h * grown);
				// application with one widget: it takes the whole tab, at the size of the text of the interface
				const bool filling = k == app_filling_widget() && i == slide;
				if (filling)
					px = base, size = vs;
				if (px < min_script_px || size.y < px * 1.5f)
					continue;
				ImVec2 c = cam.to_screen(_layout.widget_center(i, w.frame));
				const ImVec2 sc = cam.to_screen(_layout.centers[i]);
				c = ImVec2(sc.x + (c.x - sc.x) * shown, sc.y + (c.y - sc.y) * shown);
				const ImVec2 lo = filling ? vp : ImVec2(c.x - size.x * 0.5f, c.y - size.y * 0.5f), hi(lo.x + size.x, lo.y + size.y);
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
				if (is_project) flags &= ~ImGuiWindowFlags_NoBackground;
				// creation mode: the widget is moved, not used; too small to be used: a click frames the slide
				const bool project_editing = is_project && _editing && _slide == i && _widget == k;
				if (!active || (!talk && !project_editing) || page || px < min_usable_px)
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
					pyscript::set_active(active && keyboard && slide == i && !_overview_shown);
					if (active && talk && !page && slide == i && !_overview_shown)
						media::sound::keep(&w);
					std::string error;
					char name[48];
					std::snprintf(name, sizeof(name), "slide %d, element %d", i + 1, k + 1);
					if (is_project)
						project_view(static_cast<model::ProjectWidget&>(*widgets[k]), active && !page && (talk || project_editing) && !w.locked && !_presentation.slides[i].locked);
					else if (is_algorithm)
						algorithm_controls(static_cast<model::AlgorithmWidget&>(*widgets[k]), i, active && talk && !page && i == slide);
					else if (is_control)
						use_control(static_cast<const model::ControlWidget&>(w), lo, hi, active && talk && !page);
					else if (is_form)
					{
						ImGui::BeginDisabled(!active);
						draw_form(static_cast<const model::FormWidget&>(w));
						ImGui::EndDisabled();
					}
					else if (!active)
						ImGui::TextDisabled("OFF");
					else if (!_script_manager->scripts_allowed)
					{
						if (!page)
						ImGui::TextWrapped("%s", TR(_script_manager->scripts_allowed.refused() ? "SCRIPT_FORBIDDEN" : "SCRIPT_LOCKED"));
						if (talk && !page && !_script_manager->scripts_allowed.refused() && ImGui::Button(TR("BTN_REVIEW_SCRIPTS")))
							_script_manager->open_scripts_dialog = true;
					}
					else if (json::Value kept = json::Value::object(); [&] {
						for (const auto& [property, value] : static_cast<const model::ScriptWidget&>(w).properties)
							kept.set(property, value);
						pyscript::set_properties(&w, json::dump(kept, false));
						return !pyscript::draw(&w, name, static_cast<const model::ScriptWidget&>(w).code, error);
					}())
					{
						ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(240, 110, 100, 255));
						ImGui::PushFont(_window.font("mono"), px * 0.6f);
						ImGui::TextWrapped("%s", error.c_str());
						ImGui::PopFont();
						ImGui::PopStyleColor();
					}
					if (!is_control && !is_form && _script_manager->scripts_allowed)
						_channels->sync();
					if ((talk || is_project) && !page && ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
					{
						// a press that comes at once on a control (touch screen) was taken by the view first
						_script_manager->scripts_used = true, _script_manager->used_in_creation |= _editing;
						_camera_controller->pressed = _camera_controller->dragged = false;
					}
					ImGui::PopStyleVar(7);
					ImGui::PopFont();
					ImGui::PopClipRect();
					// over the window but not over a control: the view takes the mouse (zoom, click)
					if (!page && ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && !ImGui::IsAnyItemActive())
						_script_manager->script_hover = true;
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
		if (_recording_manager->playback.playing)
			return;											// the forms are filled by the recording
		// not while the examples only fill their first values
		if (pyscript::data_changed(_presentation.script_data, now))
		{
			// in an application the data is to be saved, as a change is
			(_script_manager->used_in_creation || _app_slide ? _modified : _script_manager->talk_changed) |= _script_manager->scripts_used;
			_app_data |= _app_slide && _script_manager->scripts_used;
		}
	}

	void App::mark_used()
	{
		(_editing || _app_slide ? _modified : _script_manager->talk_changed) = true;
		_app_data |= _app_slide != 0;
	}

	std::string App::talk_key() const
	{
		std::error_code ec;
		const std::u8string path = std::filesystem::weakly_canonical(portable::utf8_path(document()), ec).generic_u8string();
		return ec ? document() : std::string(path.begin(), path.end());
	}

	void App::keep_talk_state()
	{
		keep_script_data(true);
		if (_script_manager->talk_changed && !document().empty())
			_script_manager->keep_talk_state(_presentation, talk_key());
	}

	void App::restore_talk_state() { _script_manager->restore_talk_state(_presentation, talk_key()); }

	void App::leave_talk_state()
	{
		if (_script_manager->talk_changed && !_modified)
			add_version("auto");
	}

	void App::update_fields()
	{
		model::Fields::language = i18n::shown_language();
		// ten times a second: the values are read again as a whole
		const double now = ImGui::GetTime();
		if (_channels->refresh_due(now))
		{
			bool used = _editing;
			for (const auto& slide : _presentation.slides)
				for (const auto& w : slide.widgets)
				{
					used |= (!w->visible_if.empty() && !model::Fields::constant(w->visible_if))
						|| (!w->enabled_if.empty() && !model::Fields::constant(w->enabled_if)) || w->type() == model::WidgetType::Form || w->type() == model::WidgetType::Control
						|| w->type() == model::WidgetType::Instrument || w->type() == model::WidgetType::Script;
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
	}

	void App::update_hidden(bool talk, int at_slide, int at_widget, bool animate)
	{
		const double now = opening_clock();
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
		{
			model::Slide& slide = _presentation.slides[i];
			const std::vector<std::string> routes = slide.route_names();
			const bool elsewhere = !_talk_route.empty() && std::find(routes.begin(), routes.end(), _talk_route) == routes.end();
			slide.hidden = talk && (!slide.visible || elsewhere) && i != _slide;
			for (auto& w : slide.widgets)
			{
				w->visible = _channels->fields().holds(w->visible_if);
				const bool active = _channels->active(*w);
				if (w->active && !active && w->type() == model::WidgetType::Script)
					media::sound::stop(w.get());
				w->active = active;
			}
			// the step that brings each widget: itself, or the next step after it; -1 = the arrival on the slide
			int trigger = -1;
			std::vector<int> brought(slide.widgets.size(), -1);
			// steps are compared by their place in the talk, not by their place in the list
			const std::vector<int> order = slide.step_order();
			for (int rank = (int)order.size() - 1; rank >= 0; rank--)
			{
				const int j = order[rank];
				if (slide.widgets[j]->focusable && slide.widgets[j]->visible)
					trigger = rank;
				brought[j] = trigger;
			}
			const int at_rank = i == at_slide ? slide.step_rank(at_widget) : -1;
			for (int j = 0; j < (int)slide.widgets.size(); j++)
			{
				model::Widget& w = *slide.widgets[j];
				w.hidden = (talk && !w.visible) || (!w.layer.empty() && _presentation.hidden_layers.count(w.layer));
				// the slides before the current one are complete, the ones after it not started
				const bool unbuilt = talk && w.appear != model::Appear::None && at_slide >= 0 && (i > at_slide || (i == at_slide && at_rank < brought[j]));
				if (!unbuilt && w.unbuilt && animate)
					w.appear_start = now + w.appear_delay;
				else if (unbuilt || !animate || w.appear_start > now + w.appear_delay + 0.001)		// later than now: left by another clock, or by a playback gone back
					w.appear_start = -1.0;
				w.unbuilt = unbuilt;
				w.appear_progress = w.appear_start < 0.0 ? 1.0f : (float)std::clamp((now - w.appear_start) / w.appear_duration, 0.0, 1.0);
				// a countdown or a stopwatch runs while the talk is on its slide; a rendered page leaves it as it is
				if (w.type() == model::WidgetType::Clock && animate)
				{
					auto& clock = static_cast<model::ClockWidget&>(w);
					if (talk && i == _slide && !w.unbuilt && w.active)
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
		script_printing();
		pyscript::Move move;
		if (!pyscript::take_move(move) || _editing)
			return;
		_channels->invalidate();									// the slide reached shows the last values
		switch (move.kind)
		{
		case pyscript::Move::Next: step(1); break;
		case pyscript::Move::Previous: step(-1); break;
		case pyscript::Move::Overview: overview(true); break;
		case pyscript::Move::Quit:
			if (_export_manager->movie || _recording_manager->playback.playing)
				break;												// asked by a script which is only shown again
			if (_presenting && !_began_on_opening && !move.always)
				stop_presenting();
			else
				glfwSetWindowShouldClose(_window.handle(), GLFW_TRUE);		// as the cross of the window: see frame()
			break;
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

	std::string App::scripts_hash() const { return _script_manager->scripts_hash(_presentation); }

	// The scripts as they are now, allowed for good (the prefs are saved by the caller)
	void App::trust_scripts() { _script_manager->trust_scripts(_presentation, _prefs, document()); }

	int App::script_count() const { return _script_manager->script_count(_presentation); }

	const std::vector<pyscript::Finding>& App::script_findings(const std::string& code) { return _script_manager->script_findings(code); }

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
		if (_script_manager->open_scripts_dialog)
		{
			_script_manager->open_scripts_dialog = false;
			ImGui::OpenPopup("###scripts");
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(std::min(ImGui::GetFontSize() * 40.0f, vp->WorkSize.x * 0.9f), std::min(ImGui::GetFontSize() * 30.0f, vp->WorkSize.y * 0.85f)), ImGuiCond_Appearing);
		const std::string title = std::string(TR("SCRIPTS_TITLE")) + "###scripts";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings))
		{
			_script_manager->close_scripts_dialog = false;
			return;
		}
		// answered by a test script, or another presentation without scripts opened meanwhile
		if (_script_manager->close_scripts_dialog || script_count() == 0)
		{
			_script_manager->close_scripts_dialog = false;
			ImGui::CloseCurrentPopup();
		}
		const int count = script_count();
		ImGui::TextWrapped("%s", i18n::fmt(TR(_script_manager->scripts_allowed ? "SCRIPTS_INTRO_ALLOWED" : "SCRIPTS_INTRO"), std::to_string(count).c_str()).c_str());
		ImGui::PushStyleColor(ImGuiCol_Text, risk_color(1));
		ImGui::TextWrapped("%s", TR("SCRIPTS_WARNING"));
		ImGui::PopStyleColor();
		ImGui::Spacing();

		const float buttons = ImGui::GetFrameHeightWithSpacing() * (_script_manager->scripts_allowed ? 1.0f : 2.0f) + ImGui::GetStyle().ItemSpacing.y;
		ImGui::BeginChild("##list", ImVec2(0.0f, -buttons), ImGuiChildFlags_Borders);
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
		{
			const auto& widgets = _presentation.slides[i].widgets;
			for (int k = 0; k < (int)widgets.size(); k++)
			{
				// a shader of the presentation: its source, without analysis
				const std::string* shader = nullptr;
				if (widgets[k]->type() == model::WidgetType::Physics)
					shader = &static_cast<const model::PhysicsWidget&>(*widgets[k]).code;
				else if (widgets[k]->type() == model::WidgetType::Generative)
				{
					const auto& g = static_cast<const model::GenerativeWidget&>(*widgets[k]);
					if (g.kind == model::GenerativeWidget::Kind::Shader || g.kind == model::GenerativeWidget::Kind::Solid)
						shader = &g.code;
				}
				if (shader && !shader->empty() && ImGui::TreeNode(widgets[k].get(), "%s %d, shader", TR("SCRIPTS_SLIDE_SHADER"), i + 1))
				{
					ImGui::TextUnformatted(shader->c_str());
					ImGui::TreePop();
				}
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

		if (!_script_manager->scripts_allowed)
		{
			ImGui::Checkbox(TR("SCRIPTS_TRUST"), &_script_manager->trust_scripts_choice);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("SCRIPTS_TRUST_TIP"));
			if (ImGui::Button(TR("BTN_ALLOW_SCRIPTS")))
			{
				_script_manager->scripts_allowed = true;
				for (const std::string& code : script_codes())
					_script_manager->unreviewed.erase(code);
				Logger::warning("Scripts allowed for " + document());
				if (_script_manager->trust_scripts_choice)
				{
					_script_manager->scripts_trusted = true;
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
			if (!_script_manager->scripts_allowed.always() && ImGui::Button(TR("BTN_DISABLE_SCRIPTS")))
			{
				_script_manager->scripts_allowed = false;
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
		if (!_script_manager->scripts_allowed)
		{
			const bool forbidden = _script_manager->scripts_allowed.refused();
			ImGui::TextDisabled("%s", TR(forbidden ? "SCRIPT_FORBIDDEN" : "SCRIPT_LOCKED"));
			if (!forbidden && ImGui::Button(TR("BTN_REVIEW_SCRIPTS")))
				_script_manager->open_scripts_dialog = true;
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
			_script_manager->step_key = key;
			_script_manager->step = 0;
			_script_manager->step_to_break = true;
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_SCRIPT_RECORD_TIP"));
		if (_simulation->step_time(script.code) >= 0.0)
		{
			if (ImGui::Button(TR("BTN_SCRIPT_RECORD_STEP")))
			{
				_simulation->record_step(script);
				_script_manager->step_key = key;
				_script_manager->step = 0;
				_script_manager->step_to_break = true;
			}
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", TR("BTN_SCRIPT_RECORD_STEP_TIP"));
		}
		if (pyscript::recording(key))
			ImGui::TextDisabled("%s", TR("SCRIPT_RECORDING"));

		const std::vector<pyscript::Step>* steps = _script_manager->step_key == key ? pyscript::steps(key) : nullptr;
		if (!steps)
			return;
		const int n = (int)steps->size();
		if (!n)
			return;
		// the next step, in a direction, which stops at a breakpoint; -1 when there is none
		const std::set<int>& stops = _script_manager->breakpoints[key];
		auto stop_from = [&](int at, int direction) {
			for (int i = at; i >= 0 && i < n; i += direction)
				if (stops.count((*steps)[i].line))
					return i;
			return -1;
		};
		if (_script_manager->step_to_break)
		{
			_script_manager->step_to_break = false;
			_script_manager->step = std::max(stop_from(0, 1), 0);
		}
		_script_manager->step = std::clamp(_script_manager->step, 0, n - 1);
		if (ImGui::ArrowButton("##previous", ImGuiDir_Left) && _script_manager->step > 0)
			_script_manager->step--;
		ImGui::SameLine();
		if (ImGui::ArrowButton("##next", ImGuiDir_Right) && _script_manager->step < n - 1)
			_script_manager->step++;
		ImGui::SameLine();
		if (!stops.empty())
		{
			for (const int direction : { -1, 1 })
			{
				const int stop = stop_from(_script_manager->step + direction, direction);
				ImGui::BeginDisabled(stop < 0);
				if (ImGui::Button(direction < 0 ? "|<##break" : ">|##break"))
					_script_manager->step = stop;
				ImGui::EndDisabled();
				if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
					ImGui::SetTooltip("%s", TR(direction < 0 ? "BTN_BREAK_PREVIOUS" : "BTN_BREAK_NEXT"));
				ImGui::SameLine();
			}
		}
		ImGui::SetNextItemWidth(-FLT_MIN);
		int shown = _script_manager->step + 1;
		const std::string format = "%d / " + std::to_string(n);
		if (ImGui::SliderInt("##step", &shown, 1, n, format.c_str()))
			_script_manager->step = shown - 1;
		const pyscript::Step& step = (*steps)[_script_manager->step];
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

	void App::script_printing()
	{
		pyscript::PrintRequest request;
		if (!pyscript::take_print(request))
			return;
		if (request.setup)
			exporter::PrintJob::setup();
		// a script which asks at every frame must not empty the paper tray: one document at a time, a few seconds apart
		if (!request.print || _export_manager->job || ImGui::GetTime() < _next_print)
			return;
		_next_print = ImGui::GetTime() + 5.0;
		const int count = (int)_presentation.slides.size();
		const int slide = request.slide < 0 ? _slide + 1 : request.slide;
		auto job = std::make_shared<ExportManager::Export>();
		job->printer = std::make_unique<exporter::PrintJob>();
		job->slides_only = true;
		job->width = 2400, job->height = 1350;
		for (int s = 0; s < count; s++)
			if (slide == 0 ? _presentation.slides[s].visible : s == slide - 1)
				job->steps.push_back({ s, request.element - 1 });
		if (request.element && !job->steps.empty())
		{
			const auto& widgets = _presentation.slides[job->steps.front().first].widgets;
			if (request.element > (int)widgets.size())
			{
				Logger::error("ui.print_widget: no element " + std::to_string(request.element));
				return;
			}
			// the sheet takes the shape of the widget
			const model::Rect& f = widgets[request.element - 1]->frame;
			job->alone = true, job->slides_only = false;
			job->height = std::clamp((int)(job->width * f.h / std::max(f.w, 1.0f)), 200, 4000);
		}
		if (job->steps.empty() || !job->printer->open(_presentation.title.empty() ? "Evisto" : i18n::local(_presentation.title)))
		{
			status(TR("MSG_PRINT_FAILED"), true);
			return;
		}
		_export_manager->job = std::move(job);
	}
}
