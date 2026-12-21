// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Short sounds of the scripts: files of the presentation and synthesized notes, mixed together. Windows: XAudio2, the
// files being decoded once by Media Foundation in a thread. Other systems: silent.

#pragma once
#include "media/audio_graph.h"
#include <string>
#include <vector>

namespace media::sound
{
	enum class Wave { Sine, Square, Triangle, Noise };
	struct Note
	{
		double frequency = 0.0;						// hertz; 0 = rest
		double duration = 0.0;						// seconds
	};

	// `owner` is the script that plays. A looping sound already played by its owner only takes the new volume.
	void play_file(const void* owner, const std::string& path, float volume, bool loop);
	void play_notes(const void* owner, const std::vector<Note>& notes, Wave wave, float volume, bool loop);
	void play_tone(const void* owner, double frequency, Wave wave, float volume);
	void set_volume(const void* owner, float volume);
	bool playing(const void* owner);
	void stop(const void* owner);
	void stop_all();
	// The owner is in front of the audience at this frame: its loops go on
	void keep(const void* owner);
	// Once a frame: starts the files decoded, drops the sounds finished and the loops no longer kept
	void update();
	// Out of real time, for the export of a video: nothing is heard, the sounds move on by mix()
	void set_offline(bool offline);
	// Adds the next `frames` samples to `out` (interleaved stereo at 44100 Hz)
	void mix(float* out, int frames);
	// Dedicated routed audio; decoded assets are attached before submitting to the consumer.
	void route(std::vector<audio::Node> nodes, std::vector<audio::MidiEvent> events);
	float audio_level(const std::string& bus);
	audio::RecordingInfo recording(const void* owner);
	bool select_wav(const void* owner, const std::string& path);
	// Before the end of the application
	void close();
}
