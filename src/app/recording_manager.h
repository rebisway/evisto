// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/presentation.h"
#include "model/recording.h"
#include "devices/media/microphone.h"
#include "devices/media/player.h"
#include "view/camera.h"
#include <memory>

namespace ui
{
	enum class PlayOrder { None, Toggle, Next, Previous, Stop };

	// Recording, narration and playback state.
	class RecordingManager
	{
	public:
		model::Recording recording;				// of the presentation, saved beside it; not part of the undo history
		bool recording_now = false;
		double record_start = 0.0;
		double recorded_mouse = -1.0, recorded_view = -1.0;	// time of their last event
		bool mouse_waits = false;					// moved since
		ImVec2 mouse_at{ 0.0f, 0.0f };				// of the user, even when the playback moves another one
		bool mouse_known = false;
		std::vector<int> recorded_keys;			// down, with their press recorded
		view::View last_view;						// the one recorded last
		bool view_set = false;						// changed by a step, recorded as such
		ImGuiID input_hook = 0, drawn_hook = 0;
		ImU32 record_id = 0;						// last event of the queue recorded
		bool show_recorder = false;
		media::Microphone microphone;
		std::vector<media::MicrophoneInfo> microphones;
		bool microphones_known = false;
		bool recorder_seen = false;				// its window was drawn at the last frame
		std::string voice_path;					// of the file being recorded
		bool dubbing = false;						// the talk plays for the one who speaks
		std::unique_ptr<media::Player> voice;
		bool voice_failed = false;
		double voice_moved = 0.0;					// when the player was last sent to another place
		size_t step_edited = 0;
		model::Recording before_cut;				// the recording as it was before the last cut; empty: nothing to take back
		double step_seconds = -1.0;				// new duration of that step; negative = none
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
		PlaybackState playback;
		void begin(const model::Presentation& presentation, double now);
		void add_event(model::RecordedEvent event, double now);
		static int recorded_slide(const model::Presentation& presentation, const model::Recording& recording, int slide);
		static model::Recording automatic_recording(const model::Presentation& presentation);
	};
}
