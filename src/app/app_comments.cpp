// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Review comments: notes pinned on the slides in creation mode, with their replies; never shown in a talk or an export

#include "app/app.h"
#include "common/i18n.h"
#include "imgui_widgets.h"
#include "app/fields.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace w = imgui_widgets;

namespace ui
{
	static constexpr float pin_radius = 13.0f;		// pixels
	static const ImU32 pin_color = IM_COL32(255, 200, 74, 255), pin_done_color = IM_COL32(120, 128, 140, 220);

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

	bool App::comments_shown() const
	{
		return _editing && !_presenting && _prefs.show_comments;
	}

	ImVec2 App::comment_screen(int slide, const model::Comment& c) const
	{
		const ImVec2 o = _layout.slide_min(slide);
		return slide_camera(slide).to_screen(ImVec2(o.x + c.x, o.y + c.y));
	}

	// The point of the slide under the screen position, in slide units, kept inside the slide
	ImVec2 App::comment_point(int slide, const ImVec2& screen) const
	{
		const ImVec2 upright = _layout.to_slide(slide, _camera.to_world(screen));
		const ImVec2 o = _layout.slide_min(slide);
		const float d = _layout.diameter;
		return ImVec2(std::clamp(upright.x - o.x, 0.0f, d), std::clamp(upright.y - o.y, 0.0f, d));
	}

