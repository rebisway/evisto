// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Voice of the presenter: the microphone written into an AAC file (.m4a) by a thread. Windows: WASAPI and Media
// Foundation. Linux and macOS: miniaudio and GStreamer.

#pragma once
#ifndef _MICROPHONE_H
#define _MICROPHONE_H

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace media
{
	struct MicrophoneInfo
	{
		std::string id, name;
	};

	class Microphone
	{
	public:
		~Microphone() { stop(); }
		static bool available();
		static std::vector<MicrophoneInfo> list();
		// Tests: a short beep at each second, higher each time, takes the place of every microphone
		static void use_test_signal();

		// Starts listening to a device (empty: the one of the system). An empty path only measures the level. The time in the
		// file is the one elapsed since this call, pauses excluded: what the device misses is written as silence.
		void start(const std::string& device, const std::string& path);
		void pause(bool paused) { _paused = paused; }
		// Closes the file; its length in seconds, 0 when nothing could be recorded
		double stop();

		bool running() const { return _thread.joinable(); }
		float level() const { return _level; }				// 0..1, peak of the last moments
		// Why nothing is heard, as a key of the language files; empty while it works
		std::string error() const;

	private:
		std::thread _thread;
		std::atomic<bool> _quit{ false }, _paused{ false };
		std::atomic<float> _level{ 0.0f };
		std::atomic<double> _length{ 0.0 };
		mutable std::mutex _mutex;
		std::string _error;

		void fail(const char* key, long code);
		void run(std::string device, std::string path);
	};
}

#endif
