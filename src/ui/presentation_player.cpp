// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/presentation_player.h"
#include "view/layout.h"
#include "view/opening.h"
#include <algorithm>

namespace ui
{
	bool PresentationPlayer::neighbour(const model::Presentation& presentation, int current_slide, int current_widget, int dir, int& slide, int& widget) const
	{
		const int count = (int)presentation.slides.size();
		if (count == 0)
			return false;
		slide = current_slide;
		widget = current_widget;
		if (slide < 0 || slide >= count)
		{
			// first step: the first slide, or the last one going back
			slide = dir > 0 ? 0 : count - 1;
			widget = -1;
			while (presentation.slides[slide].hidden)
			{
				slide += dir;
				if (slide < 0 || slide >= count)
					return false;
			}
			return true;
		}
		// the hidden slides and the widgets that take no focus are not steps
		auto skip = [&](int s, int w) { return presentation.slides[s].hidden || w >= 0 && (!presentation.slides[s].widgets[w]->focusable || presentation.slides[s].widgets[w]->hidden); };
		int turns = 0;											// back to the other end: once, all may be hidden
		do
		{
			if (dir > 0)
			{
				if (widget + 1 < (int)presentation.slides[slide].widgets.size())
					widget++;
				else if (slide + 1 < count)
					slide++, widget = -1;
				else if (presentation.loop && turns++ == 0)
					slide = 0, widget = -1;
				else
					return false;								// end of the presentation
			}
			else
			{
				if (widget >= 0)
					widget--;									// back to the previous widget, or to the whole slide
				else if (slide > 0)
					slide--, widget = (int)presentation.slides[slide].widgets.size() - 1;
				else if (presentation.loop && turns++ == 0)
					slide = count - 1, widget = (int)presentation.slides[slide].widgets.size() - 1;
				else
					return false;
			}
		} while (skip(slide, widget));
		return true;
	}

	int PresentationPlayer::next_slide(const model::Presentation& presentation, int current, int dir, bool& at_end) const
	{
		at_end = false;
		const int count = (int)presentation.slides.size();
		int i = current < 0 || current >= count ? (dir > 0 ? -1 : count) : current;
		for (int k = 0; k < count; k++)
		{
			i += dir;
			if (presentation.loop && count > 0)
				i = (i + count) % count;
			if (i < 0 || i >= count)
			{
				at_end = true;
				return -1;
			}
			if (!presentation.slides[i].hidden)
				return i;
		}
		return -1;
	}

	model::Transition PresentationPlayer::transition_for(const model::Presentation& presentation, int slide, int widget)
	{
		// the transition of the step: of the widget, else of the slide, else of the presentation; none in creation mode
		const auto& widgets = presentation.slides[slide].widgets;
		model::Transition kind = widget >= 0 ? widgets[widget]->transition : model::Transition::Default;
		if (kind == model::Transition::Default)
			kind = presentation.slides[slide].transition;
		if (kind == model::Transition::Default)
			kind = presentation.transition;
		return kind;
	}

	int PresentationPlayer::recorded_slide(const model::Presentation& presentation, const model::Recording& recording, int slide)
	{
		const auto& slides = presentation.slides;
		if (slide < 0 || slide >= (int)recording.slides.size())
			return slide;
		const std::string& title = recording.slides[slide];
		if (title.empty() || (slide < (int)slides.size() && slides[slide].title == title))
			return slide;
		for (int i = 0; i < (int)slides.size(); i++)
			if (slides[i].title == title)
				return i;
		return slide;
	}

	void PresentationPlayer::begin_opening(const model::Presentation& presentation)
	{
		_opening = OpeningState();
		_opening.kind = view::resolved(presentation.opening, presentation.layout);
		_opening.duration = presentation.opening_duration;
		_transition.kind = model::Transition::Fly;
	}

	float PresentationPlayer::opening_progress(double now) const
	{
		if (_opening.start < 0.0)
			return _opening.from;
		const double t = std::clamp((now - _opening.start) / std::max(_opening.duration, 1e-3), 0.0, 1.0);
		return _opening.from + (1.0f - _opening.from) * (float)t;
	}

	void PresentationPlayer::end_opening(double now, double animation_duration)
	{
		const float t = opening_progress(now);
		_opening.holds_view = false;
		_opening.duration = std::min(_opening.duration * (1.0 - t), animation_duration * 0.7);
		_opening.from = t;
		_opening.start = now;
	}

}
