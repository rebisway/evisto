// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the windows with a class of their own ask of the application

#include "app/app.h"
#include "app/command_palette.h"
#include "app/find_window.h"
#include "app/new_window.h"
#include "app/preferences_editor.h"
#include "app/timeline_window.h"
#include "common/i18n.h"
#include "script/pyscript.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include <cstdio>
#include <functional>
#include <utility>

namespace ui
{
	void App::command_palette()
	{
		_palette->draw([this] { return palette_entries(); });
	}

	std::vector<PaletteEntry> App::palette_entries()
	{
		std::vector<PaletteEntry> entries;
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
			action("MENU_FIND", "Ctrl+F", [this] { _find_window->show = true; });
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
		return entries;
	}

	void App::find_window()
	{
		if (_presenting)
			return;
		FindWindow::Actions actions;
		actions.label = widget_label;
		actions.go_to = [this](int slide, int widget) { go_to(slide, widget); };
		actions.is_channel = [this](const std::string& name) {
			_channels_checked = -1.0;
			refresh_channel_rows();
			return taken(name);
		};
		actions.rename_channel = [this](const std::string& from, const std::string& to) { rename_channel(from, to); };
		actions.touch = [this] { touch(); };
		_find_window->draw(_presentation, actions);
	}

	void App::timeline_window()
	{
		if (_presenting)
			return;
		TimelineWindow::Actions actions;
		actions.clock = [this] { return opening_clock(); };
		actions.label = widget_label;
		actions.go_to = [this](int widget) { go_to(_slide, widget); };
		actions.locked = [this](int widget) { return is_locked(_slide, widget); };
		actions.touch = [this] { touch(); };
		const bool current = _slide >= 0 && _slide < (int)_presentation.slides.size();
		_timeline->draw(current ? &_presentation.slides[_slide] : nullptr, _widget, actions);
	}

	void App::new_window()
	{
		if (!_new_window->draw(*_renderer, _textures, _prefs.background))
			return;
		// a new document, without a folder: a blank one starts with a single empty slide
		new_presentation();
		_new_window->make(_presentation);
		if (_new_window->blank())
			_presentation.slides.clear(), _presentation.title.clear();
		else
			pyscript::set_data(_presentation.script_data);
		if (_presentation.styles.empty())
			default_styles();
		_presentation.meta.created = model::Meta::today(), _presentation.meta.modified.clear();
		reset_history();
	}
}
