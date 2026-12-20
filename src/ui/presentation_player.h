// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/presentation.h"
#include "model/recording.h"
#include "view/camera.h"
#include "imgui_app_render.h"
#include <memory>
#include <string>
#include <vector>

namespace ui
{
	enum class PlayOrder { None, Toggle, Next, Previous, Stop };

	// Navigation and playback of a presentation. Actual drawing and input injection belong to the window.
	class PresentationPlayer
	{
	public:
		bool neighbour(const model::Presentation& presentation, int current_slide, int current_widget, int dir, int& slide, int& widget) const;
		int next_slide(const model::Presentation& presentation, int current, int dir, bool& at_end) const;
		static model::Transition transition_for(const model::Presentation& presentation, int slide, int widget);
		static int recorded_slide(const model::Presentation& presentation, const model::Recording& recording, int slide);
		void begin_opening(const model::Presentation& presentation);
		float opening_progress(double now) const;
		void end_opening(double now, double animation_duration);

		struct TransitionState
		{
			model::Transition kind = model::Transition::Fly;
			view::View from;
			double start = -1.0, duration = 0.0;
			bool forward = true;
			std::unique_ptr<imgui_app::render::Target> picture;
			int width = 0, height = 0;
		};
		struct OpeningState
		{
			model::Opening kind = model::Opening::None;
			double start = -1.0, duration = 0.0;
			float from = 0.0f;
			bool holds_view = true;
			view::View last;
		};
		struct PlaybackState
		{
			PlayOrder order = PlayOrder::None;
			bool playing = false, paused = false, call = false;
			double time = 0.0, clock = 0.0, moved = 0.0;
			size_t next = 0;
			std::vector<ImU32> ids;
			std::vector<size_t> moves;
			std::vector<int> held_buttons, held_keys;
			std::string data;
			bool kept_scripts_used = false;
		};
		TransitionState& transition() { return _transition; }
		const TransitionState& transition() const { return _transition; }
		OpeningState& opening() { return _opening; }
		const OpeningState& opening() const { return _opening; }
		PlaybackState& playback() { return _playback; }
		const PlaybackState& playback() const { return _playback; }

	private:
		TransitionState _transition;
		OpeningState _opening;
		PlaybackState _playback;
	};
}
