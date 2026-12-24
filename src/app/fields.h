// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Fields used by several panels of properties (defined in app_editor.cpp). Each returns true when its value has changed.

#pragma once
#ifndef _FIELDS_H
#define _FIELDS_H

#include "editor/panels/rows.h"
#include "imgui.h"
#include <cstdint>
#include <string>

namespace model { class Fields; }

namespace ui
{
	// Channel picker, with constants displayed separately from the other channels.
	bool channel_picker(const model::Fields& fields, std::string& channel);
	// Read-only path with a browse button at the right edge of its row.
	bool path_button(const char* id, const std::string& path);
}

#endif
