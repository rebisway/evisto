// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A slide of the library of slides, or the picture of a widget: a slide with the look of the presentation

#pragma once
#include "model/presentation.h"
#include "view/layout.h"
#include <string>

namespace ui
{
	struct SlideModel
	{
		std::string name;
		bool own = false;							// made by the user, else delivered
		model::Presentation look;					// its slide, with the look of this presentation
		view::Layout layout;
	};
}
