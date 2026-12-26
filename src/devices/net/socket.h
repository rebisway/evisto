// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Plain TCP for the clients that ask and wait for the answer (Modbus, HTTP): connect within a delay, send, receive
// with a delay. -1 is the socket of a failure.

#pragma once
#ifndef _SOCKET_H
#define _SOCKET_H

#include <cstdint>
#include <string>

namespace net::tcp
{
	// For the headers of HTTP and WebSocket
	std::string base64(const std::string& data);
	// A connected socket, or -1 with the reason in `error`
	intptr_t connect_to(const std::string& host, int port, int ms, std::string& error);
	void close(intptr_t s);
	bool send_all(intptr_t s, const std::string& data);
	// 1 when bytes can be read or the stream has ended, 0 after `ms`, -1 broken
	int wait_readable(intptr_t s, int ms);
	// Up to `n` bytes, waiting at most `ms` for the first ones; 0 at the end of the stream or after the delay, -1 broken
	int receive(intptr_t s, char* to, int n, int ms);
	// Exactly `n` bytes within `ms` in all
	bool receive_exact(intptr_t s, char* to, int n, int ms);
}

#endif
