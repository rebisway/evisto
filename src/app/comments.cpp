// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/comments.h"
#include "model/presentation.h"
#include "view/camera.h"
#include "view/layout.h"
#include "settings/preferences.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "app/fields.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <utility>

namespace w = imgui_widgets;

namespace ui
{
	static constexpr float pin_radius = 13.0f;		// pixels
	static const ImU32 pin_color = IM_COL32(255, 200, 74, 255), pin_done_color = IM_COL32(120, 128, 140, 220);

	static std::string now_text()
	{
		const std::time_t now = std::time(nullptr);
		std::tm local{};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif
		char text[32];
		std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", &local);
		return text;
	}

	Comments::Comments(model::Presentation& presentation, const view::Layout& layout, const view::Camera& camera, Preferences& prefs, Actions actions)
		: _presentation(presentation), _layout(layout), _camera(camera), _prefs(prefs), _actions(std::move(actions))
	{
	}

	bool Comments::shown(bool active) const
	{
		return active && _prefs.show_comments;
	}

	ImVec2 Comments::screen(int slide, const model::Comment& c) const
	{
		const ImVec2 o = _layout.slide_min(slide);
		return _layout.seen_from(slide, _camera).to_screen(ImVec2(o.x + c.x, o.y + c.y));
	}

	// The point of the slide under the screen position, in slide units, kept inside the slide
	ImVec2 Comments::point(int slide, const ImVec2& screen) const
	{
		const ImVec2 upright = _layout.to_slide(slide, _camera.to_world(screen));
		const ImVec2 o = _layout.slide_min(slide);
		const ImVec2 d = _layout.size(slide);
		return ImVec2(std::clamp(upright.x - o.x, 0.0f, d.x), std::clamp(upright.y - o.y, 0.0f, d.y));
	}

	void Comments::add(int slide)
	{
		if (slide < 0 || slide >= (int)_presentation.slides.size() || slide >= (int)_layout.centers.size())
			return;
		_prefs.show_comments = true;
		model::Comment c;
		// in the middle of what is seen of the slide, a little apart from the ones already there
		const ImVec2 mid(_camera.viewport_pos().x + _camera.viewport_size().x * 0.5f, _camera.viewport_pos().y + _camera.viewport_size().y * 0.5f);
		const ImVec2 at = point(slide, mid);
		const int n = (int)_presentation.slides[slide].comments.size();
		c.x = at.x + (n % 4) * 40.0f, c.y = at.y + (n % 4) * 40.0f;
		_presentation.slides[slide].comments.push_back(c);
		_open_slide = slide, _open = n;
		_draft.clear();
		_placed = false;
	}

	bool Comments::reply(const model::Comment::Message& message)
	{
		if (_open_slide < 0)
			return false;
		_presentation.slides[_open_slide].comments[_open].messages.push_back(message);
		return true;
	}

	void Comments::draw(ImDrawList* dl, bool active) const
	{
		if (!shown(active))
			return;
		for (int i = 0; i < (int)_presentation.slides.size() && i < (int)_layout.centers.size(); i++)
		{
			const auto& list = _presentation.slides[i].comments;
			for (int k = 0; k < (int)list.size(); k++)
			{
				if (list[k].done && !_prefs.show_done_comments && !(i == _open_slide && k == _open))
					continue;
				const ImVec2 p = screen(i, list[k]);
				const bool open = i == _open_slide && k == _open;
				// a speech bubble: a disc with a tail at its lower left, pointing at the place
				dl->AddTriangleFilled(ImVec2(p.x - pin_radius * 0.9f, p.y + pin_radius * 1.3f), ImVec2(p.x - pin_radius * 0.6f, p.y),
					ImVec2(p.x, p.y + pin_radius * 0.6f), list[k].done ? pin_done_color : pin_color);
				dl->AddCircleFilled(ImVec2(p.x, p.y - pin_radius * 0.2f), pin_radius, list[k].done ? pin_done_color : pin_color);
				if (open)
					dl->AddCircle(ImVec2(p.x, p.y - pin_radius * 0.2f), pin_radius + 3.0f, IM_COL32(255, 255, 255, 230), 0, 2.0f);
				const std::string count = std::to_string(std::max<size_t>(1, list[k].messages.size()));
				const ImVec2 size = ImGui::CalcTextSize(count.c_str());
				dl->AddText(ImVec2(p.x - size.x * 0.5f, p.y - pin_radius * 0.2f - size.y * 0.5f), IM_COL32(35, 38, 46, 255), count.c_str());
			}
		}
	}

