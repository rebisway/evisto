// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/pyscript.h"
#include "script/pyhost.h"
#include "script/python_api.h"
#include "imgui.h"
#include "common/logger.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <map>
#include <vector>

namespace pyscript
{
#ifndef RONDO_PYTHON
	bool draw(const void*, const std::string&, const std::string&, std::string& error)
	{
		error = "Built without Python";
		return false;
	}

	void forget(const void*) {}
	void forget_all() {}
	void clear() {}

	bool analyze(const std::string&, std::vector<Finding>& findings, std::string& error)
	{
		findings.clear();
		error = "Built without Python";
		return false;
	}

	void set_paused(const void*, bool) {}
	bool paused(const void*) { return false; }
	void record(const void*, int) {}
	bool recording(const void*) { return false; }
	const std::vector<Step>* steps(const void*) { return nullptr; }
#else
	// ---- The module rondo_ui: ImGui seen from Python ----

	static double g_start = -1.0;				// time() counts from the first script drawn

	// None without Py_None: python3.dll is delay loaded, which allows functions only, not data
	static PyObject* none()
	{
		return Py_BuildValue("");
	}

	static bool is_none(PyObject* o)
	{
		PyObject* n = none();
		const bool same = o == n;
		Py_XDECREF(n);
		return same;
	}

	// Width of a control whose label is drawn on its right: the room left by the label ("##..." hides it)
	static void control_width(const char* label)
	{
		const bool hidden = label[0] == '#' && label[1] == '#';
		const float avail = ImGui::GetContentRegionAvail().x;
		const char* end = std::strstr(label, "##");
		const float text = hidden ? 0.0f : ImGui::CalcTextSize(label, end).x + ImGui::GetStyle().ItemInnerSpacing.x;
		ImGui::SetNextItemWidth(std::max(avail - text, avail * 0.4f));
	}

