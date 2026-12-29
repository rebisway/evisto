// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/pyui_saves.h"

#ifdef EVISTO_PYTHON
#include "script/python_values.h"
#include "script/saves.h"
#include <string>

namespace pyscript
{
	namespace
	{
		// The folder, with an exception when there is none or when the name is refused
		bool find(const char* name, std::string& folder)
		{
			folder = saves::folder();
			std::string why = name ? saves::refusal(name) : std::string();
			if (folder.empty())
				why = "save the presentation first: what its scripts save goes with it";
			if (!why.empty())
				value_error(why.c_str());
			return why.empty();
		}

		// None is 0, any other number starts from 1
		bool read_version(PyObject* o, int& out)
		{
			if (!o || is_none(o))
				return true;
			out = (int)PyLong_AsLong(o);
			if (!PyErr_Occurred() && out < 1)
				value_error("a version is a number, from 1");
			return !PyErr_Occurred();
		}

		PyObject* save(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "name", "value", "version", "label", "keep", nullptr };
			const char *name, *label = "";
			PyObject *value, *version_obj = nullptr;
			int version = 0, keep = 0;
			std::string folder;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "sO|Osi", (char**)keywords, &name, &value, &version_obj, &label, &keep)
				|| !read_version(version_obj, version) || !find(name, folder))
				return nullptr;
			PyObject* text = json_call("dumps", value);
			const char* json = text ? PyUnicode_AsUTF8AndSize(text, nullptr) : nullptr;
			version = json ? saves::save(folder, name, json, version, label, keep) : 0;
			Py_XDECREF(text);
			if (!json)
				return nullptr;
			return version ? PyLong_FromLong(version) : value_error("the save cannot be written: is the disk full or protected?");
		}

		PyObject* load(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "name", "version", "default", nullptr };
			const char* name;
			PyObject *version_obj = nullptr, *initial = nullptr;
			int version = 0;
			std::string folder, json;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|OO", (char**)keywords, &name, &version_obj, &initial) || !read_version(version_obj, version)
				|| !find(name, folder))
				return nullptr;
			if (!saves::load(folder, name, version, json))
			{
				if (!initial)
					return none();
				Py_INCREF(initial);
				return initial;
			}
			PyObject* text = PyUnicode_FromStringAndSize(json.data(), (Py_ssize_t)json.size());
			PyObject* value = text ? json_call("loads", text) : nullptr;
			Py_XDECREF(text);
			return value;
		}

		PyObject* list_saves(PyObject*, PyObject* args)
		{
			const char* name = nullptr;
			std::string folder;
			if (!PyArg_ParseTuple(args, "|z", &name) || !find(name, folder))
				return nullptr;
			PyObject* list = PyList_New(0);
			auto add = [&list](PyObject* item) {
				if (!item || (list && PyList_Append(list, item) < 0))
					Py_CLEAR(list);
				Py_XDECREF(item);
			};
			if (name)
				for (const saves::Version& v : saves::versions(folder, name))
					add(Py_BuildValue("{sisssd}", "version", v.number, "label", v.label.c_str(), "time", v.time));
			else
				for (const std::string& known : saves::names(folder))
					add(PyUnicode_FromString(known.c_str()));
			return list;
		}

		PyObject* delete_save(PyObject*, PyObject* args, PyObject* kwargs)
		{
			static const char* keywords[] = { "name", "version", nullptr };
			const char* name;
			PyObject* version_obj = nullptr;
			int version = 0;
			std::string folder;
			if (!PyArg_ParseTupleAndKeywords(args, kwargs, "s|O", (char**)keywords, &name, &version_obj) || !read_version(version_obj, version) || !find(name, folder))
				return nullptr;
			return PyBool_FromLong(saves::remove(folder, name, version));
		}
	}

	PyMethodDef* saves_methods()
	{
		static PyMethodDef methods[] = {
			{ "save", (PyCFunction)(void (*)(void))save, METH_VARARGS | METH_KEYWORDS, "save(name, value, version=None, label=\"\", keep=0) -> its version: numbers, texts, lists and dictionaries, apart from the presentation; version: the one to replace, a new one by default; keep: how many of the newest ones stay, 0 for all" },
			{ "load", (PyCFunction)(void (*)(void))load, METH_VARARGS | METH_KEYWORDS, "load(name, version=None, default=None) -> what was saved, the newest version by default" },
			{ "saves", list_saves, METH_VARARGS, "saves(name=None) -> [{\"version\", \"label\", \"time\"}, ...], or the names; time: seconds since 1970" },
			{ "delete_save", (PyCFunction)(void (*)(void))delete_save, METH_VARARGS | METH_KEYWORDS, "delete_save(name, version=None) -> bool: a version, or all of them" },
			{ nullptr, nullptr, 0, nullptr }
		};
		return methods;
	}
}
#endif
