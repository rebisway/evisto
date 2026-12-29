// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Rehearsal: the talk is timed slide by slide, the times are kept with the presentation and guide the next talks

#pragma once
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace model { class Presentation; }

namespace ui
{
	std::string duration_text(double seconds);		// m:ss, or h:mm:ss

	class Rehearsal
	{
	public:
		// What the window asks of the application
		struct Actions
		{
			std::function<void(int slide)> go_to;
			std::function<void()> start;
			std::function<void()> touch;			// the presentation changed
		};
		bool show = false;							// the window of the times
		void start(size_t slides);
		// Once a frame: the time since the last one goes to the slide that was shown
		void tick(int slide, bool presenting);
		// Keeps the times with the slides and shows them; false when no rehearsal runs
		bool finish(model::Presentation& presentation, int slide);
		// Time on the current slide against its rehearsal, and how far ahead or behind the rehearsed talk is
		void draw_pace(const model::Presentation& presentation, int slide, double talk_start) const;
		void draw(model::Presentation& presentation, int slide, const Actions& actions);

	private:
		bool _running = false;
		std::vector<double> _times;					// seconds per slide of the rehearsal under way
		int _slide = -1;							// slide shown at the last frame
		double _since = 0.0;						// glfwGetTime() of the last frame
		double _slide_since = 0.0;					// and when the current slide of the talk was reached
	};
}
