// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// History of the presentation: the steps of undo and redo, each named by what it changed, and the versions kept on disk
// (at each save, every two minutes of changes, before a restore), in a window with two tabs. Also the clipboard of
// slides and widgets, shared with the other instances through the clipboard of the system.

#include "app/app.h"
#include "settings/preferences.h"
#include "app/script_manager.h"
#include "app/history_manager.h"
#include "devices/connection_manager.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/sha256.h"
#include "common/text_diff.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <functional>
#include <map>
#include <cctype>

namespace ui
{
	namespace platform = imgui_app::platform;

	static constexpr const char* clipboard_tag = "EVISTO-CLIPBOARD 1";

	void App::reset_history()
	{
		_history->reset(json::dump(_presentation.to_json(), false), !_presentation.folder().empty());
	}

	void App::commit()
	{
		_history->commit(json::dump(_presentation.to_json(), false));
	}

	void App::undo()
	{
		if (_history->changed())
			commit();
		if (_history->undo())
			restore(_history->current().state);
	}

	void App::redo()
	{
		if (_history->redo())
			restore(_history->current().state);
	}

	std::string App::versions_folder() const
	{
		return _presentation.folder().empty() ? std::string() : HistoryManager::versions_folder(document());
	}

	void App::add_version(const char* kind)
	{
		if (HistoryManager::add_version(versions_folder(), json::dump(_presentation.to_json()) + "\n", kind))
			_versions_dirty = true;
	}

	void App::version_tick()
	{
		if (_history->version_due(ImGui::GetTime(), _modified))
			add_version("auto");
	}

	// "20261214-220503_save.json" as "14/12/2026 22:05:03 - save"
	static std::string version_label(const std::string& file)
	{
		if (file.size() < 17)
			return file;
		const std::string kind = file.substr(16, file.rfind('.') - 16);
		std::string key = "VERSION_" + kind;
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		return file.substr(6, 2) + "/" + file.substr(4, 2) + "/" + file.substr(0, 4) + "  " + file.substr(9, 2) + ":" + file.substr(11, 2)
			+ ":" + file.substr(13, 2) + "  -  " + TR(key.c_str());
	}

	// Goes back to a version, as a step that can be undone
	void App::restore_version(const std::string& file)
	{
		std::string text;
		json::Value root;
		if (!platform::read_text(platform::combine(versions_folder(), file), text) || !json::parse(text, root))
		{
			status(TR("MSG_VERSION_FAILED"), true);
			return;
		}
		if (_history->changed())
			commit();
		add_version("restore");								// the state left can be taken back from the versions too
		const std::string data = _presentation.script_data;
		_presentation.read(root);
		_presentation.script_data = data;
		restore(json::dump(_presentation.to_json(), false));
		_history->name_next(i18n::fmt(TR("HIST_VERSION_RESTORED"), version_label(file).c_str()));
		touch();
		commit();
		_versions_dirty = true;
		status(_history->current().label);
	}

	// ---- Window ----

