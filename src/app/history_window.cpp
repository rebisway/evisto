// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/history_window.h"
#include "common/i18n.h"
#include "common/json.h"
#include "common/text_diff.h"
#include "imgui.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <cctype>

namespace ui
{
	namespace platform = imgui_app::platform;

	std::string HistoryWindow::version_label(const std::string& file)
	{
		if (file.size() < 17)
			return file;
		const std::string kind = file.substr(16, file.rfind('.') - 16);
		std::string key = "VERSION_" + kind;
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		return file.substr(6, 2) + "/" + file.substr(4, 2) + "/" + file.substr(0, 4) + "  " + file.substr(9, 2) + ":" + file.substr(11, 2)
			+ ":" + file.substr(13, 2) + "  -  " + TR(key.c_str());
	}

	void HistoryWindow::draw(const HistoryManager& history, const std::string& folder, bool light, const Actions& actions)
	{
		if (!show)
			return;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 30.0f, vp->WorkPos.y + 60.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
		ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 30.0f, ImGui::GetFontSize() * 28.0f), ImGuiCond_FirstUseEver);
		const std::string title = std::string(TR("DLG_HISTORY")) + "###history";
		if (!ImGui::Begin(title.c_str(), &show))
		{
			ImGui::End();
			return;
		}
		if (ImGui::BeginTabBar("##tabs"))
		{
			if (ImGui::BeginTabItem(TR("HIST_STEPS")))
			{
				steps(history, light, actions);
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem(TR("HIST_VERSIONS")))
			{
				versions(folder, light, actions);
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
		ImGui::End();
	}

	// The words removed are struck through, the ones added follow them
	static void draw_pieces(const std::vector<text_diff::Piece>& pieces, bool light)
	{
		using Piece = text_diff::Piece;
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const float room = std::max(ImGui::GetContentRegionAvail().x, 1.0f), line = ImGui::GetTextLineHeight(), step = line * 1.25f;
		const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), quiet = ImGui::GetColorU32(ImGuiCol_TextDisabled);
		const ImU32 red = light ? IM_COL32(170, 30, 20, 255) : IM_COL32(255, 150, 140, 255), green = light ? IM_COL32(20, 110, 40, 255) : IM_COL32(140, 230, 150, 255);
		float x = 0.0f, y = 0.0f;
		auto next_line = [&] { x = 0.0f, y += step; };
		for (const Piece& p : pieces)
		{
			if (p.kind == Piece::Gap)
			{
				if (x > 0.0f)
					next_line();
				dl->AddText(ImVec2(origin.x, origin.y + y), quiet, "...");
				next_line();
				continue;
			}
			const bool changed = p.kind != Piece::Same;
			const ImU32 color = p.kind == Piece::Removed ? red : p.kind == Piece::Added ? green : text;
			const char* s = p.text.c_str();
			const char* const end = s + p.text.size();
			while (s < end)
			{
				if (*s == '\n')
				{
					next_line();
					s++;
					continue;
				}
				// up to the next space, included, or less when a word is wider than the window
				const char* e = s;
				while (e < end && *e != ' ' && *e != '\n')
					e++;
				while (e < end && *e == ' ')
					e++;
				float w = ImGui::CalcTextSize(s, e).x;
				if (x > 0.0f && x + w > room)
					next_line();
				if (w > room)
				{
					const char* cut = s;
					float width = 0.0f;
					while (cut < e)
					{
						const char* after = cut + 1;
						while (after < e && ((unsigned char)*after & 0xC0) == 0x80)
							after++;
						const float more = ImGui::CalcTextSize(cut, after).x;
						if (cut > s && width + more > room)
							break;
						cut = after, width += more;
					}
					e = cut, w = width;
				}
				const ImVec2 at(origin.x + x, origin.y + y);
				if (changed)
					dl->AddRectFilled(at, ImVec2(at.x + w, at.y + line), (color & ~IM_COL32_A_MASK) | (ImU32)40 << IM_COL32_A_SHIFT);
				dl->AddText(at, color, s, e);
				if (p.kind == Piece::Removed)
					dl->AddLine(ImVec2(at.x, at.y + line * 0.55f), ImVec2(at.x + w, at.y + line * 0.55f), color, 1.0f);
				x += w;
				s = e;
			}
		}
		ImGui::Dummy(ImVec2(room, x > 0.0f ? y + step : std::max(y, 1.0f)));
	}

	static void show_changes(const std::vector<HistoryChange>& changes, bool light)
	{
		for (const HistoryChange& c : changes)
		{
			ImGui::Bullet();
			ImGui::TextWrapped("%s", c.label.c_str());
			ImGui::Indent();
			for (const HistoryTextChange& t : c.texts)
			{
				if (!t.name.empty())
					ImGui::TextDisabled("%s", t.name.c_str());
				draw_pieces(t.pieces, light);
			}
			ImGui::Unindent();
		}
	}

	// Oldest first: the steps that undo reaches, the present one, then those that redo reaches; a click goes there
	void HistoryWindow::steps(const HistoryManager& history, bool light, const Actions& actions)
	{
		actions.settle();
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", TR("HIST_STEPS_HELP"));
		ImGui::PopStyleColor();
		const int present = (int)history.undo_count(), count = present + 1 + (int)history.redo_count();
		// the details are the ones of the present step, until the mouse goes over another one
		if (present != _step_present || count != _step_count || history.current().time != _step_time)
			_step_present = present, _step_count = count, _step_time = history.current().time, _step_shown = present, _step_compared = -1;
		ImGui::BeginChild("##steps", ImVec2(0.0f, ImGui::GetContentRegionAvail().y * 0.55f), ImGuiChildFlags_Borders);
		int target = -1;
		for (int i = 0; i < count; i++)
		{
			const auto& step = history.step(i);
			const std::string& label = step.label;
			const std::string& time = step.time;
			ImGui::PushID(i);
			if (i > present)
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			if (ImGui::Selectable((time + "   " + label).c_str(), i == present))
				target = i;
			if (ImGui::IsItemHovered())
				_step_shown = i;
			if (i > present)
				ImGui::PopStyleColor();
			if (i == present && _scroll)
				ImGui::SetScrollHereY(0.5f), _scroll = false;
			ImGui::PopID();
		}
		ImGui::EndChild();
		if (_step_compared != _step_shown)
		{
			auto state = [&](int i) -> const std::string& { return history.step(i).state; };
			_step_changes = _step_shown > 0 ? HistoryManager::differences(state(_step_shown - 1), state(_step_shown)) : std::vector<HistoryChange>();
			_step_compared = _step_shown;
		}
		ImGui::BeginChild("##details");
		if (_step_changes.empty())
			ImGui::TextDisabled("%s", TR("HIST_DETAILS"));
		show_changes(_step_changes, light);
		ImGui::EndChild();
		for (; target >= 0 && target < (int)history.undo_count(); )
			actions.undo();
		while (target > (int)history.undo_count() && history.redo_count() != 0)
			actions.redo();
	}

	// Newest first; the chosen one shows what restoring it would change
	void HistoryWindow::versions(const std::string& folder, bool light, const Actions& actions)
	{
		if (folder.empty())
		{
			ImGui::TextWrapped("%s", TR("HIST_NO_FOLDER"));
			return;
		}
		if (_reread || _folder != folder)
		{
			_versions = platform::list_files(folder);
			std::reverse(_versions.begin(), _versions.end());
			_folder = folder;
			_reread = false;
			_selected = -1;
		}
		if (_versions.empty())
		{
			ImGui::TextWrapped("%s", TR("HIST_NO_VERSION"));
			return;
		}
		const float bottom = ImGui::GetContentRegionAvail().y * 0.5f;
		ImGui::BeginChild("##versions", ImVec2(0.0f, -bottom), ImGuiChildFlags_Borders);
		for (int i = 0; i < (int)_versions.size(); i++)
			if (ImGui::Selectable(version_label(_versions[i]).c_str(), i == _selected))
			{
				_selected = i;
				std::string text;
				json::Value root;
				_changes.clear();
				if (platform::read_text(platform::combine(folder, _versions[i]), text) && json::parse(text, root))
					_changes = HistoryManager::differences(actions.state(), json::dump(root, false));
			}
		ImGui::EndChild();
		if (_selected < 0)
		{
			ImGui::TextDisabled("%s", TR("HIST_CHOOSE_VERSION"));
			return;
		}
		ImGui::BeginChild("##changes", ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing()));
		if (_changes.empty())
			ImGui::TextDisabled("%s", TR("HIST_SAME"));
		else
		{
			ImGui::TextUnformatted(TR("HIST_RESTORE_CHANGES"));
			show_changes(_changes, light);
		}
		ImGui::EndChild();
		ImGui::BeginDisabled(_changes.empty());
		if (ImGui::Button(TR("BTN_RESTORE_VERSION")))
			actions.restore(_versions[_selected]);
		ImGui::EndDisabled();
	}
}
