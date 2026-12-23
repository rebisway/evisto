// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Live scripts of the slides: each script widget large enough and upright on screen gets an ImGui window over its
// panel, at the zoom of the camera, in which its Python code draws. Scripts run once allowed; their risks are read from
// their syntax tree, and one frame of a script can be recorded to be read step by step.

#include "ui/app.h"
#include "common/portable.h"
#include "ui/camera_controller.h"
#include "ui/recording_manager.h"
#include "ui/export_manager.h"
#include "ui/script_manager.h"
#include "ui/presentation_player.h"
#include "ui/channel_manager.h"
#include "script/pyscript.h"
#include "model/algorithm_expression.h"
#include "imgui_internal.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/sha256.h"
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace ui
{
	// Height in pixels of the text of a live script: under the first one only its panel is drawn, under the second one its
	// controls are drawn but do not take the mouse
	static constexpr float min_script_px = 0.4f, min_usable_px = 7.0f;

	void App::algorithm_controls(model::AlgorithmWidget& control, int slide, bool interactive)
	{
		using Node = model::AlgorithmWidget;
		using Kind = Node::Kind;
		if (slide < 0 || slide >= (int)_presentation.slides.size()) return;
		Node* entry = &control;
		if (control.kind == Kind::Controller)
		{
			entry = nullptr;
			for (auto& widget : _presentation.slides[slide].widgets)
				if (widget->type() == model::WidgetType::Algorithm)
				{
					auto& node = static_cast<Node&>(*widget);
					if (node.kind == Kind::Start && node.program == control.program && (control.next.empty() || node.name == control.next))
					{
						if (entry) { ImGui::TextWrapped("%s", TR("ALGO_BAD_LINK")); return; }
						entry = &node;
					}
				}
		}
		if (!entry) { ImGui::TextWrapped("%s", TR("ALGO_BAD_LINK")); return; }
		Node& start = *entry;
		std::map<std::string, Node*> nodes;
		bool duplicate = false;
		for (auto& widget : _presentation.slides[slide].widgets)
			if (widget->type() == model::WidgetType::Algorithm)
			{
				auto& node = static_cast<Node&>(*widget);
				if (node.program == start.program && node.kind != Kind::Controller)
					duplicate |= node.name.empty() || !nodes.emplace(node.name, &node).second;
			}
		ImGui::TextUnformatted(TR(control.kind_key(control.kind)));
		const char* speeds[] = { TR("ALGO_SPEED_STEP"), TR("ALGO_SPEED_SLOW"), TR("ALGO_SPEED_NORMAL"), TR("ALGO_SPEED_INSTANT") };
		ImGui::BeginDisabled(!interactive);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::Combo("##algorithm_speed", &control.speed, speeds, 4)) { start.running = false; touch(); }
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!interactive);
		bool reset = ImGui::Button(TR("ALGO_RESET"));
		ImGui::SameLine();
		bool step = ImGui::Button(TR("ALGO_STEP"));
		ImGui::SameLine();
		bool run = ImGui::Button(TR(start.running ? "ALGO_STOP" : "ALGO_RUN"));
		ImGui::EndDisabled();
		// Same actions requested by a test script
		if (interactive && _algorithm_target == &control)
		{
			reset |= _algorithm_request == "reset";
			step |= _algorithm_request == "step";
			run |= _algorithm_request == "run";
			_algorithm_target = nullptr;
		}
		if (interactive && (reset || ((step || run) && (!start.started || start.current.empty()))))
		{
			start.variables.clear(); start.lists.clear(); start.for_counters.clear(); start.returns.clear(); start.error.clear();
			start.waiting.clear(); start.breakpoint_pass.clear(); start.trace.clear(); start.trace_index = -1; start.current = start.name;
			start.started = true; start.running = false; start.next_step_time = 0.0;
		}
		if (interactive && run && !start.current.empty())
		{
			if (start.running) { start.running = false; start.started = false; start.current.clear(); }
			else start.running = control.speed != 0;
		}
		if (interactive && step) start.running = false;
		const int budget = step ? 1 : control.speed == 3 ? 256 : 1;
		for (int instruction = 0; interactive && instruction < budget && !start.current.empty() &&
			(step || (start.running && (control.speed == 3 || ImGui::GetTime() >= start.next_step_time))); ++instruction)
		{
			// Pace continuous execution so each highlighted instruction can be seen.
			start.next_step_time = ImGui::GetTime() + (control.speed == 1 ? 1.0 : 0.15);
			auto fail = [&](const std::string& error) { start.error = error; start.running = false; };
			model::AlgorithmExpression expression(start.variables,start.lists,[&](const std::string& name,double& out) { return _channels->number(name,out); });
			auto value = [&](const std::string& operand, double& result) {
				if (!operand.empty() && operand[0] == '$' && _channels->number(operand.substr(1),result)) return std::isfinite(result);
				if (auto it = start.variables.find(operand); it != start.variables.end()) { result = it->second; return true; }
				return expression.evaluate(operand,result);
			};
			auto current = nodes.find(start.current);
			if (duplicate || current == nodes.end()) fail(TR("ALGO_BAD_LINK"));
			else if (_channels->active(*current->second))
			{
				Node& node = *current->second;
				auto left_value = [&](double& out) { return node.left_channel.empty() ? value(node.left,out) : _channels->number(node.left_channel,out) && std::isfinite(out); };
				auto right_value = [&](double& out) { return node.right_channel.empty() ? value(node.right,out) : _channels->number(node.right_channel,out) && std::isfinite(out); };
				if (node.breakpoint && !step && start.breakpoint_pass != node.name)
				{
					start.breakpoint_pass = node.name; start.running = false; break;
				}
				start.error.clear();
				if (node.kind == Kind::End) { start.current.clear(); start.running = false; }
				else if (node.kind == Kind::Start || node.kind == Kind::Function) start.current = node.next;
				else if (node.kind == Kind::Call)
				{
					auto function = nodes.find(node.otherwise);
					if (function == nodes.end() || function->second->kind != Kind::Function || nodes.find(node.next) == nodes.end() || start.returns.size() >= 128)
						fail(TR("ALGO_BAD_LINK"));
					else
					{
						double argument = 0;
						const std::string& parameter = function->second->parameter;
						if (!parameter.empty() && !value(node.argument, argument)) fail(TR("ALGO_BAD_VALUE"));
						else
						{
							if (!parameter.empty()) start.variables[parameter] = argument;
							start.returns.push_back({node.next,node.result_variable});
							start.current = node.otherwise;
						}
					}
				}
				else if (node.kind == Kind::Return)
				{
					if (start.returns.empty()) fail(TR("ALGO_BAD_LINK"));
					else
					{
						const auto& frame = start.returns.back();
						double result = 0;
						if (!frame.result.empty() && !value(node.return_value,result)) fail(TR("ALGO_BAD_VALUE"));
						else
						{
							if (!frame.result.empty()) start.variables[frame.result] = result;
							start.current = frame.next;
							start.returns.pop_back();
						}
					}
				}
				else if (node.kind == Kind::LoopEnd || node.kind == Kind::Break || node.kind == Kind::Continue)
				{
					auto loop = nodes.find(node.next);
					if (loop == nodes.end() || !node.accepts_flow(0,loop->second->kind)) fail(TR("ALGO_BAD_LINK"));
					else if (node.kind == Kind::Break)
					{
						start.for_counters.erase(node.next);
						start.current = loop->second->kind == Kind::Repeat ? loop->second->next : loop->second->otherwise;
					}
					else start.current = node.next;
				}
				else if (node.kind == Kind::Delay)
				{
					double seconds = 0;
					if (!left_value(seconds) || seconds < 0) fail(TR("ALGO_BAD_VALUE"));
					else
					{
						if (start.waiting != node.name) { start.waiting = node.name; start.wait_until = ImGui::GetTime()+seconds; }
						if (ImGui::GetTime() < start.wait_until) break;
						start.waiting.clear(); start.current = node.next;
					}
				}
				else if (node.kind == Kind::For)
				{
					double first = 0, last = 0, increment = 0;
					if (node.variable.empty() || !left_value(first) || !right_value(last) || !value(node.increment,increment) || increment == 0) fail(TR("ALGO_BAD_VALUE"));
					else
					{
						auto previous = start.for_counters.find(node.name);
						const double current = previous == start.for_counters.end() ? first : previous->second + increment;
						if (!std::isfinite(current) || (previous != start.for_counters.end() && current == previous->second)) fail(TR("ALGO_BAD_VALUE"));
						else if (increment > 0 ? current <= last : current >= last)
						{
							start.for_counters[node.name] = current; start.variables[node.variable] = current; start.current = node.next;
						}
						else { start.for_counters.erase(node.name); start.current = node.otherwise; }
					}
				}
				else if (node.kind == Kind::List || node.kind == Kind::Append || node.kind == Kind::ListSet)
				{
					if (node.variable.empty()) fail(TR("ALGO_BAD_VALUE"));
					else if (node.kind == Kind::List) { start.lists[node.variable].clear(); start.current = node.next; }
					else
					{
						auto list = start.lists.find(node.variable); double a = 0, b = 0;
						if (list == start.lists.end() || !left_value(a)) fail(TR("ALGO_BAD_VALUE"));
						else if (node.kind == Kind::Append)
						{
							if (list->second.size() >= 65536) fail(TR("ALGO_BAD_VALUE"));
							else { list->second.push_back(a); start.current = node.next; }
						}
						else if (a < 0 || a != std::floor(a) || a >= list->second.size() || !right_value(b)) fail(TR("ALGO_BAD_VALUE"));
						else { list->second[(size_t)a] = b; start.current = node.next; }
					}
				}
				else
				{
					double a = 0, b = 0;
					const bool left_ok = left_value(a);
					const bool right_ok = right_value(b);
					if (!left_ok || ((node.kind != Kind::Assign || node.operation != 0) && !right_ok)) fail(TR("ALGO_BAD_VALUE"));
					else if (node.kind == Kind::Assign)
					{
						double result = a;
						switch (node.operation)
						{
						case 1: result = a + b; break;
						case 2: result = a - b; break;
						case 3: result = a * b; break;
						case 4: result = b == 0 ? NAN : a / b; break;
						case 5: result = b == 0 ? NAN : std::fmod(a, b); break;
						}
						if (!std::isfinite(result) || node.variable.empty()) fail(TR("ALGO_BAD_VALUE"));
						else { start.variables[node.variable] = result; if (!node.output.empty()) _channels->set_live(node.output, result); start.current = node.next; }
					}
					else
					{
						const bool comparisons[] = { a == b, a != b, a < b, a <= b, a > b, a >= b };
						if (node.kind == Kind::Wait && !comparisons[node.operation]) break;
						start.current = comparisons[node.operation] ? node.next : node.otherwise;
					}
				}
				if (node.kind != Kind::End && start.current.empty()) fail(TR("ALGO_BAD_LINK"));
				if (start.error.empty())
				{
					start.breakpoint_pass.clear();
					if (start.trace.size() >= 256) start.trace.erase(start.trace.begin());
					start.trace.push_back({node.name,start.variables}); start.trace_index = -1;
				}
			}
			else start.running = false;
		}
		if (interactive)
			for (const auto& entry : nodes) entry.second->highlighted = start.started && entry.first == start.current;
		if (!start.error.empty()) ImGui::TextWrapped("%s", start.error.c_str());
		else if (start.started) ImGui::TextUnformatted(start.current.empty() ? TR("ALGO_END") : start.current.c_str());
		// Inspect the recorded values independently of the live execution, as in the Python step inspector.
		if (!start.trace.empty() && ImGui::CollapsingHeader(TR("ALGO_TRACE")))
		{
			int index = start.trace_index < 0 ? (int)start.trace.size() : start.trace_index;
			if (ImGui::ArrowButton("##trace_previous",ImGuiDir_Left) && index > 0) --index;
			ImGui::SameLine();
			if (ImGui::ArrowButton("##trace_next",ImGuiDir_Right) && index < (int)start.trace.size()) ++index;
			ImGui::SameLine();
			if (ImGui::Button(TR("ALGO_LIVE"))) index = (int)start.trace.size();
			start.trace_index = index == (int)start.trace.size() ? -1 : index;
			if (start.trace_index >= 0) ImGui::Text("%d / %d - %s",index+1,(int)start.trace.size(),start.trace[index].node.c_str());
		}
		const auto& values = start.trace_index >= 0 && start.trace_index < (int)start.trace.size() ? start.trace[start.trace_index].values : start.variables;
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
		if (start.trace_index < 0 && !start.lists.empty() && ImGui::CollapsingHeader(TR("ALGO_LIST")))
			for (const auto& entry : start.lists)
			{
				ImGui::Text("%s [%zu]",entry.first.c_str(),entry.second.size());
				for (size_t i = 0; i < std::min<size_t>(entry.second.size(),32); ++i) ImGui::Text("  [%zu] %.8g",i,entry.second[i]);
			}
	}

	void App::script_windows()
	{
		_script_manager->script_hover = false;
		_live_controls.clear();
		media::sound::update();
		if (_player->transition().kind == model::Transition::Fly && !_export_manager->job && _page_frame != ImGui::GetFrameCount())	// the views of a fade or a page are pictures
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
						ImGui::TextWrapped("%s", TR("SCRIPT_LOCKED"));
						if (talk && !page && ImGui::Button(TR("BTN_REVIEW_SCRIPTS")))
							_script_manager->open_scripts_dialog = true;
					}
					else if (!pyscript::draw(&w, name, static_cast<const model::ScriptWidget&>(w).code, error))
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
			(_script_manager->used_in_creation ? _modified : _script_manager->talk_changed) |= _script_manager->scripts_used;
	}

	void App::mark_used()
	{
		(_editing ? _modified : _script_manager->talk_changed) = true;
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
			slide.hidden = talk && !slide.visible && i != _slide;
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
			for (int j = (int)slide.widgets.size() - 1; j >= 0; j--)
			{
				if (slide.widgets[j]->focusable && slide.widgets[j]->visible)
					trigger = j;
				brought[j] = trigger;
			}
			for (int j = 0; j < (int)slide.widgets.size(); j++)
			{
				model::Widget& w = *slide.widgets[j];
				w.hidden = talk && !w.visible;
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
			if (ImGui::Button(TR("BTN_DISABLE_SCRIPTS")))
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
			ImGui::TextDisabled("%s", TR("SCRIPT_LOCKED"));
			if (ImGui::Button(TR("BTN_REVIEW_SCRIPTS")))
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
		}
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("BTN_SCRIPT_RECORD_TIP"));
		if (pyscript::recording(key))
			ImGui::TextDisabled("%s", TR("SCRIPT_RECORDING"));

		const std::vector<pyscript::Step>* steps = _script_manager->step_key == key ? pyscript::steps(key) : nullptr;
		if (!steps)
			return;
		const int n = (int)steps->size();
		_script_manager->step = std::clamp(_script_manager->step, 0, n - 1);
		if (ImGui::ArrowButton("##previous", ImGuiDir_Left) && _script_manager->step > 0)
			_script_manager->step--;
		ImGui::SameLine();
		if (ImGui::ArrowButton("##next", ImGuiDir_Right) && _script_manager->step < n - 1)
			_script_manager->step++;
		ImGui::SameLine();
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
}