	void App::history_window()
	{
		if (!_show_history)
			return;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 30.0f, vp->WorkPos.y + 60.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
		ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 30.0f, ImGui::GetFontSize() * 28.0f), ImGuiCond_FirstUseEver);
		const std::string title = std::string(TR("DLG_HISTORY")) + "###history";
		if (!ImGui::Begin(title.c_str(), &_show_history))
		{
			ImGui::End();
			return;
		}
		if (ImGui::BeginTabBar("##tabs"))
		{
			if (ImGui::BeginTabItem(TR("HIST_STEPS")))
			{
				history_steps();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem(TR("HIST_VERSIONS")))
			{
				history_versions();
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

	void App::show_changes(const std::vector<HistoryChange>& changes) const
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
				draw_pieces(t.pieces, _prefs.light());
			}
			ImGui::Unindent();
		}
	}

	// Oldest first: the steps that undo reaches, the present one, then those that redo reaches; a click goes there
	void App::history_steps()
	{
		if (_history->changed() && !ImGui::IsAnyItemActive() && !text_editing() && _grab == 0)
			commit();
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", TR("HIST_STEPS_HELP"));
		ImGui::PopStyleColor();
		const int present = (int)_history->undo_count(), count = present + 1 + (int)_history->redo_count();
		// the details are the ones of the present step, until the mouse goes over another one
		if (present != _step_present || count != _step_count || _history->current().time != _step_time)
			_step_present = present, _step_count = count, _step_time = _history->current().time, _step_shown = present, _step_compared = -1;
		ImGui::BeginChild("##steps", ImVec2(0.0f, ImGui::GetContentRegionAvail().y * 0.55f), ImGuiChildFlags_Borders);
		int target = -1;
		for (int i = 0; i < count; i++)
		{
			const auto& step = _history->step(i);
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
			if (i == present && _scroll_steps)
				ImGui::SetScrollHereY(0.5f), _scroll_steps = false;
			ImGui::PopID();
		}
		ImGui::EndChild();
		if (_step_compared != _step_shown)
		{
			auto state = [&](int i) -> const std::string& { return _history->step(i).state; };
			_step_changes = _step_shown > 0 ? HistoryManager::differences(state(_step_shown - 1), state(_step_shown)) : std::vector<HistoryChange>();
			_step_compared = _step_shown;
		}
		ImGui::BeginChild("##details");
		if (_step_changes.empty())
			ImGui::TextDisabled("%s", TR("HIST_DETAILS"));
		show_changes(_step_changes);
		ImGui::EndChild();
		for (; target >= 0 && target < (int)_history->undo_count(); )
			undo();
		while (target > (int)_history->undo_count() && _history->redo_count() != 0)
			redo();
	}

	// Newest first; the chosen one shows what restoring it would change
	void App::history_versions()
	{
		const std::string folder = versions_folder();
		if (folder.empty())
		{
			ImGui::TextWrapped("%s", TR("HIST_NO_FOLDER"));
			return;
		}
		if (_versions_dirty || _versions_folder != folder)
		{
			_versions = platform::list_files(folder);
			std::reverse(_versions.begin(), _versions.end());
			_versions_folder = folder;
			_versions_dirty = false;
			_version_selected = -1;
		}
		if (_versions.empty())
		{
			ImGui::TextWrapped("%s", TR("HIST_NO_VERSION"));
			return;
		}
		const float bottom = ImGui::GetContentRegionAvail().y * 0.5f;
		ImGui::BeginChild("##versions", ImVec2(0.0f, -bottom), ImGuiChildFlags_Borders);
		for (int i = 0; i < (int)_versions.size(); i++)
			if (ImGui::Selectable(version_label(_versions[i]).c_str(), i == _version_selected))
			{
				_version_selected = i;
				std::string text;
				json::Value root;
				_version_changes.clear();
				if (platform::read_text(platform::combine(folder, _versions[i]), text) && json::parse(text, root))
					_version_changes = HistoryManager::differences(json::dump(_presentation.to_json(), false), json::dump(root, false));
			}
		ImGui::EndChild();
		if (_version_selected < 0)
		{
			ImGui::TextDisabled("%s", TR("HIST_CHOOSE_VERSION"));
			return;
		}
		ImGui::BeginChild("##changes", ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing()));
		if (_version_changes.empty())
			ImGui::TextDisabled("%s", TR("HIST_SAME"));
		else
		{
			ImGui::TextUnformatted(TR("HIST_RESTORE_CHANGES"));
			show_changes(_version_changes);
		}
		ImGui::EndChild();
		ImGui::BeginDisabled(_version_changes.empty());
		if (ImGui::Button(TR("BTN_RESTORE_VERSION")))
			restore_version(_versions[_version_selected]);
		ImGui::EndDisabled();
	}

	// ---- Clipboard ----

	// Every string of a JSON value, to find and rename the files of the assets it uses
	static void visit_strings(json::Value& v, const std::function<void(std::string&)>& f)
	{
		if (v.type == json::Value::String)
			f(v.string);
		for (auto& i : v.items)
			visit_strings(i, f);
		for (auto& m : v.members)
			visit_strings(m.second, f);
	}

	// Calls `f` on each path of a file of the assets: a whole value, an image inside a text, or a name between quotes in a
	// script; `f` may change it
	static void visit_files(json::Value& value, const std::function<void(std::string&)>& f)
	{
		const std::string prefix = std::string(model::Presentation::assets_folder) + "/";
		visit_strings(value, [&](std::string& s) {
			if (s.rfind(prefix, 0) == 0 && s.find('\n') == std::string::npos)
			{
				f(s);
				return;
			}
			for (size_t at = 1; (at = s.find(prefix, at)) != std::string::npos;)
			{
				const char before = s[at - 1];
				const bool quoted = before == '"' || before == '\'';
				if (!quoted && (before != '(' || at < 2 || s[at - 2] != ']'))
				{
					at += prefix.size();
					continue;
				}
				const char ends[] = { quoted ? before : ')', '\n', 0 };
				const size_t end = s.find_first_of(ends, at);
				if (end == std::string::npos)
					break;
				std::string path = s.substr(at, end - at);
				f(path);
				s.replace(at, end - at, path);
				at += path.size();
			}
		});
	}

	bool uses_files(const json::Value& value)
	{
		json::Value copy = value;
		bool used = false;
		visit_files(copy, [&](std::string&) { used = true; });
		return used;
	}

	void bring_files(json::Value& value, const std::string& source, model::Presentation& target)
	{
		std::map<std::string, std::string> done;				// a file used twice is copied once
		visit_files(value, [&](std::string& s) {
			if (const auto it = done.find(s); it != done.end())
			{
				s = it->second;
				return;
			}
			if (!model::Presentation::inside(s) || !platform::exists(platform::combine(source, s)))
				return;
			std::string error;
			const std::string copied = target.import_asset(platform::combine(source, s), error);
			if (copied.empty())
			{
				Logger::error(error);
				return;
			}
			done[s] = copied;
			s = copied;
		});
	}

	bool has_script(const json::Value& v)
	{
		if (v.str("type") == "script")
			return true;
		for (const auto& w : v.get("widgets").items)
			if (w.str("type") == "script")
				return true;
		return false;
	}

	bool has_connection(const json::Value& v)
	{
		if (v.str("type") == "connection")
			return true;
		const auto& widgets = v.get("widgets").items;
		return std::any_of(widgets.begin(), widgets.end(), [](const json::Value& w) { return w.str("type") == "connection"; });
	}

	// EVISTO-CLIPBOARD 1, the kind (widget or slide), the folder of the presentation it comes from, then its JSON; several widgets
	// are a list "widgets"
	void App::copy_selection(bool cut)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return;
		model::Slide& slide = _presentation.slides[_slide];
		const std::vector<int> selected = selection();
		const bool widget = !selected.empty();
		json::Value value;
		if (selected.size() > 1)
		{
			json::Value list = json::Value::array();
			for (int i : selected)
				list.add(slide.widgets[i]->to_json());
			value = json::Value::object();
			value.set("widgets", std::move(list));
		}
		else
			value = widget ? slide.widgets[selected[0]]->to_json() : slide.to_json();
		const std::string text = std::string(clipboard_tag) + "\n" + (widget ? "widget" : "slide") + "\n" + _presentation.folder() + "\n" + json::dump(value, false);
		ImGui::SetClipboardText(text.c_str());
		status(selected.size() > 1 ? i18n::fmt(TR("MSG_WIDGETS_COPIED"), (int)selected.size()) : std::string(TR(widget ? "MSG_WIDGET_COPIED" : "MSG_SLIDE_COPIED")));
		if (!cut)
			return;
		if (widget)
			delete_selection();
		else
			delete_slide();
	}

	// Pastes widgets, slides or SVG code. The files are copied too when they come from another presentation
	void App::paste()
	{
		const char* clip = ImGui::GetClipboardText();
		if (clip && is_svg(clip))
		{
			paste_svg(clip);
			return;
		}
		if (clip && is_table(clip))
		{
			paste_table();
			return;
		}
		const std::vector<std::string> lines = platform::split_lines(clip ? clip : "");
		if (lines.size() < 4 || lines[0] != clipboard_tag)
			return;
		const bool widget = lines[1] == "widget";
		const std::string& source = lines[2];
		std::string body;
		for (size_t i = 3; i < lines.size(); i++)
			body += lines[i] + "\n";
		json::Value value;
		if (!json::parse(body, value))
			return;
		model::bound_numbers(value);
		if (widget && (_slide < 0 || _slide >= (int)_presentation.slides.size()))
		{
			status(TR("MSG_PASTE_SLIDE_FIRST"), true);
			return;
		}

		// the files of the assets come along from another presentation
		const std::string target = _presentation.folder();
		if (!source.empty() && source != target)
		{
			if (!target.empty())
				bring_files(value, source, _presentation);
			else if (uses_files(value))
				status(TR("MSG_PASTE_SAVE_FIRST"), true);
			// scripts of another presentation wait for a review, like the ones of a presentation opened
			if (has_script(value))
			{
				_script_manager->scripts_allowed = _script_manager->scripts_trusted = false;
				_script_manager->open_scripts_dialog = true;
			}
			if (has_connection(value))
				_connection_manager->set_allowed(false);				// so do its connections
		}

		if (widget)
		{
			std::vector<std::unique_ptr<model::Widget>> added;
			const auto& list = value.get("widgets").items;
			for (size_t i = 0; i < std::max<size_t>(list.size(), 1); i++)
				if (auto w = model::Widget::from_json(list.empty() ? value : list[i]))
					added.push_back(std::move(w));
			if (added.empty())
				return;
			// a copy over its original is moved a little, to be seen
			bool over = false;
			for (const auto& other : _presentation.slides[_slide].widgets)
				over |= other->frame.x == added[0]->frame.x && other->frame.y == added[0]->frame.y;
			if (over)
				for (auto& w : added)
					shift_widget(*w, 20.0f, 20.0f);
			insert_widgets(std::move(added));
		}
		else
		{
			model::Slide slide = model::Slide::from_json(value);
			if (slide.free_placement && _presentation.layout != model::LayoutKind::Free)
				slide.x += 40.0f, slide.y += 40.0f, slide.placed = true;
			else
				slide.placed = false;
			slide.id = 0, slide.links.clear();				// they belong to the original
			const int at = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _slide + 1 : (int)_presentation.slides.size();
			_presentation.slides.insert(_presentation.slides.begin() + at, std::move(slide));
			select(at, {});
		}
		// texts pasted take the style of the same name of this presentation
		_presentation.apply_styles();
		touch();
		status(TR("MSG_PASTED"));
	}

	bool App::clipboard_has_content() const
	{
		const char* clip = ImGui::GetClipboardText();
		return clip && (is_svg(clip) || is_table(clip) || std::string_view(clip).substr(0, std::char_traits<char>::length(clipboard_tag)) == clipboard_tag);
	}
}
