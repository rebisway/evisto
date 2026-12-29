// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "script/python_values.h"

#ifdef EVISTO_PYTHON
#include <cstring>

namespace pyscript
{
	PyObject* none()
	{
		return Py_BuildValue("");
	}

	bool is_none(PyObject* o)
	{
		PyObject* n = none();
		const bool same = o == n;
		Py_XDECREF(n);
		return same;
	}

	// PyExc_ValueError is data of the delay-loaded library: out of reach
	PyObject* value_error(const char* message)
	{
		if (PyObject* builtins = PyImport_ImportModule("builtins"))
		{
			if (PyObject* type = PyObject_GetAttrString(builtins, "ValueError"))
			{
				PyErr_SetString(type, message);
				Py_DECREF(type);
			}
			Py_DECREF(builtins);
		}
		return nullptr;
	}

	bool read_numbers(PyObject* seq, std::vector<double>& out)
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

	bool read_floats_into(PyObject* sequence, float* out, size_t least, size_t most)
	{
		std::vector<double> values;
		if (!read_numbers(sequence, values))
			return false;
		if (values.size() < least || values.size() > most)
		{
			value_error("wrong number of values");
			return false;
		}
		for (size_t i = 0; i < values.size(); i++)
			out[i] = (float)values[i];
		return true;
	}

	PyObject* float_array(const float* values, size_t count)
	{
		PyObject* module = PyImport_ImportModule("array");
		PyObject* bytes = module ? PyBytes_FromStringAndSize((const char*)values, (Py_ssize_t)(count * sizeof(float))) : nullptr;
		PyObject* made = bytes ? PyObject_CallMethod(module, "array", "sO", "f", bytes) : nullptr;
		Py_XDECREF(bytes);
		Py_XDECREF(module);
		return made;
	}

	bool read_float_buffer(PyObject* buffer, std::vector<float>& out, size_t group, const char* why)
	{
		Py_buffer data{};
		if (PyObject_GetBuffer(buffer, &data, PyBUF_CONTIG_RO | PyBUF_FORMAT) < 0)
			return false;
		const char format = data.format && *data.format ? data.format[std::strlen(data.format) - 1] : 'B';
		const bool ok = (format == 'f' || data.itemsize == 1) && data.len % (Py_ssize_t)(group * sizeof(float)) == 0;
		if (ok)
		{
			out.resize((size_t)data.len / sizeof(float));
			if (!out.empty())
				std::memcpy(out.data(), data.buf, (size_t)data.len);
		}
		PyBuffer_Release(&data);
		if (!ok)
			value_error(why);
		return ok;
	}

	PyObject* json_call(const char* function, PyObject* argument)
	{
		PyObject* module = PyImport_ImportModule("json");
		PyObject* r = module && argument ? PyObject_CallMethod(module, function, "O", argument) : nullptr;
		Py_XDECREF(module);
		return r;
	}
}
#endif
