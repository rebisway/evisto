// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/recording_manager.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cctype>
#include <ctime>

namespace ui
{
	void RecordingManager::add_event(model::RecordedEvent e, double now)
	{
		e.time = now - record_start;
		recording.events.push_back(std::move(e));
	}

	void RecordingManager::begin(const model::Presentation& _presentation, double now_seconds)
	{
		recording = model::Recording();
		before_cut = model::Recording();
		recording.data = _presentation.script_data;
		for (const model::Slide& s : _presentation.slides)
			recording.slides.push_back(s.title);
		const std::time_t now = std::time(nullptr);
		std::tm local{};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif
		char date[32];
		std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M", &local);
		recording.date = date;
		record_start = now_seconds;
		recorded_mouse = recorded_view = -1.0;
		recorded_keys.clear();
		view_set = true;
		recording_now = true;
	}

	// A talk made from the content alone: each slide stays as long as its text takes to read, and its widgets that appear
	// one after another take a share of that time
	model::Recording RecordingManager::automatic_recording(const model::Presentation& p)
	{
		using Event = model::RecordedEvent;
		model::Recording r;
		auto add = [&](double time, Event::Kind kind, int slide, int widget) {
			Event e;
			e.time = time, e.kind = kind, e.a = slide, e.b = widget;
			r.events.push_back(e);
		};
		for (const model::Slide& s : p.slides)
			r.slides.push_back(s.title);
		double t = 0.0;
		add(t, Event::Overview, -1, -1);
		t += p.opening != model::Opening::None ? p.opening_duration + 1.0 : 1.5;
		for (int i = 0; i < (int)p.slides.size(); i++)
		{
			const model::Slide& s = p.slides[i];
			if (!s.visible)
				continue;
			int words = 0;
			auto count = [&](const std::string& text) {
				bool inside = false;
				for (char c : text)
				{
					const bool letter = std::isalnum((unsigned char)c) || (unsigned char)c >= 0x80;
					words += letter && !inside;
					inside = letter;
				}
			};
			count(s.title);
			std::vector<int> steps;						// widgets that come into view on their own step
			for (int w : s.step_order())
			{
				const model::Widget& widget = *s.widgets[w];
				if (widget.type() == model::WidgetType::Text)
					count(static_cast<const model::TextWidget&>(widget).markdown);
				if (widget.appear != model::Appear::None && widget.focusable && widget.visible)
					steps.push_back(w);
			}
			const double total = std::max(std::clamp(2.5 + 0.25 * words, 3.0, 12.0), 1.5 * (double)(steps.size() + 1));
			const double intro = steps.empty() ? total : std::min(2.0, total / (double)(steps.size() + 1));
			add(t, Event::Step, i, -1);
			t += intro;
			for (int w : steps)
			{
				add(t, Event::Step, i, w);
				t += (total - intro) / (double)steps.size();
			}
		}
		r.duration = t + 1.0;
		return r;
	}


	int RecordingManager::recorded_slide(const model::Presentation& presentation, const model::Recording& recording, int slide)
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
}
