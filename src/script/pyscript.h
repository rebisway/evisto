// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Scripts of the slides: Python code that defines draw(ui), called at each frame while its widget is shown, inside an
// ImGui window. `ui` is the module evisto_ui, whose functions draw at once (immediate mode): text, button, slider,
// checkbox, input... (docs/PYTHON-API.en.md). The globals of a script live as long
// as its code does not change: they hold its state. print() writes to the log.

#pragma once
#include "model/widget.h"
#include "model/widgets/script.h"
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

struct GLFWwindow;

namespace pyscript
{
	// Runs draw(ui) of the script known by `key` (its widget); the code is run again first when it changed.
	// name: of the script in the log. False with the message (traceback) in `error` when Python is missing or the
	// script fails; the loading and the first report of each error go to the log.
	bool draw(const void* key, const std::string& name, const std::string& code, std::string& error);
	// Line of the script at fault in its last error (0 when it runs or has no line), with the last line of the message
	int error_line(const void* key, std::string& message);
	// The script of a widget no longer shown or deleted: its state goes
	void forget(const void* key);
	// Before the simulation advances: the physics of the scripts which are not drawn any more stands still
	void freeze_hidden();
	// Every script (another presentation, scripts disabled)
	void forget_all();
	// Every script and the module, before Python goes
	void clear();

	// Channels declared by ui.register, including literal declarations before the script runs.
	// What ui.register tells of a channel, for the tooltip of its port
	struct ChannelDescription
	{
		std::string kind, label;				// "switch", "number", "index", "note" or empty; "Pressure (bar)"
		double low = 0.0, high = 0.0;			// equal: no range
	};

	struct RegisteredChannels
	{
		std::map<std::string, ChannelDescription> descriptions;
		std::vector<std::string> inputs, outputs;
		std::vector<model::ScriptProperty> properties;	// declared by ui.property
	};
	const RegisteredChannels& registered_channels(const void* key, const std::string& code);

	// The values which the panel gave to the properties of a script, as a JSON object; before it is drawn
	void set_properties(const void* key, const std::string& json);

	// ---- Data of the scripts ----

	// ui.data of the presentation just opened, as JSON, before its scripts run; ui.shared starts empty
	void set_data(const std::string& json);
	// ui.shared when the first script runs, as JSON; empty = nothing
	void set_shared(const std::string& json);
	// Gives the members of a JSON object to ui.data (`saved`) or ui.shared while the scripts run; null removes one. False
	// before the first script runs: set_data() and set_shared() are then to be used.
	bool set_values(const std::string& json, bool saved);
	// True with the new JSON when a script changed ui.data; looked at twice a second, or now
	bool data_changed(std::string& json, bool now);

	// ui.data and ui.shared as they are now, as JSON; false before the first script runs
	bool values(std::string& data, std::string& shared);
	// Only the members of ui.data and ui.shared written or removed since the last call, as JSON objects (empty: none; null:
	// removed). `whole` when they are the whole dictionaries: the first time, after resync() or when a script has replaced one
	bool changes(std::string& data, std::string& shared, bool& whole);
	void resync();

	// ---- Place of the next script drawn ----

	// Its slide is the one shown: it reads the keyboard
	void set_active(bool active);
	void begin_mouse_frame(GLFWwindow* window);
	void end_mouse_frame();
	bool mouse_captured();
	// No sound in creation mode
	void set_muted(bool muted);
	// Recorded talks: each script draws its own sequence from the module random, the same at every start
	void set_repeatable(bool on);
	// How the name of a file of the presentation becomes its path
	void set_files(std::function<std::string(const std::string&)> path_of);
	// Texture of an image file of the presentation and its size in pixels; false when it cannot be read
	using ImageSource = std::function<bool(const std::string& file, uint64_t& texture, int& width, int& height)>;
	void set_images(ImageSource source);
	// A script asked for this ImGuiKey at this frame or the last one: it does not move the talk
	bool key_claimed(int key);
	// The keys captured by ui.capture_keys are kept from the application; called once a frame, before its shortcuts
	void lock_captured_keys();
	// A widget whose link is an action was clicked: each script sees it once through ui.action(name)
	void trigger_action(const std::string& name);

	// Move of the view asked by a script since the last call
	struct Move
	{
		enum Kind { None, Slide, Next, Previous, Overview, Quit } kind = None;
		int slide = 0;					// from 1; 0 = by its title
		std::string title;
		int element = 0;				// from 1; 0 = the whole slide
		bool always = false;			// Quit: closes Evisto even when the talk was started by hand
	};
	bool take_move(Move& move);

	// Printing asked by a script since the last call
	struct PrintRequest
	{
		bool setup = false;				// the printer dialog
		bool print = false;
		int slide = -1;					// from 1; 0 = every slide; -1 = the current one
		int element = 0;				// from 1: that widget alone; 0 = the whole slide
	};
	bool take_print(PrintRequest& request);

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

	// The description of each function of the ui module, "name(arguments): what it does" when it takes some
	std::vector<std::pair<std::string, std::string>> api();

	// Time of the last draws of a script, smoothed, in milliseconds; negative when it did not draw
	double draw_time(const void* key);
	// The folder of the Python packages of the presentation, added to sys.path; empty for none
	void set_packages(const std::string& folder);

	// Freezes ui.time() of a script (its animation), or lets it run again from where it stopped
	void set_paused(const void* key, bool paused);
	bool paused(const void* key);
	// Holds ui.time() of every script back by `seconds`, negative to run ahead: it follows a paused or faster simulation
	void hold_time(double seconds);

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
	// Forgets the recording of the script: the next one is made by record_call
	void clear_steps(const void* key);
	// Calls function(argument), both PyObject*, and records it line by line as the script's; false when it raised
	bool record_call(const void* key, void* function, void* argument);
	// The last recording of the script; null for none
	const std::vector<Step>* steps(const void* key);
}
