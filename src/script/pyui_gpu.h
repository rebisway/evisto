// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The computations of the graphics card for the scripts: the same functions in ui and in io

#pragma once

#ifdef EVISTO_PYTHON
#include "script/python_api.h"

namespace pyscript
{
	PyMethodDef* gpu_methods();
	// Gives them to step(io) and to the physics, which know nothing of the graphics card
	void share_gpu();
}
#endif
