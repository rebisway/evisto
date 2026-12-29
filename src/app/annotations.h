// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Annotations during a talk: a pen, a highlighter and an eraser, with a small bar to choose them. The strokes belong to the
// plane of the slides, so they stay where they were drawn when the view moves, and are not saved with the presentation;
// one action keeps them as free shapes of their slides.

#pragma once
#include "imgui.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace model
{
	class Presentation;
	struct RecordedEvent;
}
namespace view
{
	class Camera;
	struct Layout;
}

namespace ui
{
	class CameraController;
	class RecordingManager;

	class Annotations
	{
	public:
		enum class Ink { Off, Pen, Highlighter, Eraser };
		// What the annotations ask of the application
		struct Actions
		{
			std::function<void(const model::RecordedEvent&)> add_event;	// of the recording
			std::function<void()> touch;			// the presentation changed
			std::function<void(const std::string&)> status;
		};
		Annotations(model::Presentation& presentation, CameraController& camera_controller, RecordingManager& recording, const bool& presenting, Actions actions);
		bool available() const;
		Ink ink() const { return _ink; }
		void set(Ink ink);
		void toggle(Ink ink) { set(_ink == ink ? Ink::Off : ink); }
		void put_away();							// by Escape
		bool just_put_away() const;					// in this frame: the key is not for something else
		void clear();								// the strokes
		void reset();								// and the tool
		void play(const model::RecordedEvent& e);
		bool input();
		// `keyboard_taken`: some of the letters play the notes of a piano
		void draw_bar(bool keyboard_taken);
		void draw(ImDrawList* dl, const view::Camera& cam) const;

	private:
		struct Stroke
		{
			std::vector<ImVec2> points;				// world
			uint32_t color = 0xFF3B30FF;
			float width = 4.0f;						// world units
			bool highlighter = false;
		};
		void record(int op, int b = 0, const ImVec2& at = {}, float size = 0.0f, const std::string& color = {});
		void keep();

		model::Presentation& _presentation;
		CameraController& _camera_controller;
		view::Camera& _camera;
		view::Layout& _layout;
		RecordingManager& _recording;
		const bool& _presenting;
		Actions _actions;
		Ink _ink = Ink::Off;
		uint32_t _ink_color = 0xFF3B30FF;
		float _ink_width = 4.0f;					// pixels of the pen at the time of the stroke
		std::vector<Stroke> _strokes;
		Stroke _current;							// the stroke being drawn
		bool _inking = false;						// the button is down on a stroke
		ImVec2 _ink_last{ 0.0f, 0.0f };				// mouse at the last frame of the eraser
		int _away_frame = -1;						// frame in which Escape put the tool away
	};
}
