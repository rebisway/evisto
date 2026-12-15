// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Short sounds of the scripts: files of the presentation and synthesized notes, mixed together. Windows: XAudio2, the
// files being decoded once by Media Foundation in a thread. Other systems: silent.

#pragma once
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
	bool playing(const void* owner);
	void stop(const void* owner);
	void stop_all();
	// The owner is in front of the audience at this frame: its loops go on
	void keep(const void* owner);
	// Once a frame: starts the files decoded, drops the sounds finished and the loops no longer kept
	void update();
	// Before the end of the application
	void close();
}
