// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the slide being edited

#pragma once
#include "editor/prose_field.h"

namespace analysis
{
	class Checker;
}

namespace model
{
	struct Slide;
}

namespace view
{
	struct Layout;
}

namespace ui
{
	class PanelHost;
	class SlideHost;
	struct Preferences;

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
