// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Parts of the module evisto_ui shared by its source files: charts and basic controls (pyscript.cpp), fields of the
// forms (pyui_forms.cpp), canvas (pyui_canvas.cpp)

#pragma once

#ifdef EVISTO_PYTHON
#include "script/python_api.h"
#include "imgui.h"
#include <string>
#include <vector>

namespace pyscript
{
	// None without Py_None: python3.dll is delay loaded, which allows functions only, not data
	PyObject* none();
	bool is_none(PyObject* o);
	// Raises ValueError; always null
	PyObject* value_error(const char* message);
	// "#RRGGBB" or "#RRGGBBAA"; false for none or another text
	bool parse_color(const char* text, ImVec4& out);
	// The numbers of any iterable; false with a Python exception
	bool read_numbers(PyObject* seq, std::vector<double>& out);
	// The items of any iterable as texts; false with a Python exception
	bool read_texts(PyObject* seq, std::vector<std::string>& out);
	bool read_range(PyObject* o, double& lo, double& hi);
	// A printf format given by a script reads one double and nothing else
	bool is_number_format(const char* format);
	// Width of a control whose label is drawn on its right: the room left by the label ("##..." hides it)
	void control_width(const char* label);
	// Text field on a string of any length
	bool input_string(const char* label, std::string& text, ImGuiInputTextFlags flags = 0, int lines = 1);

	PyMethodDef* form_methods();
	PyMethodDef* canvas_methods();
	PyMethodDef* play_methods();
	bool input_active();
	// The script being drawn, owner of its sounds
	const void* current_script();
	bool muted();
	// What a script left open, after an error or by mistake
	void close_columns();
	void close_canvas();
}
#endif
