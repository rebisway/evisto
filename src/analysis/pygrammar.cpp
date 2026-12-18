// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Grammar engine written in Python: loading of Python (stable ABI) and calls to grammar_engine.bridge

#include "analysis/pygrammar.h"
#include "common/portable.h"
#include "common/json.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include <cstdlib>
#include <filesystem>

#ifdef _WIN32
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	include <windows.h>
#endif

#include "script/pyhost.h"
#include "script/python_api.h"

namespace fs = std::filesystem;
namespace platform = imgui_app::platform;

namespace pygrammar
{
	static std::string g_error;

	static bool fail(const std::string& message)
	{
		g_error = message;
		Logger::warning(message);
		return false;
	}

	std::string last_error()
	{
		return g_error;
	}

#ifndef EVISTO_PYTHON
	bool installed()
	{
		return false;
	}

	bool available(const std::function<bool(const std::string&)>&)
	{
		g_error = "Built without Python";
		return false;
	}

	std::string check(const std::string&, const std::string&, const std::string&, const std::string&)
	{
		return "";
	}

	void finalize() {}
#else
	static bool g_tried = false;
	static PyObject* g_bridge = nullptr;
	static std::function<bool(const std::string&)> g_known;


	// The engine: the package itself beside the executable (flat), else a source tree of grammar-engine up the folders,
	// which holds the package in grammar_engine/
	static std::string engine_folder(bool& flat)
	{
		std::string dir = platform::executable_folder();
		for (int up = 0; up < 5; up++, dir = platform::combine(dir, ".."))
			for (const char* name : { "grammar-engine", "third/grammar-engine" })
			{
				const std::string c = platform::combine(dir, name);
				if (platform::exists(platform::combine(c, "bridge.py")))
				{
					flat = true;
					return c;
				}
				if (platform::exists(platform::combine(platform::combine(c, "grammar_engine"), "bridge.py")))
				{
					flat = false;
					return c;
				}
			}
		return "";
	}

	bool installed()
	{
		static const bool found = [] { bool flat = false; return !engine_folder(flat).empty(); }();
		return found;
	}

	static bool initialize()
	{
		std::string error;
		return pyhost::initialize(error) || fail(error);
	}

	static void insert_path(const std::string& folder)
	{
		PyObject* path = PySys_GetObject("path");			// borrowed
		PyObject* s = PyUnicode_FromString(folder.c_str());
		if (path && s)
			PyList_Insert(path, 0, s);
		Py_XDECREF(s);
	}

	// Loads a flat folder as the package grammar_engine (its __init__.py makes the spec)
	static bool load_flat(const std::string& folder)
	{
		bool loaded = false;
		PyObject* util = PyImport_ImportModule("importlib.util");
		PyObject* spec = util ? PyObject_CallMethod(util, "spec_from_file_location", "ss", "grammar_engine", platform::combine(folder, "__init__.py").c_str()) : nullptr;
		PyObject* module = spec ? PyObject_CallMethod(util, "module_from_spec", "O", spec) : nullptr;
		if (module && PyDict_SetItemString(PyImport_GetModuleDict(), "grammar_engine", module) == 0)
		{
			PyObject* loader = PyObject_GetAttrString(spec, "loader");
			PyObject* r = loader ? PyObject_CallMethod(loader, "exec_module", "O", module) : nullptr;
			loaded = r != nullptr;
			Py_XDECREF(r);
			Py_XDECREF(loader);
		}
		Py_XDECREF(module);
		Py_XDECREF(spec);
		Py_XDECREF(util);
		return loaded;
	}

	// known(word) seen from Python
	static PyObject* known_callback(PyObject*, PyObject* arg)
	{
		const char* w = PyUnicode_AsUTF8AndSize(arg, nullptr);
		return PyBool_FromLong(w && g_known && g_known(w) ? 1 : 0);
	}

	bool available(const std::function<bool(const std::string&)>& known)
	{
		g_known = known;
		if (g_bridge)
			return true;
		if (g_tried)
			return false;
		g_tried = true;
		bool flat = false;
		const std::string folder = engine_folder(flat);
		if (folder.empty())
			return fail("grammar-engine was not found");
		if (!initialize())
			return false;
		if (!flat)
			insert_path(folder);
		else if (!load_flat(folder))
		{
			PyErr_Clear();
			return fail("grammar_engine cannot be loaded");
		}
		g_bridge = PyImport_ImportModule("grammar_engine.bridge");
		if (!g_bridge)
		{
			PyErr_Print();
			PyErr_Clear();
			return fail("grammar_engine cannot be loaded");
		}
		// languages added by the user, and the spelling dictionary of the application
		const std::string user = platform::combine(portable::data_folder(), "grammar");
		platform::make_directories(user);
		PyObject* r = PyObject_CallMethod(g_bridge, "configure", "s", ("[" + json::quote(user) + "]").c_str());
		Py_XDECREF(r);
		static PyMethodDef def = { "known", known_callback, METH_O, nullptr };
		PyObject* fn = PyCFunction_New(&def, nullptr);
		r = PyObject_CallMethod(g_bridge, "set_known", "O", fn);
		Py_XDECREF(r);
		Py_XDECREF(fn);
		PyErr_Clear();
		Logger::log("Grammar engine: " + folder);
		return true;
	}

	std::string check(const std::string& language, const std::string& ui, const std::string& ignored, const std::string& text)
	{
		if (!g_bridge)
			return "";
		PyObject* r = PyObject_CallMethod(g_bridge, "check", "ssss", language.c_str(), ui.c_str(), ignored.c_str(), text.c_str());
		if (!r)
		{
			PyErr_Print();
			PyErr_Clear();
			return "";
		}
		Py_ssize_t n = 0;
		const char* s = PyUnicode_AsUTF8AndSize(r, &n);
		std::string out = s ? std::string(s, (size_t)n) : std::string();
		Py_DECREF(r);
		return out;
	}

	void finalize()
	{
		if (pyhost::initialized())
			Py_CLEAR(g_bridge);
	}
#endif
}
