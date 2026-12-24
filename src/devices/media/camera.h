// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Live picture of a camera, read by a thread. Nothing is kept: only the last picture stays in memory, until the next one.
// Windows: Media Foundation; Linux: V4L2; macOS: AVFoundation (see camera_device.h).

#pragma once
#ifndef _MEDIA_CAMERA_H
#define _MEDIA_CAMERA_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace media
{
	class Camera
	{
	public:
		// Opens a camera by its name (empty: the first one). It returns at once; the picture comes a moment later
		explicit Camera(const std::string& name);
		// Releases the camera, whose light goes out a moment later
		~Camera();
		Camera(const Camera&) = delete;
		Camera& operator=(const Camera&) = delete;

		// Names of the cameras; none is started
		static std::vector<std::string> list();
		// Tests: a drawn picture that moves takes the place of every camera
		static void use_test_picture();
		// Waits for the cameras released: to call before the program ends
		static void finish();

		// Gives the last picture (BGRA, rows from the top) when it is a new one
		bool take(std::vector<uint8_t>& pixels, int& width, int& height);
		// Why there is no picture, as a key of the language files; empty while it works
		std::string error() const;

		struct State;								// shared with the thread

	private:
		std::shared_ptr<State> _state;
	};
}

#endif
