// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// UDP datagrams, read without blocking, and the OSC messages they carry

#pragma once
#ifndef _UDP_H
#define _UDP_H

#include <cstdint>
#include <string>
#include <vector>

namespace net::udp
{
	class Socket
	{
	public:
		Socket() = default;
		~Socket();
		Socket(const Socket&) = delete;
		Socket& operator=(const Socket&) = delete;

		// Listens on `listen` (0: not at all) and sends to host:port (empty host: not at all)
		bool open(int listen, const std::string& host, int port);
		bool is_open() const { return _socket >= 0; }
		const std::string& error() const { return _error; }
		// The datagrams received since the last call
		std::vector<std::string> take();
		bool send(const std::string& data);

	private:
		intptr_t _socket = -1;
		bool _listening = false;
		std::string _to;							// the target address, as the system takes it
		std::string _error;
	};
}

namespace net::osc
{
	struct Message
	{
		std::string address;
		std::vector<double> values;					// numbers and booleans, in the order of the arguments
	};

	// The messages of a datagram, those of bundles included; what cannot be read is left out
	std::vector<Message> decode(const std::string& datagram);
	// A message with one float argument
	std::string encode(const std::string& address, double value);
}

#endif
