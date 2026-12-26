// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Precompiled header of the Visual Studio projects, force-included in the sources of src\ (evisto.props).
// Only headers which rarely change: any change to one of them compiles everything again.
// Sources still include what they use: the CMake build does not read this file.

#pragma once
#include "common/json.h"
#include "imgui.h"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>
