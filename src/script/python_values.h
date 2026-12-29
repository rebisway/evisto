// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Values between Python and C++, for every module given to the scripts

#pragma once

#ifdef EVISTO_PYTHON
#include "script/python_api.h"
#include <cstddef>
#include <vector>

namespace pyscript
{
	// None without Py_None: python3.dll is delay loaded, which allows functions only, not data
	PyObject* none();
	bool is_none(PyObject* o);
	// Raises ValueError; always null
	PyObject* value_error(const char* message);
	// The numbers of any iterable; false with a Python exception
	bool read_numbers(PyObject* seq, std::vector<double>& out);
	// The same into `out`, from `least` to `most` of them
	bool read_floats_into(PyObject* sequence, float* out, size_t least, size_t most);
	// A contiguous buffer of 32-bit floats (array("f"), bytes, NumPy); false with a Python exception, which `why` explains.
	// Its size is a multiple of `group` floats
	bool read_float_buffer(PyObject* buffer, std::vector<float>& out, size_t group, const char* why);
	// An array("f") of these numbers
	PyObject* float_array(const float* values, size_t count);
	// "dumps" or "loads" of the module json; null with a Python exception
	PyObject* json_call(const char* function, PyObject* argument);
}
#endif
