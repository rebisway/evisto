// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A serial port of the computer (an Arduino, a USB board), read line by line in its own thread: COM ports on Windows,
// /dev/ttyUSB*, /dev/ttyACM* on Linux, /dev/cu.* on macOS. 8 data bits, 1 stop bit, no parity unless even is asked.
// A raw port keeps the bytes as they come, for binary protocols.

#pragma once
#ifndef _SERIAL_H
#define _SERIAL_H

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace net
{
	class SerialPort
	{
	public:
		SerialPort() = default;
		~SerialPort();
		SerialPort(const SerialPort&) = delete;
		SerialPort& operator=(const SerialPort&) = delete;

		// The names of the ports present, as open() takes them
		static std::vector<std::string> ports();

		bool open(const std::string& name, int baud, bool raw = false, bool even = false);
		void close();
		bool is_open() const { return _open; }
		std::string error() const;
		// The lines received since the last call, without their end
		std::vector<std::string> take_lines();
		void write(const std::string& text);
		// Raw port: the bytes received since the last call
		std::string take_bytes();

	private:
		void run();

		std::atomic<bool> _open{ false }, _running{ false };
		bool _raw = false;
		std::thread _thread;
		mutable std::mutex _lock;
		std::vector<std::string> _lines;
		std::string _partial, _error;
#if defined(_WIN32)
		void* _handle = nullptr;
#else
		int _fd = -1;
#endif
	};
}

#endif
