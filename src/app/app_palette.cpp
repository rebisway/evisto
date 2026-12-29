// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Command palette (Ctrl+K): one search for the actions, the slides, the widgets and the channels.

#include "app/app.h"
#include "app/preferences_editor.h"
#include "common/i18n.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <functional>
#include <cfloat>

namespace ui
{
	namespace
	{
		struct Entry
		{
			std::string label, detail;		// detail: its kind or its shortcut
			std::function<void()> run;
		};

		std::string lower(std::string text)
		{
			for (char& c : text)
				c = (char)std::tolower((unsigned char)c);
			return text;
		}

		// Every word of the query is found in the text, in any order
		bool matches(const std::string& text, const std::string& query)
		{
			const std::string in = lower(text), words = lower(query);
			for (size_t first = words.find_first_not_of(' '); first != std::string::npos; )
			{
				const size_t end = words.find(' ', first);
				if (in.find(words.substr(first, end - first)) == std::string::npos)
					return false;
				first = words.find_first_not_of(' ', end);
			}
			return true;
		}
	}

	void App::open_palette(const std::string& query)
	{
		_palette_query = query;
		_palette_index = 0;
		_palette_requested = true;
	}

	void App::command_palette()
	{
		if (std::exchange(_palette_requested, false))
			ImGui::OpenPopup("###palette");
		const ImGuiViewport* view = ImGui::GetMainViewport();
		const float font = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x * 0.5f, view->WorkPos.y + view->WorkSize.y * 0.12f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
		ImGui::SetNextWindowSize(ImVec2(std::min(font * 36.0f, view->WorkSize.x * 0.9f), 0.0f));
		if (!ImGui::BeginPopup("###palette"))
			return;

		std::vector<Entry> entries;
		auto action = [&](const char* key, const char* shortcut, std::function<void()> run) {
			entries.push_back({ TR(key), shortcut, std::move(run) });
		};
		// during the talk, only the places to go and the channels
		if (!_presenting)
		{
			action("MENU_PRESENT", "F5", [this] { start_presenting(true); });
			action("MENU_PRESENT_HERE", "Shift+F5", [this] { start_presenting(false); });
			action("MENU_REHEARSE", "Ctrl+F5", [this] { start_rehearsal(); });
			action("MENU_OVERVIEW", "", [this] { overview(true); });
			action("MENU_CREATION_MODE", "Ctrl+E", [this] { _editing = !_editing; });
			action("MENU_NEW", "Ctrl+N", [this] { request(Pending::Choose); });
			action("MENU_OPEN", "Ctrl+O", [this] { ask_open(); });
			action("MENU_SAVE", "Ctrl+S", [this] { save(); });
			action("MENU_SAVE_AS", "Ctrl+Shift+S", [this] { save_as(); });
			action("MENU_FIND", "Ctrl+F", [this] { _show_find = true; });
			action("MENU_HISTORY", "Ctrl+H", [this] { _show_history = !_show_history, _scroll_steps = true; });
			action("MENU_PRESENTER", "Ctrl+P", [this] { toggle_presenter(); });
			action("MENU_LOG", "Ctrl+L", [this] { toggle_panel(Panel::Log); });
			action("MENU_CHANNELS", "Ctrl+I", [this] { toggle_panel(Panel::Channels); });
			action("MENU_PREFERENCES", "Ctrl+,", [this] { _preferences_editor->open = true; });
		}
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			const model::Slide& slide = _presentation.slides[s];
			const std::string number = std::to_string(s + 1);
			entries.push_back({ number + "  " + i18n::local(slide.title), TR("PALETTE_SLIDE"), [this, s] { go_to(s, -1); } });
			for (int w = 0; w < (int)slide.widgets.size(); w++)
				entries.push_back({ number + " \xC2\xB7 " + widget_label(*slide.widgets[w]), TR("PALETTE_WIDGET"), [this, s, w] { go_to(s, w); } });
		}
		_channels_checked = -1.0;
		refresh_channel_rows();
		for (const auto& [name, row] : _channel_rows)
			entries.push_back({ name, TR("PALETTE_CHANNEL"), [this, name = name] {
				if (!_show_channels)
					toggle_panel(Panel::Channels);
				_panel_select = Panel::Channels;
				_channel_selected = name, std::snprintf(_channels_filter.InputBuf, sizeof _channels_filter.InputBuf, "%s", name.c_str()), _channels_filter.Build(), _channels_curves = false, _channel_forced_text.clear();
			} });

		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		char buffer[128];
		std::snprintf(buffer, sizeof buffer, "%s", _palette_query.c_str());
		ImGui::SetNextItemWidth(-FLT_MIN);
		const bool entered = ImGui::InputTextWithHint("##query", TR("PALETTE_HINT"), buffer, sizeof buffer, ImGuiInputTextFlags_EnterReturnsTrue);
		if (_palette_query != buffer)
			_palette_query = buffer, _palette_index = 0;

		std::vector<const Entry*> found;
		for (const Entry& entry : entries)
			if (matches(entry.label + " " + entry.detail, _palette_query))
				found.push_back(&entry);
		const int last = (int)found.size() - 1;
		const bool down = ImGui::IsKeyPressed(ImGuiKey_DownArrow), up = ImGui::IsKeyPressed(ImGuiKey_UpArrow);
		_palette_index = std::clamp(_palette_index + (down ? 1 : 0) - (up ? 1 : 0), 0, std::max(last, 0));

		const Entry* chosen = entered && last >= 0 ? found[_palette_index] : nullptr;
		if (ImGui::BeginChild("##found", ImVec2(0.0f, std::min(view->WorkSize.y * 0.6f, font * 24.0f))))
			for (int i = 0; i <= last; i++)
			{
				ImGui::PushID(i);
				if (ImGui::Selectable("##entry", i == _palette_index))
					chosen = found[i];
				if (i == _palette_index && (down || up))
					ImGui::SetScrollHereY();
				ImGui::SameLine(0.0f, 0.0f);
				ImGui::TextUnformatted(found[i]->label.c_str());
				ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(found[i]->detail.c_str()).x);
				ImGui::TextDisabled("%s", found[i]->detail.c_str());
				ImGui::PopID();
			}
		ImGui::EndChild();
		if (chosen)
		{
			// closed first: the action may open a dialog of its own
			const std::function<void()> run = chosen->run;
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			run();
			return;
		}
		ImGui::EndPopup();
	}
}
