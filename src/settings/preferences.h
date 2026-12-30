// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Settings of the user, kept in preferences.json of the data folder

#pragma once
#ifndef _PREFERENCES_H
#define _PREFERENCES_H

#include "model/wire_mode.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ui
{
	// The main window when it was closed: its place once restored, and whether it was maximized. No width = never saved
	struct WindowPlacement
	{
		int x = 0, y = 0, width = 0, height = 0;
		bool maximized = false;
	};

	struct Preferences
	{
		static constexpr int max_recent = 10;

		std::string language;						// empty = language of the system
		float ui_font_size = 15.0f;					// pixels; applied at the next start
		uint32_t background = 0x16181DFF;			// 0xRRGGBBAA behind the wheel
		double animation_duration = 0.6;			// seconds of a camera move
		double zoom_step = 1.2;						// factor of one wheel notch or one +/- key
		double zoom_boost = 4.0;					// notches counted for one while Shift is held: fast zoom on large presentations
		int vote_port = 8765;
		// User name and password of each MQTT broker, by host:port: never written in a presentation
		struct Broker { std::string user, password; };
		std::map<std::string, Broker> brokers;						// of the page of the live votes, on the local network
		double slide_click_threshold = 400.0;		// pixels: a slide narrower than this on screen is framed whole on click
		double frame_margin = 0.05;					// fraction of the screen left around a framed slide or widget
		int png_width = 1920;						// pixels, width of an exported PNG image (16:9)
		double pointer_delay = 2.5;					// seconds without a move before the pointer is hidden during a talk; 0 = never
		bool playback_loop = false;					// a recorded talk starts again at its end
		int movie_height = 1080, movie_fps = 30;	// of the exported videos
		bool movie_vertical = false;				// 9:16 videos (height = the long side)
		bool movie_margins = true;					// vertical videos: keep the content out of the zones covered by the interfaces of social networks
		bool movie_auto = false;					// durations from the content instead of the recording
		std::string movie_music;					// sound file played under the video; empty = none
		bool record_voice = false;					// the microphone is recorded with a talk
		int audio_buffer = 0;						// of the audio devices, milliseconds; 0 = of the system
		std::string microphone;						// its id; empty = the one of the system
		std::string camera;							// its name; empty = the first one
		std::string graphics_card;					// its name, used at the next start; empty = the most capable one
		bool camera_auto = false;					// the camera starts with its slide, without a click
		bool playback_pointer = true;				// with the mouse as it moved
		float grid_step = 0.0f;						// creation mode: grid drawn and snapped to, in slide units; 0 = none
		bool snap_guides = true;					// creation mode: a moved widget snaps to the lines of the others
		double thumbnail_size = 56.0;				// pixels, of the slides in the panel of the creation mode; 0 = titles only
		bool presenter_screen = false;
		bool presenter_keys = true;					// the presenter screen recalls the keys of the talk
		bool presenter_timer = true, presenter_next = true, presenter_notes = true;	// parts of the presenter screen
		float presenter_split = 0.58f;				// width of the current position, when something stands beside it
		float presenter_notes_size = 1.5f;			// of the notes, in times the size of the interface
		int theme = 0;								// 0 dark, 1 medium, 2 light
		bool light() const { return theme == 2; }
		bool show_toolbar = true;
		model::WireMode show_wires = model::WireMode::Permanent;	// creation mode: channel wires
		double wire_fade_ms = 500.0;				// activity mode fade duration, milliseconds
		bool show_comments = true, show_done_comments = false;	// review comments on the slides, in creation mode
		std::string author;							// name signed under the comments
		bool welcome_done = false;					// the window of the first start was answered
		bool reopen_last = true;					// the last presentation opens at start, when none is given
		bool remote_control = false;				// an assistant or another program of the user may drive the window (remote/)
		int script_mode = 1;					// 0: no script runs, 1: allowed presentation by presentation, 2: all run
		bool splash = true;							// the animation shown at the start
		bool check_updates = true;					// at start, the latest release is asked to the page of the project
		bool log_docked = true;					// the log: a panel along the bottom of the window, or a free window
		float log_height = 220.0f;				// of the docked panel, pixels
		int wire_style = 0;						// curved, straight, right angles, around the widgets
		bool wire_flow = false;					// dots which run along a wire while its channel changes
		bool wire_labels = false;				// the name of the channel on each wire
		double panel_text = 80.0;				// text size of the log and the channels, percent of that of the interface
		bool channels_docked = true;			// the inspector of the channels, a tab of the same panel
		bool widget_docked = true;				// the properties of the widget: a panel along the right of the window, or a free window
		float widget_width = 400.0f;			// of the docked panel, pixels
		struct PropertySections
		{
			bool placement = true, behavior = true, parameters = true;
		};
		PropertySections widget_sections, slide_sections, presentation_sections;
		bool spell_check = true;					// red wavy underlines in the text fields
		bool grammar_check = true;					// blue wavy underlines
		std::string grammar_ignored;				// grammar rules turned off, separated by commas				// second window with the notes, next widget and timer
		WindowPlacement window;
		// Widgets of the library marked by the user and those added lately (most recent first), by their key in its window
		std::vector<std::string> widget_favorites, widget_recent;
		std::vector<std::string> recent;			// folders of the presentations opened lately, most recent first
		std::string last_document;				// presentation to reopen; empty after creating a new one
		// Scripts allowed for good: the SHA-256 of the scripts of a presentation, with its title and the date
		struct TrustedScripts
		{
			std::string hash, title, date;
		};
		std::vector<TrustedScripts> trusted_scripts;
		// Where the data files of the presentations came from, most recent first. Kept here and not in the presentation, which may be given
		// to others.
		static constexpr int max_sources = 100;
		std::vector<std::pair<std::string, std::string>> data_sources;	// presentation|file of its assets, path
		std::vector<std::string> writable_files;			// presentation|file which its File instruments may write
		void remember_source(const std::string& key, const std::string& path);
		std::string source_of(const std::string& key) const;		// empty when unknown

		bool load(const std::string& path);
		bool save(const std::string& path) const;
		void add_recent(const std::string& folder);
		bool trusts(const std::string& hash) const;
		void trust(const std::string& hash, const std::string& title);
	};


}

#endif
