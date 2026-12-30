// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/presentation.h"
#include "script/pyscript.h"
#include "app/window_zoom.h"
#include <map>
#include <set>

namespace ui
{
	struct Preferences;

	// Whether the scripts may run. The mode of the preferences wins over the permission given to a presentation.
	struct ScriptPermission
	{
		bool given = true;
		const int* mode = nullptr;				// Preferences::script_mode
		bool refused() const { return mode && *mode == 0; }
		bool always() const { return mode && *mode == 2; }
		operator bool() const { return !refused() && (given || always()); }
		ScriptPermission& operator=(bool value) { given = value; return *this; }
	};

	// Script permissions, code analysis and the data kept between presentations.
	class ScriptManager
	{
	public:
		bool scripts_used = false;					// a control was used: the data that changes is the work of the user
		bool used_in_creation = false;				// ... in creation mode: what is typed there is saved, or asked about
		// What the widgets change outside creation mode (forms, controls, votes) never asks whether to save
		bool talk_changed = false;
		struct TalkState
		{
			std::string data;						// ui.data
			std::map<std::string, std::vector<int>> votes;	// by poll
		};
		std::map<std::string, TalkState> talk_states;	// by file: found again when a link leads back to it
		bool script_hover = false;					// last frame: the mouse over a script window but none of its controls
		// Scripts run only once allowed: a presentation opened has them disabled until its scripts are reviewed
		ScriptPermission scripts_allowed;
		bool scripts_ran = true;					// scripts were allowed at the last frame
		bool open_scripts_dialog = false;
		bool close_scripts_dialog = false;			// answered by a test script
		// The scripts are the user's or known by their hash: a save records the hash of their new version
		bool scripts_trusted = true;
		std::map<const void*, std::set<int>> breakpoints;	// lines where the step by step stops, by script
		bool step_to_break = false;			// a recording was asked: shown from its first breakpoint
		bool trust_scripts_choice = false;			// check box of the dialog
		std::map<std::string, std::vector<pyscript::Finding>> findings;
		bool show_script_editor = false;
		WindowZoom script_zoom;
		int script_editor_focus = 0;				// frames for which the code asks for the keyboard
		const void* step_key = nullptr;			// the script whose recording is read
		int step = 0;
		// Module of packages/ edited in place of the code of the widget; empty for none
		std::string module_file, module_text, module_folder;
		bool module_dirty = false;					// typed and not written yet
		std::set<std::string> unreviewed;			// codes of the scripts written from outside, until the user allows them
		void trust_scripts(const model::Presentation& presentation, Preferences& prefs, const std::string& path);
		void hold_unreviewed_scripts(const model::Presentation& presentation, const Preferences& prefs);
		std::string scripts_hash(const model::Presentation& presentation) const;
		int script_count(const model::Presentation& presentation) const;
		std::vector<std::string> script_codes(const model::Presentation& presentation) const;
		const std::vector<pyscript::Finding>& script_findings(const std::string& code);
		void keep_talk_state(const model::Presentation& presentation, const std::string& key);
		void restore_talk_state(model::Presentation& presentation, const std::string& key);
	};
}
