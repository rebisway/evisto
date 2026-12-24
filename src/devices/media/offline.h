// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Media played out of real time, for the export of a video: while this mode is on, Player::open() gives players that only
// move on by advance(), picture by picture, and whose sound is mixed into a buffer instead of being heard.

#pragma once
#include <memory>
#include <string>
#include "devices/media/player.h"

namespace media::offline
{
	// The players opened before keep their mode: close them first
	void start();
	void stop();
	bool active();
	std::unique_ptr<Player> open(const std::string& path, std::string& error);
	// Moves every player that plays by `frames` samples, added to `mix` (interleaved stereo at sound_rate)
	void advance(float* mix, int frames);
}
