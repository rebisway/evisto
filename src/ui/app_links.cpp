// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Links of the widgets: Alt+click opens a URL, opens a file or runs a command; tooltips of the widgets.
// A file or a command comes from the presentation, which may come from someone else: it is confirmed first, once per opening.

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <algorithm>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	const model::Widget* App::widget_under(const ImVec2& screen, int* slide_out, int* widget_out) const
	{
		const ImVec2 world = _camera.to_world(screen);
		const int slide = _layout.slide_at(world);
		if (slide < 0 || _layout.diameter * slide_camera(slide).scale() < (float)_prefs.slide_click_threshold)
			return nullptr;
		const int widget = _layout.widget_at(_presentation, slide, world);
		if (widget < 0)
			return nullptr;
		if (slide_out)
			*slide_out = slide;
		if (widget_out)
			*widget_out = widget;
		return _presentation.slides[slide].widgets[widget].get();
	}

	// Path of a target, looked for beside the presentation, then in its folder, and the number of its slide (0 = none)
	std::string App::linked_path(const std::string& target, int& slide) const
	{
		std::string name = target;
		slide = 0;
		const size_t mark = name.rfind('#');
		if (mark != std::string::npos && mark + 1 < name.size() && name.find_first_not_of("0123456789", mark + 1) == std::string::npos)
			slide = std::atoi(name.c_str() + mark + 1), name.resize(mark);
		if ((name.size() > 1 && (name[0] == '/' || name[0] == '\\' || name[1] == ':')) || document().empty())
			return name;
		const std::string beside = platform::combine(platform::parent_path(document()), name);
		const std::string inside = _presentation.path_of(name);
		return can_open(beside) || !can_open(inside) ? beside : inside;
	}

	void App::follow(const std::string& target)
	{
		if (_recording_now || _playing || _movie)
			return;											// a recording is the one of a single presentation
		// asked while the slides are drawn: the presentation is replaced at the start of the next frame
		_link_order = Pending::Follow, _link_target = target;
	}

	void App::follow_now(const std::string& target)
	{
		int slide;
		const std::string path = linked_path(target, slide);
		const Caller here{ document(), _slide, _widget };
		const bool editing = _editing;
		_following = true;
		const bool ok = open(path);
		_following = false;
		if (!ok)
			return;
		if (!here.path.empty())
			_callers.push_back(here);
		_editing = editing;
		_arrive_slide = std::min(slide, (int)_presentation.slides.size()) - 1, _arrive_widget = -1;
		_following_talk = true;
	}

	void App::come_back()
	{
		if (!_callers.empty() && !_recording_now && !_playing && !_movie)
			_link_order = Pending::Back;
	}

	void App::link_order()
	{
		const Pending order = _link_order;
		_link_order = Pending::None;
		if (order != Pending::None)
			request(order, order == Pending::Follow ? _link_target : std::string());
	}

	void App::come_back_now()
	{
		if (_callers.empty())
			return;
		const Caller back = _callers.back();
		const bool editing = _editing;
		_following = true;
		const bool ok = open(back.path);
		_following = false;
		if (!ok)
			return;
		_callers.pop_back();
		_editing = editing;
		_arrive_slide = std::min(back.slide, (int)_presentation.slides.size() - 1), _arrive_widget = back.widget;
	}

	// The name alone when the file is in the same folder: both can then be moved together
	std::string App::presentation_target(const std::string& file) const
	{
		const std::string folder = document().empty() ? std::string() : platform::parent_path(document());
		return !folder.empty() && platform::parent_path(file) == folder ? platform::file_name(file) : file;
	}

	void App::add_presentation_button()
	{
		const std::string file = ask_presentation();
		if (file.empty())
			return;
		const size_t count = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _presentation.slides[_slide].widgets.size() : 0;
		add_widget(model::WidgetType::Shape);
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].widgets.size() == count)
			return;
		auto& button = static_cast<model::ShapeWidget&>(*selected_widget());
		button.link = model::LinkKind::Presentation;
		button.target = presentation_target(file);
		button.text = platform::file_name(file);
		if (const size_t dot = button.text.rfind('.'); dot != std::string::npos && dot > 0)
			button.text.resize(dot);
		button.radius = button.frame.h * 0.2f;
		button.focusable = false;							// not a step: a click on it opens the other presentation
	}

	bool App::opens_row(std::string& target)
	{
		bool changed = false;
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("...").x - ImGui::GetStyle().FramePadding.x * 2.0f - ImGui::GetStyle().ItemSpacing.x);
		changed |= w::input("##opens", target, TR("LINK_PRESENTATION_HINT"));
		ImGui::SameLine();
		if (ImGui::Button("...##opens"))
		{
			const std::string file = ask_presentation();
			if (!file.empty())
			{
				target = presentation_target(file);
				changed = true;
			}
		}
		int slide;
		if (!target.empty() && !can_open(linked_path(target, slide)))
			ImGui::TextColored(ImVec4(0.95f, 0.5f, 0.4f, 1.0f), "%s", TR("LINK_PRESENTATION_MISSING"));
		return changed;
	}

	bool App::activate(int slide, int widget)
	{
		if (slide >= 0 && slide < (int)_presentation.slides.size() && widget < 0 && !_presentation.slides[slide].opens.empty())
		{
			follow(_presentation.slides[slide].opens);
			return true;
		}
		if (slide < 0 || slide >= (int)_presentation.slides.size() || widget < 0 || widget >= (int)_presentation.slides[slide].widgets.size())
			return false;
		const model::Widget& w = *_presentation.slides[slide].widgets[widget];
		if (w.link == model::LinkKind::None || w.target.empty())
			return false;
		if (w.link == model::LinkKind::Presentation)
		{
			follow(w.target);								// nothing to confirm: its scripts ask for their own review
			return true;
		}
		if (w.link != model::LinkKind::Url && !_links_trusted)
		{
			_confirm_slide = slide;
			_confirm_widget = widget;
			_open_confirm = true;
			return true;
		}
		run_link(w);
		return true;
	}

	// Follows a link once it has been confirmed
	void App::run_link(const model::Widget& w)
	{
		bool ok = false;
		switch (w.link)
		{
		case model::LinkKind::Url:
			ok = platform::open_with_system(w.target);
			break;
		case model::LinkKind::File:
		{
			const bool absolute = w.target.size() > 1 && (w.target[0] == '/' || w.target[0] == '\\' || w.target[1] == ':');
			ok = platform::open_with_system(absolute || _presentation.folder().empty() ? w.target : _presentation.path_of(w.target));
			break;
		}
		case model::LinkKind::Command:
			ok = platform::launch(w.target, _presentation.folder());
			break;
		default:
			return;
		}
		Logger::log(std::string("link ") + model::link_name(w.link) + ": " + w.target + (ok ? "" : " (failed)"));
		if (!ok)
			status(i18n::fmt(TR("MSG_LINK_FAILED"), w.target.c_str()), true);
	}

	void App::links_ui()
	{
		// tooltip of the widget under the mouse; with Alt held, a linked widget shows the hand
		const ImGuiIO& io = ImGui::GetIO();
		if (!io.WantCaptureMouse && _grab == 0 && !_pressed && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
		{
			const model::Widget* w = widget_under(io.MousePos, nullptr, nullptr);
			const int slide = io.KeyAlt ? _layout.slide_at(_camera.to_world(io.MousePos)) : -1;
			if (slide >= 0 && !_presentation.slides[slide].opens.empty() && (!w || w->link == model::LinkKind::None || w->target.empty()))
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				ImGui::SetTooltip("Alt+%s : %s", TR("LINK_CLICK"), _presentation.slides[slide].opens.c_str());
			}
			else if (w)
			{
				const bool linked = w->link != model::LinkKind::None && !w->target.empty();
				if (linked && (io.KeyAlt || (!_editing && w->link == model::LinkKind::Presentation)))
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				if (!w->tooltip.empty() || (linked && io.KeyAlt))
				{
					ImGui::BeginTooltip();
					if (!w->tooltip.empty())
						ImGui::TextUnformatted(w->tooltip.c_str());
					if (linked)
						ImGui::TextDisabled("Alt+%s : %s", TR("LINK_CLICK"), w->target.c_str());
					ImGui::EndTooltip();
				}
			}
		}

		// confirmation of a file or a command
		if (_open_confirm)
		{
			_open_confirm = false;
			ImGui::OpenPopup("###link_confirm");
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		const std::string title = std::string(TR("LINK_CONFIRM_TITLE")) + "###link_confirm";
		if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			return;
		const bool valid = _confirm_slide >= 0 && _confirm_slide < (int)_presentation.slides.size()
			&& _confirm_widget >= 0 && _confirm_widget < (int)_presentation.slides[_confirm_slide].widgets.size();
		if (!valid)
		{
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return;
		}
		const model::Widget& w = *_presentation.slides[_confirm_slide].widgets[_confirm_widget];
		ImGui::TextUnformatted(TR(w.link == model::LinkKind::Command ? "LINK_CONFIRM_COMMAND" : "LINK_CONFIRM_FILE"));
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "%s", w.target.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Checkbox(TR("LINK_TRUST"), &_trust_choice);
		ImGui::Spacing();
		if (ImGui::Button(TR("BTN_RUN")) || ImGui::IsKeyPressed(ImGuiKey_Enter))
		{
			_links_trusted = _trust_choice;
			run_link(w);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}
