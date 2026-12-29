// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// History of the presentation: the steps of undo and redo, each named by what it changed, and the versions kept on disk
// (at each save, every two minutes of changes, before a restore). Also the clipboard of slides and widgets, shared with
// the other instances through the clipboard of the system.

#include "app/app.h"
#include "editor/shape_edit.h"
#include "app/script_manager.h"
#include "app/history_manager.h"
#include "app/history_window.h"
#include "devices/connection_manager.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "common/sha256.h"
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
			_history_window->reread();
	}

	void App::version_tick()
	{
		if (_history->version_due(ImGui::GetTime(), _modified))
			add_version("auto");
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
		_history->name_next(i18n::fmt(TR("HIST_VERSION_RESTORED"), HistoryWindow::version_label(file).c_str()));
		touch();
		commit();
		_history_window->reread();
		status(_history->current().label);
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