	static PyObject* ui_text(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "text", "color", nullptr };
		const char* s = nullptr;
		const char* color = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|z", (char**)keywords, &s, &color))
			return nullptr;
		unsigned r = 0, g = 0, b = 0;
		const bool colored = color && std::sscanf(color, "#%02x%02x%02x", &r, &g, &b) == 3;
		if (colored)
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(r, g, b, 255));
		ImGui::TextWrapped("%s", s);
		if (colored)
			ImGui::PopStyleColor();
		return none();
	}

	static PyObject* ui_button(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		if (!PyArg_ParseTuple(args, "s", &label))
			return nullptr;
		return PyBool_FromLong(ImGui::Button(label));
	}

	// slider(label, value, low, high): an int value gives an integer slider
	static PyObject* ui_slider(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		PyObject* value = nullptr;
		double lo = 0.0, hi = 1.0;
		if (!PyArg_ParseTuple(args, "sOdd", &label, &value, &lo, &hi))
			return nullptr;
		control_width(label);
		if (PyLong_Check(value))
		{
			int v = (int)PyLong_AsLong(value);
			ImGui::SliderInt(label, &v, (int)lo, (int)hi);
			return PyLong_FromLong(v);
		}
		const double v0 = PyFloat_AsDouble(value);
		if (PyErr_Occurred())
			return nullptr;
		double v = v0;
		ImGui::SliderScalar(label, ImGuiDataType_Double, &v, &lo, &hi, "%.3g");
		return PyFloat_FromDouble(v);
	}

	static PyObject* ui_checkbox(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		int v = 0;
		if (!PyArg_ParseTuple(args, "sp", &label, &v))
			return nullptr;
		bool b = v != 0;
		ImGui::Checkbox(label, &b);
		return PyBool_FromLong(b);
	}

	// combo(label, index, items)
	static PyObject* ui_combo(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		int index = 0;
		PyObject* items = nullptr;
		if (!PyArg_ParseTuple(args, "siO", &label, &index, &items))
			return nullptr;
		std::vector<std::string> names;
		PyObject* it = PyObject_GetIter(items);
		if (!it)
			return nullptr;
		while (PyObject* item = PyIter_Next(it))
		{
			PyObject* s = PyObject_Str(item);
			const char* c = s ? PyUnicode_AsUTF8AndSize(s, nullptr) : nullptr;
			names.push_back(c ? c : "");
			Py_XDECREF(s);
			Py_DECREF(item);
		}
		Py_DECREF(it);
		control_width(label);
		const char* preview = index >= 0 && index < (int)names.size() ? names[index].c_str() : "";
		if (ImGui::BeginCombo(label, preview))
		{
			for (int i = 0; i < (int)names.size(); i++)
				if (ImGui::Selectable(names[i].c_str(), i == index))
					index = i;
			ImGui::EndCombo();
		}
		return PyLong_FromLong(index);
	}

	// input(label, text)
	static PyObject* ui_input(PyObject*, PyObject* args)
	{
		const char* label = nullptr;
		const char* text = nullptr;
		if (!PyArg_ParseTuple(args, "ss", &label, &text))
			return nullptr;
		char buf[1024];
		std::snprintf(buf, sizeof(buf), "%s", text);
		control_width(label);
		ImGui::InputText(label, buf, sizeof(buf));
		return PyUnicode_FromString(buf);
	}

	// progress(fraction, text=None)
	static PyObject* ui_progress(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "fraction", "text", nullptr };
		double f = 0.0;
		const char* text = nullptr;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "d|z", (char**)keywords, &f, &text))
			return nullptr;
		ImGui::ProgressBar((float)f, ImVec2(-FLT_MIN, 0.0f), text);
		return none();
	}

	static bool read_numbers(PyObject* seq, std::vector<double>& out)
	{
		PyObject* it = PyObject_GetIter(seq);
		if (!it)
			return false;
		while (PyObject* item = PyIter_Next(it))
		{
			out.push_back(PyFloat_AsDouble(item));
			Py_DECREF(item);
		}
		Py_DECREF(it);
		return !PyErr_Occurred();
	}

	// plot(ys, xs=None, color="#RRGGBB", height=fraction of the width): a curve with its axes, on the width of the widget
	static PyObject* ui_plot(PyObject*, PyObject* args, PyObject* kwargs)
	{
		static const char* keywords[] = { "ys", "xs", "color", "height", nullptr };
		PyObject* ys_obj = nullptr;
		PyObject* xs_obj = nullptr;
		const char* color = nullptr;
		double height = 0.5;
		if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|Ozd", (char**)keywords, &ys_obj, &xs_obj, &color, &height))
			return nullptr;
		std::vector<double> ys, xs;
		if (!read_numbers(ys_obj, ys) || (xs_obj && !is_none(xs_obj) && !read_numbers(xs_obj, xs)))
			return nullptr;
		if (xs.size() != ys.size())
		{
			xs.resize(ys.size());
			for (size_t i = 0; i < xs.size(); i++)
				xs[i] = (double)i;
		}
		unsigned r = 0x5A, g = 0xA0, b = 0xFF;
		if (color)
			std::sscanf(color, "#%02x%02x%02x", &r, &g, &b);

		const float w = ImGui::GetContentRegionAvail().x, h = std::max(w * (float)height, ImGui::GetFontSize() * 2.0f);
		const ImVec2 a = ImGui::GetCursorScreenPos(), z(a.x + w, a.y + h);
		ImGui::Dummy(ImVec2(w, h));
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), grid = ImGui::GetColorU32(ImGuiCol_Text, 0.25f);
		dl->AddRectFilled(a, z, ImGui::GetColorU32(ImGuiCol_FrameBg), ImGui::GetStyle().FrameRounding);
		if (ys.size() < 2)
			return none();
		double x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
		for (size_t i = 0; i < ys.size(); i++)
			x0 = std::min(x0, xs[i]), x1 = std::max(x1, xs[i]), y0 = std::min(y0, ys[i]), y1 = std::max(y1, ys[i]);
		if (x1 - x0 < 1e-12) x1 = x0 + 1.0;
		if (y1 - y0 < 1e-12) y0 -= 0.5, y1 += 0.5;
		const float pad = ImGui::GetFontSize() * 0.6f;
		const ImVec2 lo(a.x + pad, a.y + pad), hi(z.x - pad, z.y - pad);
		auto at = [&](double x, double y) {
			return ImVec2(lo.x + (float)((x - x0) / (x1 - x0)) * (hi.x - lo.x), hi.y - (float)((y - y0) / (y1 - y0)) * (hi.y - lo.y));
		};
		// the axis y = 0 when it is in the range, and the bounds of the values
		if (y0 < 0.0 && y1 > 0.0)
			dl->AddLine(at(x0, 0.0), at(x1, 0.0), grid, 1.0f);
		char label[32];
		const float small = ImGui::GetFontSize() * 0.7f;
		std::snprintf(label, sizeof(label), "%.3g", y1);
		dl->AddText(nullptr, small, ImVec2(lo.x, a.y + 2.0f), grid, label);
		std::snprintf(label, sizeof(label), "%.3g", y0);
		dl->AddText(nullptr, small, ImVec2(lo.x, z.y - small - 2.0f), grid, label);
		std::vector<ImVec2> pts(ys.size());
		for (size_t i = 0; i < ys.size(); i++)
			pts[i] = at(xs[i], ys[i]);
		dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(r, g, b, 255), ImDrawFlags_None, std::max(ImGui::GetFontSize() * 0.12f, 1.5f));
		(void)text;
		return none();
	}

	static PyObject* ui_same_line(PyObject*, PyObject*)
	{
		ImGui::SameLine();
		return none();
	}

	static PyObject* ui_separator(PyObject*, PyObject*)
	{
		ImGui::Separator();
		return none();
	}

	static PyObject* ui_spacing(PyObject*, PyObject*)
	{
		ImGui::Spacing();
		return none();
	}

	static double script_time();

	static PyObject* ui_time(PyObject*, PyObject*)
	{
		return PyFloat_FromDouble(script_time());
	}

	static std::string g_name;					// of the script being run, for print()

	// print(*values) of the scripts: to the log
	static PyObject* ui_print(PyObject*, PyObject* args)
	{
		std::string line;
		const Py_ssize_t n = PyTuple_Size(args);
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* s = PyObject_Str(PyTuple_GetItem(args, i));
			const char* c = s ? PyUnicode_AsUTF8AndSize(s, nullptr) : nullptr;
			if (!c)
			{
				Py_XDECREF(s);
				return nullptr;
			}
			line += (i ? " " : "") + std::string(c);
			Py_DECREF(s);
		}
		Logger::log("[" + g_name + "] " + line);
		return none();
	}

	static PyMethodDef g_methods[] = {
		{ "text", (PyCFunction)(void (*)(void))ui_text, METH_VARARGS | METH_KEYWORDS, "text(s, color=None): a paragraph; color as \"#RRGGBB\"" },
		{ "button", ui_button, METH_VARARGS, "button(label) -> True when clicked" },
		{ "slider", ui_slider, METH_VARARGS, "slider(label, value, low, high) -> the value" },
		{ "checkbox", ui_checkbox, METH_VARARGS, "checkbox(label, value) -> the value" },
		{ "combo", ui_combo, METH_VARARGS, "combo(label, index, items) -> the index chosen" },
		{ "input", ui_input, METH_VARARGS, "input(label, text) -> the text" },
		{ "progress", (PyCFunction)(void (*)(void))ui_progress, METH_VARARGS | METH_KEYWORDS, "progress(fraction, text=None)" },
		{ "plot", (PyCFunction)(void (*)(void))ui_plot, METH_VARARGS | METH_KEYWORDS, "plot(ys, xs=None, color=None, height=0.5)" },
		{ "same_line", ui_same_line, METH_NOARGS, "the next item on the same line" },
		{ "separator", ui_separator, METH_NOARGS, "a horizontal line" },
		{ "spacing", ui_spacing, METH_NOARGS, "some vertical space" },
		{ "time", ui_time, METH_NOARGS, "seconds of animation of the script (frozen while it is paused)" },
		{ "log", ui_print, METH_VARARGS, "log(*values): a line in the log of the application" },
		{ nullptr, nullptr, 0, nullptr }
	};

	static PyModuleDef g_module = { PyModuleDef_HEAD_INIT, "rondo_ui", "Controls of a Rondo slide", -1, g_methods };
	static PyObject* g_ui = nullptr;

	// ---- Scripts ----

	struct Script
	{
		std::string code;
		PyObject* globals = nullptr;
		PyObject* draw = nullptr;			// borrowed from globals
		std::string error;					// of the code; empty when it runs
		bool reported = false;				// the error went to the log
		double shift = 0.0;					// time spent paused
		double paused_since = -1.0;
		int record_limit = 0;				// > 0: the next draw is recorded
		std::vector<Step> steps;
	};
	static std::map<const void*, Script> g_scripts;
	static Script* g_current = nullptr;

	static double script_time()
	{
		const double now = ImGui::GetTime();
		if (!g_current)
			return now - g_start;
		return (g_current->paused_since >= 0.0 ? g_current->paused_since : now) - g_start - g_current->shift;
	}

	// The exception raised, as Python prints it
	static std::string exception_text()
	{
		PyObject* exc = PyErr_GetRaisedException();
		if (!exc)
			return "error";
		std::string text;
		PyObject* tb = PyImport_ImportModule("traceback");
		PyObject* lines = tb ? PyObject_CallMethod(tb, "format_exception", "O", exc) : nullptr;
		PyObject* empty = PyUnicode_FromString("");
		PyObject* joined = lines && empty ? PyUnicode_Join(empty, lines) : nullptr;
		const char* c = joined ? PyUnicode_AsUTF8AndSize(joined, nullptr) : nullptr;
		if (c)
			text = c;
		else
		{
			PyObject* s = PyObject_Str(exc);
			const char* m = s ? PyUnicode_AsUTF8AndSize(s, nullptr) : nullptr;
			text = m ? m : "error";
			Py_XDECREF(s);
		}
		Py_XDECREF(joined);
		Py_XDECREF(empty);
		Py_XDECREF(lines);
		Py_XDECREF(tb);
		Py_DECREF(exc);
		PyErr_Clear();
		return text;
	}

	// Helpers written in Python: the risk analysis on the syntax tree, and the recording of a call line by line
	static const char* g_tools_source = R"PY(
