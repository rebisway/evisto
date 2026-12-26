// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A talk as it was given: the steps and the moves of the view with their time, and what the mouse and the keys did in the
// scripts. Nothing depends on the size of the window: places are those of the world of the slides.

#pragma once
#ifndef _RECORDING_H
#define _RECORDING_H

#include <string>
#include <vector>

namespace model
{
	struct RecordedEvent
	{
		enum Kind
		{
			Step,									// a: slide, b: widget (-1: the whole slide)
			Overview,
			View,									// x, y: centre, size: world units along the short side of the view, angle: radians
			Media,									// a: slide, b: widget, played or paused by a click
			Mouse,									// x, y
			Button,									// a: button, b: down
			Wheel,									// x, y: notches
			Key,									// key: name given by ImGui, b: down
			Text,									// a: code point
			Ink										// a: what the pen did (InkOp), b, x, y, size and key: its values
		};
		// The annotations of the talk, replayed as they were drawn
		enum InkOp
		{
			InkTool,								// b: the tool (0 none, pen, highlighter, eraser)
			InkBegin,								// x, y: first point, size: width (world units), b: highlighter, key: colour "RRGGBBAA"
			InkPoint,								// x, y
			InkEnd,
			InkErase,								// b: index of the stroke taken away
			InkUndo,
			InkClear
		};
		double time = 0.0;							// seconds from the start
		Kind kind = Step;
		int a = 0, b = 0;
		float x = 0.0f, y = 0.0f, size = 0.0f, angle = 0.0f;
		std::string key;
		bool whole = false;							// of a step: the widget came with its whole slide in view
		double voice = -1.0;						// of a step: where it starts in the narration; -1: nothing is said

		bool is_step() const { return kind == Step || kind == Overview; }
		bool is_move() const { return is_step() || kind == View; }
	};

	class Recording
	{
	public:
		static constexpr const char* file_name = "recording.json";	// beside the one of the presentation
		static constexpr const char* voice_name = "narration.m4a";

		std::vector<RecordedEvent> events;			// by time; the first one is the whole view
		double duration = 0.0;
		std::string date;							// local, "2026-12-31 18:30"
		std::string data;							// ui.data of the scripts when it started, as JSON
		double voice_duration = 0.0;				// seconds of narration, 0 for none
		std::string voice_file;						// absolute path, a temporary one until it is saved
		std::vector<std::string> slides;			// titles at that moment: a slide moved since is found again

		bool empty() const { return events.empty(); }
		// Time of the step that follows the event `index`, or the end
		double step_end(size_t index) const;
		// Place in the narration at a time of the talk, -1 when nothing is said. A step made shorter cuts what was said at its
		// end, a longer one ends in silence.
		double voice_at(double time) const;
		// Takes a narration spoken along with the steps as they are now
		void set_voice(const std::string& file, double seconds);
		void remove_voice();
		// Gives a step another duration: what follows shifts, and what happens during the step is hurried only when it no
		// longer fits
		void set_step_duration(size_t index, double seconds);
		// Takes out the events [first, last), `first` being a step and `last` a step or the end; what follows comes earlier.
		// The strokes of the pen and the releases of keys and buttons are kept, so nothing stays held or half drawn.
		void cut(size_t first, size_t last);
		// Index of the step that follows the event `index`, or the number of events
		size_t next_step(size_t index) const;

		// Reads <folder>/recording.json; empty when there is none or it is damaged
		void load(const std::string& folder);
		// Writes it, or deletes it when the recording is empty
		bool save(const std::string& folder);
	};
}

#endif
