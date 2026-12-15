// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Scripts of the slides: Python code that defines draw(ui), called at each frame while its widget is shown, inside an
// ImGui window. `ui` is the module evisto_ui, whose functions draw at once (immediate mode): text, button, slider,
// checkbox, combo, input, progress, plot, same_line, separator, spacing, time. The globals of a script live as long
// as its code does not change: they hold its state. print() writes to the log.

#pragma once
#include <string>
#include <utility>
#include <vector>

namespace pyscript
{
	// Runs draw(ui) of the script known by `key` (its widget); the code is run again first when it changed.
	// name: of the script in the log. False with the message (traceback) in `error` when Python is missing or the
	// script fails; the loading and the first report of each error go to the log.
	bool draw(const void* key, const std::string& name, const std::string& code, std::string& error);
	// The script of a widget no longer shown or deleted: its state goes
	void forget(const void* key);
	// Every script (another presentation, scripts disabled)
	void forget_all();
	// Every script and the module, before Python goes
	void clear();

	// ---- Risks, read from the syntax tree without running the code ----

	struct Finding
	{
		int line = 0;
		int level = 0;					// 0 note, 1 warning, 2 danger
		std::string kind;				// syntax, module_system, module_other, call_files, call_code, call_dynamic, dunder
		std::string detail;				// the name involved, or the message of a syntax error
	};
	// False with the reason in `error` when Python is missing
	bool analyze(const std::string& code, std::vector<Finding>& findings, std::string& error);
	// Highest level of the findings, -1 for none
	int risk(const std::vector<Finding>& findings);

	// ---- Test ----

	// Freezes ui.time() of a script (its animation), or lets it run again from where it stopped
	void set_paused(const void* key, bool paused);
	bool paused(const void* key);

	// One line run by a recorded frame, with the values at that moment (repr, shortened)
	struct Step
	{
		int line = 0;
		std::string function;
		std::vector<std::pair<std::string, std::string>> locals, globals;
	};
	// The next draw of the script is recorded line by line (at most `limit` lines), to be read step by step
	void record(const void* key, int limit = 2000);
	bool recording(const void* key);
	// The last recording of the script; null for none
	const std::vector<Step>* steps(const void* key);
}
