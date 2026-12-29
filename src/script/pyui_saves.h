// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// ui.save, ui.load, ui.saves and ui.delete_save, the same in io: what a script keeps between two sessions, by versions

#pragma once

#ifdef EVISTO_PYTHON
#include "script/python_api.h"

namespace pyscript
{
	PyMethodDef* saves_methods();
}
#endif
