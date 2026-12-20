// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "common/text_diff.h"
#include <string>
#include <utility>
#include <vector>

namespace ui
{
	struct HistoryTextChange { std::string name; std::vector<text_diff::Piece> pieces; };
	struct HistoryChange { std::string label; std::vector<HistoryTextChange> texts; };

	// Undoable states and dated snapshots, independent of the editor and its windows.
	class HistoryManager
	{
	public:
		struct Step { std::string state, label, time; };
		void reset(std::string state, bool saved);
		void commit(std::string state);
		bool undo();
		bool redo();
		bool changed() const { return _changed; }
		void set_changed(bool changed) { _changed = changed; }
		void name_next(const std::string& label) { _next_label = label; }
		void replace_current(std::string state) { _current.state = std::move(state); }
		const Step& current() const { return _current; }
		const Step& step(int index) const;
		int undo_count() const { return (int)_undo.size(); }
		int redo_count() const { return (int)_redo.size(); }
		std::string undo_label() const;
		std::string redo_label() const;
		static std::vector<HistoryChange> differences(const std::string& before, const std::string& after);
		static std::string versions_folder(const std::string& document);
		static bool add_version(const std::string& folder, const std::string& text, const char* kind);
		bool version_due(double now, bool modified);

	private:
		std::string change_label(const std::string& before, const std::string& after) const;
		std::vector<Step> _undo, _redo;
		Step _current;
		std::string _next_label;
		bool _changed = false;
		double _version_due = 0.0;
	};
}