import ast, sys

SAFE = {'math', 'cmath', 'random', 'statistics', 'time', 'datetime', 'calendar', 'itertools', 'functools',
        'collections', 'fractions', 'decimal', 'colorsys', 'string', 're', 'json', 'bisect', 'heapq', 'operator',
        'dataclasses', 'enum', 'typing', 'textwrap', 'numbers', 'copy', 'rondo_ui'}
SYSTEM = {'os', 'sys', 'subprocess', 'shutil', 'socket', 'ctypes', 'pathlib', 'urllib', 'http', 'ftplib', 'smtplib',
          'requests', 'importlib', 'pickle', 'marshal', 'shelve', 'multiprocessing', 'threading', 'signal', 'winreg',
          '_winapi', 'msvcrt', 'nt', 'posix', 'tempfile', 'glob', 'io', 'builtins', 'code', 'codeop', 'runpy',
          'webbrowser', 'sqlite3', 'zipfile', 'tarfile', 'gzip', 'asyncio', 'select', 'ssl', 'pty', 'mmap', 'gc',
          'inspect', 'platform', 'fileinput', 'dbm', 'xmlrpc', 'telnetlib', 'urllib3', 'aiohttp', 'paramiko'}
FILES = {'open'}
CODE = {'exec', 'eval', 'compile', '__import__', 'breakpoint', 'input'}
DYNAMIC = {'getattr', 'setattr', 'delattr', 'globals', 'vars', 'locals', 'memoryview', 'type', 'object'}

