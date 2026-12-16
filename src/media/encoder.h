// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Writes a MP4 file (H.264 and AAC), in a thread: the pictures are drawn while the former ones are encoded. Windows: Media
// Foundation. Other systems: not available yet.

#pragma once
#ifndef _ENCODER_H
#define _ENCODER_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace media
{
	constexpr int sound_rate = 44100, sound_channels = 2;

	class Encoder
	{
	public:
		~Encoder() { close(); }
		static bool available();

		// `width` and `height` are even
		void open(const std::string& path, int width, int height, int fps);
		// Next picture, RGBA with its rows from the bottom as OpenGL gives them, and the sound heard while it is shown
		// (interleaved, -1..1). Waits while too many are still to be encoded.
		void add(std::vector<uint8_t>&& rgba, std::vector<float>&& sound);
		// Encodes what is left and ends the file; false when something failed
		bool close();
		// The encoding stopped: nothing more is written
		bool failed() const { return _failed; }
		std::string error() const;

	private:
		struct Frame
		{
			std::vector<uint8_t> rgba;
			std::vector<float> sound;
		};
		std::thread _thread;
		mutable std::mutex _mutex;
		std::condition_variable _changed;
		std::deque<Frame> _frames;
		bool _ended = false;
		std::atomic<bool> _failed{ false };
		std::string _error;

		void fail(const char* what, long code);
		void run(std::string path, int width, int height, int fps);
	};
}

#endif