	// A press on a pin opens its comment, a drag moves it
	bool Comments::input(bool active)
	{
		if (!shown(active))
			return false;
		const ImGuiIO& io = ImGui::GetIO();
		if (_drag)
		{
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_drag = false;
				return true;
			}
			if (_open_slide >= 0 && _open_slide < (int)_presentation.slides.size() && _open >= 0
				&& _open < (int)_presentation.slides[_open_slide].comments.size() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			{
				model::Comment& c = _presentation.slides[_open_slide].comments[_open];
				const ImVec2 at = point(_open_slide, io.MousePos);
				if (at.x != c.x || at.y != c.y)
					c.x = at.x, c.y = at.y, _actions.touch();
			}
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
			return true;
		}
		if (io.WantCaptureMouse)
			return false;
		// the last pin drawn is on top
		for (int i = std::min((int)_presentation.slides.size(), (int)_layout.centers.size()) - 1; i >= 0; i--)
		{
			const auto& list = _presentation.slides[i].comments;
			for (int k = (int)list.size() - 1; k >= 0; k--)
			{
				if (list[k].done && !_prefs.show_done_comments && !(i == _open_slide && k == _open))
					continue;
				const ImVec2 p = screen(i, list[k]);
				if (std::hypot(io.MousePos.x - p.x, io.MousePos.y - p.y + pin_radius * 0.2f) > pin_radius + 2.0f)
					continue;
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				{
					open(i, k);
					_drag = true;
				}
				return true;
			}
		}
		return false;
	}

	void Comments::open(int slide, int k)
	{
		// the comment closed may be an empty one before it on the same slide, which goes away
		const int before_slide = _open_slide, before = _open;
		const size_t had = before_slide >= 0 && before_slide < (int)_presentation.slides.size() ? _presentation.slides[before_slide].comments.size() : 0;
		close();
		if (before_slide == slide && before < k && before_slide >= 0 && _presentation.slides[slide].comments.size() < had)
			k--;
		_open_slide = slide, _open = k;
		_draft.clear();
		_placed = false;
	}

	// A comment closed without any message was only begun: it goes away
	void Comments::close()
	{
		if (_open_slide >= 0 && _open_slide < (int)_presentation.slides.size())
		{
			auto& list = _presentation.slides[_open_slide].comments;
			if (_open >= 0 && _open < (int)list.size() && list[_open].messages.empty())
				list.erase(list.begin() + _open);
		}
		_open_slide = _open = -1;
		_drag = false;
	}

