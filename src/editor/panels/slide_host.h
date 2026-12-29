// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the panel of a slide asks of the application

#pragma once
#include <string>

namespace model
{
	struct Slide;
}

namespace ui
{
	// What this panel asks of the application besides the other panels
	class SlideHost
	{
	public:
		virtual ~SlideHost() = default;
		virtual bool property_section(const char* label, bool& open) = 0;	// a foldable part of the panel
		virtual void lock_rows(bool& visible, bool& locked) = 0;
		virtual bool slide_place_rows(model::Slide& slide) = 0;				// level, angle and scale
		virtual bool opens_row(std::string& target) = 0;					// the presentation it leads to
		virtual bool join_rows(model::Slide& slide) = 0;					// the links to other slides
		virtual bool steps_rows(model::Slide& slide) = 0;					// order of its steps in the talk
	};
}
