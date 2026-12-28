// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// SoundFont banks (.sf2), played by TinySoundFont (third/tsf). A font is used by one widget only: it holds its voices.

#pragma once
#include <memory>
#include <string>
#include <vector>

namespace media::soundfont
{
	using Font = std::shared_ptr<void>;

	// The bank of a file, ready to play at `rate`; empty when it cannot be read
	Font load(const std::string& path, int rate);
	// The names of its instruments, read once and kept
	const std::vector<std::string>& instruments(const std::string& path);

	// A MIDI message of three bytes, played with one instrument of the bank
	void event(const Font& font, int instrument, const unsigned char (&bytes)[3]);
	// Writes `frames` stereo frames of the notes which sound
	void render(const Font& font, float* out, int frames);
}
