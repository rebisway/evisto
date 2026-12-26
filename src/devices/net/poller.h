// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Devices of the network that are asked for their values at a steady pace, in a thread of their own:
// - Modbus TCP: the points of a PLC or a meter, named hr100 (holding register 100), ir5 (input register), co3 (coil),
//   di2 (discrete input); a suffix s reads a signed register, f a float on two registers. Writing: a holding register
//   or a coil.
//   The same over a serial line is Modbus RTU.
// - HTTP: a JSON page read again and again (Shelly, Tasmota, a REST API); writing asks for a path where {value} is
//   replaced by the value. HTTPS verifies the certificate (Windows).

#pragma once
#ifndef _POLLER_H
#define _POLLER_H

#include <atomic>
#include <cstdint>
#include "devices/net/serial.h"
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace net
{
	class Poller
	{
	public:
		enum class Kind { Modbus, Http };
		enum class State { Stopped, Connecting, Connected, Failed };
		struct Settings
		{
			Kind kind = Kind::Modbus;
			std::string host;
			int port = 502;
			bool secure = false;					// HTTP: over TLS
			int unit = 1;							// Modbus: the unit identifier
			std::string serial;						// Modbus RTU: the serial port, in place of host and port
			int baud = 9600;
			bool even = false;						// parity
			std::string path = "/";					// HTTP: the page read
			std::string user, password;				// HTTP: basic authentication, none without a user
			double period = 1.0;					// seconds between two readings
			std::vector<std::string> points;		// Modbus: the points read
		};

		Poller() = default;
		~Poller();
		Poller(const Poller&) = delete;
		Poller& operator=(const Poller&) = delete;

		void start(const Settings& settings);
		void stop();
		State state() const { return _state; }
		std::string error() const;
		// Modbus: the value of each point read since the last call. HTTP: the last page, empty when none is new
		std::map<std::string, double> take_values();
		std::string take_page();
		// Modbus: a point to write; HTTP: a path to ask for, or "POST /path body" (PUT too). Done in order, at the next turn of the thread
		void write(const std::string& point, double value);
		void request(const std::string& path);

		// A point of Modbus read from its name; false when it is not one
		struct Point { int function = 0; int address = 0; char type = 'u'; };
		static bool parse_point(const std::string& name, Point& out);

	private:
		void run();
		bool modbus_turn(intptr_t& s);
		// One question of Modbus RTU and its answer, function and data as with TCP
		bool rtu_ask(const std::string& pdu, std::string& answer, std::string& error);
		SerialPort _port;
		// `request`: a path to GET, or "POST /path body"
		bool http_ask(const std::string& request, std::string& body);

		Settings _settings;
		std::atomic<State> _state{ State::Stopped };
		std::atomic<bool> _running{ false };
		std::thread _thread;
		mutable std::mutex _lock;
		std::string _error, _page;
		std::map<std::string, double> _values;
		std::vector<std::pair<std::string, double>> _writes;
		std::vector<std::string> _requests;
		uint16_t _transaction = 0;
	};
}

#endif
