// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the slide being edited

#pragma once
#include "editor/panels/panel_host.h"
#include "editor/prose_field.h"
#include <string>

namespace view
{
	struct Layout;
}

namespace ui
{
	struct Preferences;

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

	class SlidePanel
	{
	public:
		SlidePanel(PanelHost& panels, SlideHost& slides, Preferences& prefs, analysis::Checker& checker)
			: _panels(panels), _slides(slides), _prefs(prefs), _checker(checker) {}
		void draw(model::Slide& slide, const view::Layout& layout);

		ProseField notes;

	private:
		PanelHost& _panels;
		SlideHost& _slides;
		Preferences& _prefs;
		analysis::Checker& _checker;
	};
}
