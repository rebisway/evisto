// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Grammar engine written in Python: loading of Python (stable ABI) and calls to grammar_engine.bridge

#include "analysis/pygrammar.h"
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

#ifdef RONDO_PYTHON
#	ifdef _DEBUG
#		undef _DEBUG
#		define RONDO_RESTORE_DEBUG
#	endif
#	ifndef Py_LIMITED_API
#		define Py_LIMITED_API 0x030C0000
#	endif
#	include <Python.h>
#	ifdef RONDO_RESTORE_DEBUG
#		define _DEBUG
#	endif
#endif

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

#ifndef RONDO_PYTHON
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
	static bool g_initialized = false;
	static bool g_tried = false;
	static PyObject* g_bridge = nullptr;
	static std::function<bool(const std::string&)> g_known;

#ifdef _WIN32
	// The folder of a Python 3.12 or later: registry of the user then of the machine, else the PATH
	static std::wstring find_python_folder()
	{
		static const wchar_t* versions[] = { L"3.15", L"3.14", L"3.13", L"3.12" };
		static const HKEY roots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
		for (const wchar_t* v : versions)
			for (HKEY root : roots)
			{
				const std::wstring key = std::wstring(L"SOFTWARE\\Python\\PythonCore\\") + v + L"\\InstallPath";
				wchar_t buf[MAX_PATH] = {};
				DWORD size = sizeof(buf) - sizeof(wchar_t);
				if (RegGetValueW(root, key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS && buf[0])
				{
					std::error_code ec;
					if (fs::exists(fs::path(buf) / L"python3.dll", ec))
						return fs::path(buf).wstring();
				}
			}
		wchar_t found[MAX_PATH] = {};
		if (SearchPathW(nullptr, L"python3.dll", nullptr, MAX_PATH, found, nullptr))
			return fs::path(found).parent_path().wstring();
		return L"";
	}
#endif

	// The engine: the package itself beside the executable (flat), else a source tree of grammar-engine up the folders,
	// which holds the package in grammar_engine/
	static std::string engine_folder(bool& flat)
	{
		std::string dir = platform::executable_folder();
		for (int up = 0; up < 5; up++, dir = platform::combine(dir, ".."))
			for (const char* name : { "grammar-engine", "binote/grammar-engine" })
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

	// Python 3.12 or later, loaded the first time (on Windows python3.dll is delay loaded)
	static bool initialize()
	{
		if (g_initialized)
			return true;
		if (std::getenv("RONDO_NO_PYTHON"))
			return fail("Python is disabled (RONDO_NO_PYTHON)");
#ifdef _WIN32
		const std::wstring folder = find_python_folder();
		if (folder.empty())
			return fail("Python 3.12 or later was not found");
		SetDllDirectoryW(folder.c_str());
		_wputenv_s(L"PYTHONHOME", folder.c_str());
		_wputenv_s(L"PYTHONUTF8", L"1");
		if (!LoadLibraryW((fs::path(folder) / L"python3.dll").c_str()))
			return fail("python3.dll cannot be loaded");
#endif
		Py_Initialize();
		if (!Py_IsInitialized())
			return fail("Python failed to initialize");
		g_initialized = true;
		Logger::log(std::string("Python ") + Py_GetVersion());
		return true;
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
		const std::string user = platform::combine(platform::data_folder("Rondo"), "grammar");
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
		if (g_initialized)
		{
			Py_CLEAR(g_bridge);
			Py_Finalize();
		}
		g_initialized = false;
	}
#endif
}