def analyze(code):
    try:
        tree = ast.parse(code, '<script>')
    except SyntaxError as e:
        return [(e.lineno or 0, 2, 'syntax', e.msg)]
    found = []
    def module(line, name):
        root = name.split('.')[0]
        if root in SYSTEM:
            found.append((line, 2, 'module_system', name))
        elif root not in SAFE:
            found.append((line, 1, 'module_other', name))
    for node in ast.walk(tree):
        line = getattr(node, 'lineno', 0)
        if isinstance(node, ast.Import):
            for a in node.names:
                module(line, a.name)
        elif isinstance(node, ast.ImportFrom):
            module(line, node.module or '.')
        elif isinstance(node, ast.Name):
            if node.id in FILES:
                found.append((line, 2, 'call_files', node.id))
            elif node.id in CODE:
                found.append((line, 2, 'call_code', node.id))
            elif node.id in DYNAMIC:
                found.append((line, 1, 'call_dynamic', node.id))
            elif node.id.startswith('__') and node.id != '__name__':
                found.append((line, 2, 'dunder', node.id))
        elif isinstance(node, ast.Attribute) and node.attr.startswith('__'):
            found.append((line, 2, 'dunder', node.attr))
    found.sort()
    return found

def short(v):
    try:
        r = repr(v)
    except Exception:
        r = '?'
    return r if len(r) <= 120 else r[:117] + '...'

def shown(k, v):
    return not k.startswith('__') and not callable(v) and type(v).__name__ != 'module'

