// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#ifndef VIEW_OPENING_H
#define VIEW_OPENING_H

// Effect that brings the whole talk on screen when the presentation starts. It moves the slides of a computed layout and
// the view for one frame: the presentation itself is never changed.

#include "model/presentation.h"
#include "view/camera.h"
#include "view/layout.h"

namespace view
{
	// The effect played: Auto becomes the one that suits the layout
	model::Opening resolved(model::Opening opening, model::LayoutKind layout);

	// Puts the slides, the links and their opacity where they are at `t` (0..1) of the effect. `rest` is the view of the
	// whole talk, `screen` the size of the screen in pixels.
	void open_layout(model::Opening opening, float t, Layout& layout, const View& rest, const ImVec2& screen);
	// The view at `t`, which ends on `rest`; `layout` has its slides at rest
	View open_view(model::Opening opening, float t, const Layout& layout, const View& rest, const ImVec2& screen);
}

#endif
