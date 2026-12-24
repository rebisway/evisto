// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What a system has to provide for media::Camera: camera_windows.cpp, camera_linux.cpp, camera_mac.mm

#pragma once
#ifndef _CAMERA_DEVICE_H
#define _CAMERA_DEVICE_H

#include "common/logger.h"
#include "devices/media/camera.h"
#include <atomic>
#include <cstddef>
#include <cstring>
#include <mutex>

namespace media
{
	// Between the thread of the camera and the one of the window
	struct Camera::State
	{
		std::string name;
		std::atomic<bool> quit{ false };
		std::mutex mutex;							// of what follows
		std::vector<uint8_t> pixels;
		int width = 0, height = 0;
		bool fresh = false;
		std::string error;

		void fail(const char* key, const std::string& why)
		{
			Logger::error("Camera " + name + ": " + why);
			std::lock_guard<std::mutex> lock(mutex);
			error = key;
		}
		// `rows` goes from one row to the next, negative when the picture starts from the bottom
		void give(const uint8_t* top, ptrdiff_t rows, int w, int h)
		{
			std::lock_guard<std::mutex> lock(mutex);
			pixels.resize((size_t)w * h * 4);
			for (int y = 0; y < h; y++)
				std::memcpy(pixels.data() + (size_t)y * w * 4, top + y * rows, (size_t)w * 4);
			width = w, height = h, fresh = true;
		}
	};

	// Opens the camera state.name (empty: the first one) and gives its pictures until state.quit; runs in a thread of its own
	void run_device(Camera::State& state);
	// Names of the cameras, without starting any; runs in a thread of its own
	std::vector<std::string> device_names();
}

#endif
