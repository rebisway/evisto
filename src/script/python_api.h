// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Python.h for the stable ABI of Python 3.12, without the debug library of a debug build.
// No "#" in the formats (Py_BuildValue, PyArg_Parse...): with these headers, more recent, Python 3.12 refuses it at run time.

#pragma once

#ifdef EVISTO_PYTHON
#	ifdef _DEBUG
#		undef _DEBUG
#		define EVISTO_RESTORE_DEBUG
#	endif
#	ifndef Py_LIMITED_API
#		define Py_LIMITED_API 0x030C0000
#	endif
#	include <Python.h>
#	ifdef EVISTO_RESTORE_DEBUG
#		define _DEBUG
#		undef EVISTO_RESTORE_DEBUG
#	endif
#endif