	// The open comment: its messages, a reply, settled, delete
	void Comments::draw_open(bool active)
	{
		if (_open_slide < 0)
			return;
		if (!shown(active) || _open_slide >= (int)_presentation.slides.size() || _open < 0
			|| _open >= (int)_presentation.slides[_open_slide].comments.size() || _open_slide >= (int)_layout.centers.size())
		{
			close();
			return;
		}
		model::Comment& c = _presentation.slides[_open_slide].comments[_open];
		const float em = ImGui::GetFontSize();
		if (!_placed)
		{
			const ImVec2 p = screen(_open_slide, c);
			ImGui::SetNextWindowPos(ImVec2(p.x + pin_radius * 2.0f, p.y - pin_radius), ImGuiCond_Always);
			ImGui::SetNextWindowSize(ImVec2(em * 20.0f, 0.0f), ImGuiCond_Always);
			_placed = true;
		}
		bool open = true;
		const std::string title = i18n::fmt(TR("DLG_COMMENT"), _open_slide + 1) + "###comment";
		if (!ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::End();
			if (!open)
				close();
			return;
		}
		for (size_t m = 0; m < c.messages.size(); m++)
		{
			const model::Comment::Message& msg = c.messages[m];
			if (m > 0)
				ImGui::Separator();
			ImGui::TextUnformatted(msg.author.empty() ? TR("COMMENT_SOMEONE") : msg.author.c_str());
			ImGui::SameLine();
			ImGui::TextDisabled("%s", msg.date.c_str());
			ImGui::PushTextWrapPos(em * 19.0f);
			ImGui::TextUnformatted(msg.text.c_str());
			ImGui::PopTextWrapPos();
		}
		if (!c.messages.empty())
			ImGui::Spacing();
		if (_prefs.author.empty() || _editing_author)
		{
			ImGui::SetNextItemWidth(em * 19.0f);
			if (w::input("##author", _prefs.author, TR("COMMENT_YOUR_NAME")))
				_editing_author = true;
			if (ImGui::IsItemDeactivatedAfterEdit())
				_actions.save_preferences();
		}
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		multiline_field("##draft", _draft, ImVec2(em * 19.0f, em * 4.0f));
		const bool empty = _draft.find_first_not_of(" \t\r\n") == std::string::npos;
		ImGui::BeginDisabled(empty);
		if (ImGui::Button(TR(c.messages.empty() ? "BTN_COMMENT_SEND" : "BTN_COMMENT_REPLY")))
		{
			c.messages.push_back({ _prefs.author, now_text(), _draft });
			_draft.clear();
			_editing_author = false;
			_actions.save_preferences();
			_actions.touch();
		}
		ImGui::EndDisabled();
		if (!c.messages.empty())
		{
			ImGui::SameLine();
			if (ImGui::Checkbox(TR("COMMENT_DONE"), &c.done))
				_actions.touch();
			ImGui::SameLine();
			if (ImGui::Button(TR("BTN_DELETE")))
			{
				_presentation.slides[_open_slide].comments.erase(_presentation.slides[_open_slide].comments.begin() + _open);
				_open_slide = _open = -1;
				_actions.touch();
				open = false;
			}
		}
		ImGui::End();
		if (!open)
			close();
	}

	// All the comments of the presentation, slide by slide
	void Comments::draw_list(int slide, bool editing)
	{
		if (!show_list)
			return;
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 26.0f, em * 24.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("DLG_COMMENTS")) + "###comments").c_str(), &show_list))
		{
			ImGui::End();
			return;
		}
		if (ImGui::Checkbox(TR("COMMENTS_ON_SLIDES"), &_prefs.show_comments))
			_actions.save_preferences();
		ImGui::SameLine();
		if (ImGui::Checkbox(TR("COMMENTS_SHOW_DONE"), &_prefs.show_done_comments))
			_actions.save_preferences();
		ImGui::BeginDisabled(slide < 0 || !editing);
		if (ImGui::Button(TR("MENU_ADD_COMMENT")))
			add(slide);
		ImGui::EndDisabled();
		ImGui::Separator();
		int count = 0;
		ImGui::BeginChild("##list");
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
		{
			const auto& list = _presentation.slides[i].comments;
			for (int k = 0; k < (int)list.size(); k++)
			{
				const model::Comment& c = list[k];
				if (c.messages.empty() || (c.done && !_prefs.show_done_comments))
					continue;
				count++;
				ImGui::PushID(i * 1000 + k);
				const std::string& first = c.messages.front().text;
				std::string line = std::to_string(i + 1) + ". " + (c.messages.front().author.empty() ? TR("COMMENT_SOMEONE") : c.messages.front().author)
					+ " : " + first.substr(0, first.find('\n'));
				if (c.messages.size() > 1)
					line += "  (" + i18n::fmt(TR("COMMENT_REPLIES"), (int)c.messages.size() - 1) + ")";
				if (c.done)
					ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				if (ImGui::Selectable(line.c_str(), i == _open_slide && k == _open))
				{
					_prefs.show_comments = true;
					_actions.go_to(i);
					open(i, k);
				}
				if (c.done)
					ImGui::PopStyleColor();
				ImGui::PopID();
			}
		}
		if (!count)
			ImGui::TextDisabled("%s", TR("COMMENTS_NONE"));
		ImGui::EndChild();
		ImGui::End();
	}
}
