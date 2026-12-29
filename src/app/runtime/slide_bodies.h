// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The widgets of a slide as rigid bodies, during the talk: they fall, collide and rest on the edge of the slide.
// Their frames do not change: Widget::moved tells where they are.

#pragma once
#include <map>
#include <memory>

namespace model
{
	class Presentation;
	struct Slide;
}

namespace ui
{
	class SlideBodies
	{
	public:
		SlideBodies();
		~SlideBodies();
		// `width` and `height`: of the slide, in its units; `disc`: its edge is round. The bodies wait for the end of the arrival
		// (`settled`), which also puts back those of the slide which was left. `slide` -1: none
		void run(model::Presentation& presentation, int slide, float width, float height, bool disc, bool settled, int steps, double dt);
		// Every widget back at its frame
		void clear(model::Presentation& presentation);

	private:
		struct Scene;
		void release(model::Presentation& presentation, int slide);
		std::map<int, std::unique_ptr<Scene>> _scenes;		// by slide: the present one, and the one being left
	};
}
