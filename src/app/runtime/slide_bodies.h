// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The widgets of a slide as rigid bodies, during the talk: they fall, collide and rest on the edge of the slide.
// Their frames do not change: the view asks for the places.

#pragma once
#include "model/widget.h"
#include <map>
#include <memory>
#include <optional>

namespace model
{
	struct Slide;
}

namespace ui
{
	class SlideBodies
	{
	public:
		SlideBodies();
		~SlideBodies();
		// `size`: of the slide, in its units; `disc`: its edge is round. The bodies wait for the end of the arrival (`settled`), which
		// also puts back those of the slide which was left. Null: no slide
		void run(const model::Slide* slide, float width, float height, bool disc, bool settled, int steps, double dt);
		void clear();
		// Where a widget is now, if it moves
		struct Place { model::Rect frame; float angle = 0.0f; };
		std::optional<Place> place(const model::Widget& widget) const;

	private:
		struct Scene;
		const model::Slide* _slide = nullptr;
		std::map<const model::Slide*, std::unique_ptr<Scene>> _scenes;	// the present one, and the one being left
	};
}