def record(fn, arg, limit):
    steps = []
    filename = fn.__code__.co_filename
    def tracer(frame, event, _):
        if frame.f_code.co_filename != filename:
            return None
        if event == 'line' and len(steps) < limit:
            g = frame.f_globals
            steps.append((frame.f_lineno, frame.f_code.co_name,
                          [(k, short(v)) for k, v in frame.f_locals.items() if shown(k, v)] if frame.f_locals is not g else [],
                          [(k, short(v)) for k, v in g.items() if shown(k, v)]))
        return tracer
    sys.settrace(tracer)
    try:
        fn(arg)
        error = None
    except BaseException:
        import traceback
        error = traceback.format_exc()
    finally:
        sys.settrace(None)
    return steps, error
)PY";
	static PyObject* g_tools = nullptr;			// globals of the helpers

	static bool tools(std::string& error)
	{
		if (g_tools)
			return true;
		if (!pyhost::initialize(error))
			return false;
		g_tools = PyDict_New();
		PyDict_SetItemString(g_tools, "__builtins__", PyEval_GetBuiltins());
		PyObject* exec = PyDict_GetItemString(PyEval_GetBuiltins(), "exec");		// borrowed
		PyObject* r = exec ? PyObject_CallFunction(exec, "sO", g_tools_source, g_tools) : nullptr;
		if (!r)
		{
			error = exception_text();
			Py_CLEAR(g_tools);
			return false;
		}
		Py_DECREF(r);
		return true;
	}

	static std::string to_string(PyObject* o)
	{
		const char* c = o ? PyUnicode_AsUTF8AndSize(o, nullptr) : nullptr;
		return c ? c : "";
	}

	// [(name, value)] as pairs
	static std::vector<std::pair<std::string, std::string>> pairs(PyObject* list)
	{
		std::vector<std::pair<std::string, std::string>> out;
		const Py_ssize_t n = list ? PyList_Size(list) : 0;
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* t = PyList_GetItem(list, i);
			out.emplace_back(to_string(PyTuple_GetItem(t, 0)), to_string(PyTuple_GetItem(t, 1)));
		}
		return out;
	}

	static bool load(Script& s, const std::string& name, const std::string& code)
	{
		Py_CLEAR(s.globals);
		s.draw = nullptr;
		s.code = code;
		s.error.clear();
		s.reported = false;
		if (!g_ui)
		{
			g_ui = PyModule_Create(&g_module);
			if (!g_ui)
				return s.error = exception_text(), false;
			PyDict_SetItemString(PyImport_GetModuleDict(), "rondo_ui", g_ui);
		}
		// a module of its own: exec(compile(code, "<script>", "exec"), globals), with print() to the log
		s.globals = PyDict_New();
		PyDict_SetItemString(s.globals, "__builtins__", PyEval_GetBuiltins());
		PyObject* module_name = PyUnicode_FromString("__slide__");
		PyDict_SetItemString(s.globals, "__name__", module_name);
		Py_XDECREF(module_name);
		PyDict_SetItemString(s.globals, "ui", g_ui);
		PyObject* log = PyObject_GetAttrString(g_ui, "log");
		if (log)
			PyDict_SetItemString(s.globals, "print", log);
		Py_XDECREF(log);
		PyObject* builtins = PyEval_GetBuiltins();									// borrowed
		PyObject* compile = PyDict_GetItemString(builtins, "compile");
		PyObject* exec = PyDict_GetItemString(builtins, "exec");
		PyObject* compiled = compile ? PyObject_CallFunction(compile, "sss", code.c_str(), "<script>", "exec") : nullptr;
		PyObject* r = compiled && exec ? PyObject_CallFunction(exec, "OO", compiled, s.globals) : nullptr;
		Py_XDECREF(compiled);
		if (!r)
			return s.error = exception_text(), false;
		Py_DECREF(r);
		s.draw = PyDict_GetItemString(s.globals, "draw");
		if (!s.draw || !PyCallable_Check(s.draw))
			return s.draw = nullptr, s.error = "The script defines no draw(ui) function.", false;
		Logger::log("Script " + name + ": loaded");
		return true;
	}

	// draw(ui) recorded line by line by the helpers; the steps are kept even when it fails
	static bool run_recorded(Script& s)
	{
		std::string error;
		if (!tools(error))
			return s.error = error, false;
		const int limit = s.record_limit;
		s.record_limit = 0;
		PyObject* fn = PyDict_GetItemString(g_tools, "record");						// borrowed
		PyObject* r = fn ? PyObject_CallFunction(fn, "OOi", s.draw, g_ui, limit) : nullptr;
		if (!r)
			return s.error = exception_text(), false;
		s.steps.clear();
		PyObject* list = PyTuple_GetItem(r, 0);
		const Py_ssize_t n = PyList_Size(list);
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* t = PyList_GetItem(list, i);
			Step step;
			step.line = (int)PyLong_AsLong(PyTuple_GetItem(t, 0));
			step.function = to_string(PyTuple_GetItem(t, 1));
			step.locals = pairs(PyTuple_GetItem(t, 2));
			step.globals = pairs(PyTuple_GetItem(t, 3));
			s.steps.push_back(std::move(step));
		}
		PyObject* failure = PyTuple_GetItem(r, 1);
		const bool ok = !PyUnicode_Check(failure);
		if (!ok)
			s.error = to_string(failure);
		Py_DECREF(r);
		PyErr_Clear();
		return ok;
	}

	bool draw(const void* key, const std::string& name, const std::string& code, std::string& error)
	{
		if (!pyhost::initialize(error))
			return false;
		if (g_start < 0.0)
			g_start = ImGui::GetTime();
		Script& s = g_scripts[key];
		if (!s.globals || s.code != code)
			load(s, name, code);
		g_name = name;
		g_current = &s;
		bool ok = s.error.empty();
		if (ok && s.record_limit > 0)
			ok = run_recorded(s);
		else if (ok)
		{
			PyObject* r = PyObject_CallFunctionObjArgs(s.draw, g_ui, nullptr);
			if (r)
				Py_DECREF(r);
			else
				s.error = exception_text(), ok = false;			// the code stays: the error shows until it changes
		}
		g_current = nullptr;
		if (ok)
			return true;
		if (!s.reported)
		{
			Logger::error("Script " + name + ":\n" + s.error);
			s.reported = true;
		}
		error = s.error;
		return false;
	}

	void forget(const void* key)
	{
		auto it = g_scripts.find(key);
		if (it == g_scripts.end())
			return;
		Py_CLEAR(it->second.globals);
		g_scripts.erase(it);
	}

	void forget_all()
	{
		if (!pyhost::initialized())
			return g_scripts.clear();
		for (auto& e : g_scripts)
			Py_CLEAR(e.second.globals);
		g_scripts.clear();
	}

	void clear()
	{
		forget_all();
		if (pyhost::initialized())
		{
			Py_CLEAR(g_ui);
			Py_CLEAR(g_tools);
		}
	}

	bool analyze(const std::string& code, std::vector<Finding>& findings, std::string& error)
	{
		findings.clear();
		if (!tools(error))
			return false;
		PyObject* fn = PyDict_GetItemString(g_tools, "analyze");					// borrowed
		PyObject* r = fn ? PyObject_CallFunction(fn, "s", code.c_str()) : nullptr;
		if (!r)
			return error = exception_text(), false;
		const Py_ssize_t n = PyList_Size(r);
		for (Py_ssize_t i = 0; i < n; i++)
		{
			PyObject* t = PyList_GetItem(r, i);
			Finding f;
			f.line = (int)PyLong_AsLong(PyTuple_GetItem(t, 0));
			f.level = (int)PyLong_AsLong(PyTuple_GetItem(t, 1));
			f.kind = to_string(PyTuple_GetItem(t, 2));
			f.detail = to_string(PyTuple_GetItem(t, 3));
			findings.push_back(std::move(f));
		}
		Py_DECREF(r);
		PyErr_Clear();
		return true;
	}

	void set_paused(const void* key, bool paused)
	{
		Script& s = g_scripts[key];
		const double now = ImGui::GetTime();
		if (paused && s.paused_since < 0.0)
			s.paused_since = now;
		else if (!paused && s.paused_since >= 0.0)
			s.shift += now - s.paused_since, s.paused_since = -1.0;
	}

	bool paused(const void* key)
	{
		auto it = g_scripts.find(key);
		return it != g_scripts.end() && it->second.paused_since >= 0.0;
	}

	void record(const void* key, int limit)
	{
		g_scripts[key].record_limit = limit;
	}

	bool recording(const void* key)
	{
		auto it = g_scripts.find(key);
		return it != g_scripts.end() && it->second.record_limit > 0;
	}

	const std::vector<Step>* steps(const void* key)
	{
		auto it = g_scripts.find(key);
		return it != g_scripts.end() && !it->second.steps.empty() ? &it->second.steps : nullptr;
	}
#endif

	int risk(const std::vector<Finding>& findings)
	{
		int level = -1;
		for (const Finding& f : findings)
			level = std::max(level, f.level);
		return level;
	}
}
