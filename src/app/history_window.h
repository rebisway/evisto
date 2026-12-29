// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Window of the history: the steps of undo and redo, each with what it changed, and the versions kept on disk

#pragma once
#include "app/history_manager.h"
#include <functional>
#include <string>
#include <vector>

namespace ui
{
	class HistoryWindow
	{
	public:
		// What the window asks of the application
		struct Actions
		{
			std::function<void()> settle;			// makes a step of the pending changes, unless an edit is under way
			std::function<void()> undo, redo;
			std::function<std::string()> state;		// the presentation as it is
			std::function<void(const std::string& file)> restore;	// goes back to a version
		};
		bool show = false;
		void toggle() { show = !show, _scroll = true; }
		void reread() { _reread = true; }			// the versions on disk have changed
		// `folder`: of the versions, empty for a presentation which was never saved
		void draw(const HistoryManager& history, const std::string& folder, bool light, const Actions& actions);
		// "20261214-220503_save.json" as "14/12/2026 22:05:03 - save"
		static std::string version_label(const std::string& file);

	private:
		void steps(const HistoryManager& history, bool light, const Actions& actions);
		void versions(const std::string& folder, bool light, const Actions& actions);

		bool _scroll = true;						// to the present step
		// The step whose details are shown, and what it was compared for
		int _step_shown = 0, _step_compared = -1, _step_present = -1, _step_count = 0;
		std::string _step_time;
		std::vector<HistoryChange> _step_changes;
		std::vector<std::string> _versions;			// files, newest first
		std::string _folder;
		bool _reread = true;
		int _selected = -1;
		std::vector<HistoryChange> _changes;		// what restoring the selected version would change
	};
}
