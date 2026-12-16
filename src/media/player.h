// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Playback of a video or sound file. Windows: Media Foundation (its media engine decodes, plays the sound and keeps the
// clock); the frames are copied into a texture. Other systems: not available yet (FFmpeg planned).

#pragma once
#ifndef _MEDIA_PLAYER_H
#define _MEDIA_PLAYER_H

#include <cstdint>
#include <memory>
#include <string>

namespace media
{
	class Player
	{
	public:
		virtual ~Player() = default;
		// Opens a file (absolute path, UTF-8); null with a message when the system cannot play it
		static std::unique_ptr<Player> open(const std::string& path, std::string& error);

		virtual void play() = 0;
		virtual void pause() = 0;
		virtual bool playing() const = 0;
		virtual bool ended() const = 0;
		virtual void seek(double seconds) = 0;
		virtual double time() const = 0;
		virtual double duration() const = 0;			// 0 until known
		virtual void set_volume(double volume) = 0;		// 0..1
		virtual void set_loop(bool loop) = 0;
		// Empty while it works; the message of the failure else
		virtual std::string error() const = 0;

		// Video: the size of the picture once known, and the texture holding the current frame, updated by
		// update() (to call once a frame, with the graphics context current); 0 for a sound file or before the first frame
		virtual bool has_video() const = 0;
		virtual int width() const = 0;
		virtual int height() const = 0;
		virtual uint64_t texture() const = 0;
		virtual void update() = 0;
	};
}

#endif
