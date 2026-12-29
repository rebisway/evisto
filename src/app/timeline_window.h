// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Timeline of the appearances of a slide: when each widget comes into view after its step, and how long it takes

#pragma once
#include <functional>
#include <string>

namespace model
{
	struct Slide;
	class Widget;
}

namespace ui
{
	class TimelineWindow
	{
	public:
		// What the window asks of the application; the widgets are named by their index in the slide
		struct Actions
		{
			std::function<double()> clock;			// time of the appearances
			std::function<std::string(const model::Widget&)> label;
			std::function<void(int)> go_to;
			std::function<bool(int)> locked;
			std::function<void()> touch;			// the presentation changed
		};
		bool show = false;
		// `shown`: null when no slide is current; `current`: its selected widget, -1 for none
		void draw(model::Slide* shown, int current, const Actions& actions);

	private:
		float _span = 0.0f, _grab = 0.0f;			// seconds shown; value of the bar when it was taken
	};
}
