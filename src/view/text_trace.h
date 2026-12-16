// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Notes the texts as they are drawn, with their place on the page: the PDF export writes them again, unseen, over the picture.

#pragma once
#ifndef _TEXT_TRACE_H
#define _TEXT_TRACE_H

#include "imgui.h"
#include <string>
#include <vector>

namespace view
{
	struct TracedText
	{
		std::string text;							// UTF-8, on one line
		ImVec2 base;								// left end of its baseline, pixels from the top left corner of the page
		float size = 0.0f, width = 0.0f;			// pixels
		float angle = 0.0f;							// radians, clockwise
		std::vector<float> advances;				// width of each character, for a size of 1
	};

	// While one exists, the texts drawn by the renderer go to it
	class TextTrace
	{
	public:
		TextTrace();
		~TextTrace();
		TextTrace(const TextTrace&) = delete;
		TextTrace& operator=(const TextTrace&) = delete;
		std::vector<TracedText> texts;

		static TextTrace* current();
		// The texts noted since `first` turned around `c`, as their vertices
		void turn(size_t first, const ImVec2& c, float angle);
		// Forgets the texts whose middle is under the convex quad `q`, drawn over them
		void cover(const ImVec2 q[4]);

	private:
		TextTrace* _previous;
	};

	// Nothing is noted while one exists: for what is drawn a second time
	class TextTracePause
	{
	public:
		TextTracePause();
		~TextTracePause();
		TextTracePause(const TextTracePause&) = delete;
		TextTracePause& operator=(const TextTracePause&) = delete;

	private:
		TextTrace* _paused;
	};

	// Notes a text drawn from `pos` (top left corner) if a trace exists and if `clip` shows it
	void trace_text(ImFont* font, float px, const ImVec2& pos, const char* b, const char* e, const ImVec4& clip);
}

#endif
