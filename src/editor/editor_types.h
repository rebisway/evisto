// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

namespace ui
{
	struct EditorBox { float lo[2], hi[2]; };
	enum class EditorOrder { Front, Forward, Backward, Back };
	enum class EditorAlign { Left, Center, Right, Top, Middle, Bottom, SpreadH, SpreadV };
}