	void App::add_comment()
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _slide >= (int)_layout.centers.size())
			return;
		_prefs.show_comments = true;
		model::Comment c;
		// in the middle of what is seen of the slide, a little apart from the ones already there
		const ImVec2 mid(_camera.viewport_pos().x + _camera.viewport_size().x * 0.5f, _camera.viewport_pos().y + _camera.viewport_size().y * 0.5f);
		const ImVec2 at = comment_point(_slide, mid);
		const int n = (int)_presentation.slides[_slide].comments.size();
		c.x = at.x + (n % 4) * 40.0f, c.y = at.y + (n % 4) * 40.0f;
		_presentation.slides[_slide].comments.push_back(c);
		_comment_slide = _slide, _comment = n;
		_comment_draft.clear();
		_comment_window_placed = false;
	}

	void App::draw_comments(ImDrawList* dl) const
	{
		if (!comments_shown())
			return;
		for (int i = 0; i < (int)_presentation.slides.size() && i < (int)_layout.centers.size(); i++)
		{
			const auto& list = _presentation.slides[i].comments;
			for (int k = 0; k < (int)list.size(); k++)
			{
				if (list[k].done && !_prefs.show_done_comments && !(i == _comment_slide && k == _comment))
					continue;
				const ImVec2 p = comment_screen(i, list[k]);
				const bool open = i == _comment_slide && k == _comment;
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
	bool App::comments_input()
	{
		if (!comments_shown())
			return false;
		const ImGuiIO& io = ImGui::GetIO();
		if (_comment_drag)
		{
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				_comment_drag = false;
				return true;
			}
			if (_comment_slide >= 0 && _comment_slide < (int)_presentation.slides.size() && _comment >= 0
				&& _comment < (int)_presentation.slides[_comment_slide].comments.size() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			{
				model::Comment& c = _presentation.slides[_comment_slide].comments[_comment];
				const ImVec2 at = comment_point(_comment_slide, io.MousePos);
				if (at.x != c.x || at.y != c.y)
					c.x = at.x, c.y = at.y, touch();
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
				if (list[k].done && !_prefs.show_done_comments && !(i == _comment_slide && k == _comment))
					continue;
				const ImVec2 p = comment_screen(i, list[k]);
				if (std::hypot(io.MousePos.x - p.x, io.MousePos.y - p.y + pin_radius * 0.2f) > pin_radius + 2.0f)
					continue;
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				{
					open_comment(i, k);
					_comment_drag = true;
				}
				return true;
			}
		}
		return false;
	}

	void App::open_comment(int slide, int k)
	{
		// the comment closed may be an empty one before it on the same slide, which goes away
		const int before_slide = _comment_slide, before = _comment;
		const size_t had = before_slide >= 0 && before_slide < (int)_presentation.slides.size() ? _presentation.slides[before_slide].comments.size() : 0;
		close_comment();
		if (before_slide == slide && before < k && before_slide >= 0 && _presentation.slides[slide].comments.size() < had)
			k--;
		_comment_slide = slide, _comment = k;
		_comment_draft.clear();
		_comment_window_placed = false;
	}

	// A comment closed without any message was only begun: it goes away
	void App::close_comment()
	{
		if (_comment_slide >= 0 && _comment_slide < (int)_presentation.slides.size())
		{
			auto& list = _presentation.slides[_comment_slide].comments;
			if (_comment >= 0 && _comment < (int)list.size() && list[_comment].messages.empty())
				list.erase(list.begin() + _comment);
		}
		_comment_slide = _comment = -1;
		_comment_drag = false;
	}

	// The open comment: its messages, a reply, settled, delete
	void App::comment_window()
	{
		if (_comment_slide < 0)
			return;
		if (!comments_shown() || _comment_slide >= (int)_presentation.slides.size() || _comment < 0
			|| _comment >= (int)_presentation.slides[_comment_slide].comments.size() || _comment_slide >= (int)_layout.centers.size())
		{
			close_comment();
			return;
		}
		model::Comment& c = _presentation.slides[_comment_slide].comments[_comment];
		const float em = ImGui::GetFontSize();
		if (!_comment_window_placed)
		{
			const ImVec2 p = comment_screen(_comment_slide, c);
			ImGui::SetNextWindowPos(ImVec2(p.x + pin_radius * 2.0f, p.y - pin_radius), ImGuiCond_Always);
			ImGui::SetNextWindowSize(ImVec2(em * 20.0f, 0.0f), ImGuiCond_Always);
			_comment_window_placed = true;
		}
		bool open = true;
		const std::string title = i18n::fmt(TR("DLG_COMMENT"), _comment_slide + 1) + "###comment";
		if (!ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::End();
			if (!open)
				close_comment();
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
				save_preferences();
		}
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		multiline_field("##draft", _comment_draft, ImVec2(em * 19.0f, em * 4.0f));
		const bool empty = _comment_draft.find_first_not_of(" \t\r\n") == std::string::npos;
		ImGui::BeginDisabled(empty);
		if (ImGui::Button(TR(c.messages.empty() ? "BTN_COMMENT_SEND" : "BTN_COMMENT_REPLY")))
		{
			c.messages.push_back({ _prefs.author, now_text(), _comment_draft });
			_comment_draft.clear();
			_editing_author = false;
			save_preferences();
			touch();
		}
		ImGui::EndDisabled();
		if (!c.messages.empty())
		{
			ImGui::SameLine();
			if (ImGui::Checkbox(TR("COMMENT_DONE"), &c.done))
				touch();
			ImGui::SameLine();
			if (ImGui::Button(TR("BTN_DELETE")))
			{
				_presentation.slides[_comment_slide].comments.erase(_presentation.slides[_comment_slide].comments.begin() + _comment);
				_comment_slide = _comment = -1;
				touch();
				open = false;
			}
		}
		ImGui::End();
		if (!open)
			close_comment();
	}

	// All the comments of the presentation, slide by slide
	void App::comments_window()
	{
		if (!_show_comments_list)
			return;
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowSize(ImVec2(em * 26.0f, em * 24.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("DLG_COMMENTS")) + "###comments").c_str(), &_show_comments_list))
		{
			ImGui::End();
			return;
		}
		if (ImGui::Checkbox(TR("COMMENTS_ON_SLIDES"), &_prefs.show_comments))
			save_preferences();
		ImGui::SameLine();
		if (ImGui::Checkbox(TR("COMMENTS_SHOW_DONE"), &_prefs.show_done_comments))
			save_preferences();
		ImGui::BeginDisabled(_slide < 0 || !_editing);
		if (ImGui::Button(TR("MENU_ADD_COMMENT")))
			add_comment();
		ImGui::EndDisabled();
		ImGui::Separator();
		int shown = 0;
		ImGui::BeginChild("##list");
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
		{
			const auto& list = _presentation.slides[i].comments;
			for (int k = 0; k < (int)list.size(); k++)
			{
				const model::Comment& c = list[k];
				if (c.messages.empty() || (c.done && !_prefs.show_done_comments))
					continue;
				shown++;
				ImGui::PushID(i * 1000 + k);
				const std::string& first = c.messages.front().text;
				std::string line = std::to_string(i + 1) + ". " + (c.messages.front().author.empty() ? TR("COMMENT_SOMEONE") : c.messages.front().author)
					+ " : " + first.substr(0, first.find('\n'));
				if (c.messages.size() > 1)
					line += "  (" + i18n::fmt(TR("COMMENT_REPLIES"), (int)c.messages.size() - 1) + ")";
				if (c.done)
					ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				if (ImGui::Selectable(line.c_str(), i == _comment_slide && k == _comment))
				{
					if (!_editing)
						_editing = true;
					_prefs.show_comments = true;
					go_to(i, -1);
					open_comment(i, k);
				}
				if (c.done)
					ImGui::PopStyleColor();
				ImGui::PopID();
			}
		}
		if (!shown)
			ImGui::TextDisabled("%s", TR("COMMENTS_NONE"));
		ImGui::EndChild();
		ImGui::End();
	}
}
