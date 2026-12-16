// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Choice of the pace of the movements: ready-made curves, and the curve itself with its two handles to drag

#pragma once
#ifndef _CURVE_EDIT_H
#define _CURVE_EDIT_H

#include "common/curve.h"

namespace ui
{
	// Fills the current cell of the properties; returns true when the curve changed
	bool curve_edit(const char* id, Curve& curve);
}

#endif
