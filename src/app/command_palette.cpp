// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/command_palette.h"
#include "common/i18n.h"
#include "imgui.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <utility>

namespace ui
{
	namespace
	{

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

	void CommandPalette::open(const std::string& query)
	{
		_query = query;
		_index = 0;
		_requested = true;
	}

	void CommandPalette::draw(const std::function<std::vector<PaletteEntry>()>& list)
	{
		if (std::exchange(_requested, false))
			ImGui::OpenPopup("###palette");
		const ImGuiViewport* view = ImGui::GetMainViewport();
		const float font = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImVec2(view->WorkPos.x + view->WorkSize.x * 0.5f, view->WorkPos.y + view->WorkSize.y * 0.12f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
		ImGui::SetNextWindowSize(ImVec2(std::min(font * 36.0f, view->WorkSize.x * 0.9f), 0.0f));
		if (!ImGui::BeginPopup("###palette"))
			return;

		const std::vector<PaletteEntry> entries = list();
		if (ImGui::IsWindowAppearing())
			ImGui::SetKeyboardFocusHere();
		char buffer[128];
		std::snprintf(buffer, sizeof buffer, "%s", _query.c_str());
		ImGui::SetNextItemWidth(-FLT_MIN);
		const bool entered = ImGui::InputTextWithHint("##query", TR("PALETTE_HINT"), buffer, sizeof buffer, ImGuiInputTextFlags_EnterReturnsTrue);
		if (_query != buffer)
			_query = buffer, _index = 0;

		std::vector<const PaletteEntry*> found;
		for (const PaletteEntry& entry : entries)
			if (matches(entry.label + " " + entry.detail, _query))
				found.push_back(&entry);
		const int last = (int)found.size() - 1;
		const bool down = ImGui::IsKeyPressed(ImGuiKey_DownArrow), up = ImGui::IsKeyPressed(ImGuiKey_UpArrow);
		_index = std::clamp(_index + (down ? 1 : 0) - (up ? 1 : 0), 0, std::max(last, 0));

		const PaletteEntry* chosen = entered && last >= 0 ? found[_index] : nullptr;
		if (ImGui::BeginChild("##found", ImVec2(0.0f, std::min(view->WorkSize.y * 0.6f, font * 24.0f))))
			for (int i = 0; i <= last; i++)
			{
				ImGui::PushID(i);
				if (ImGui::Selectable("##entry", i == _index))
					chosen = found[i];
				if (i == _index && (down || up))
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
