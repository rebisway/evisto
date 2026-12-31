// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

namespace pyscript
{
	// A script shows ui.message_box or ui.input_box this frame: a full-screen widget keeps its mask under it
	bool message_box_open();
	// The message of ui.toast, over the view until it expires
	void draw_toast();
}
