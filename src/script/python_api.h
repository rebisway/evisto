// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Python.h for the stable ABI of Python 3.12, without the debug library of a debug build

#pragma once

#ifdef EVISTO_PYTHON
#	ifdef _DEBUG
#		undef _DEBUG
#		define EVISTO_RESTORE_DEBUG
#	endif
#	ifndef Py_LIMITED_API
#		define Py_LIMITED_API 0x030C0000
#	endif
#	ifndef PY_SSIZE_T_CLEAN
#		define PY_SSIZE_T_CLEAN			// the "#" of the formats take a Py_ssize_t; refused at run time without it
#	endif
#	include <Python.h>
#	ifdef EVISTO_RESTORE_DEBUG
#		define _DEBUG
#		undef EVISTO_RESTORE_DEBUG
#	endif
#endif
