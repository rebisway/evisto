// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A connected TCP socket read and written either in clear or through TLS, for MQTT and HTTP. The certificate of the
// server is always verified against the authorities of the system and the name asked for. TLS is Windows only.

#pragma once
#ifndef _TLS_H
#define _TLS_H

#include <cstdint>
#include <memory>
#include <string>

namespace net
{
	class Stream
	{
	public:
		explicit Stream(intptr_t socket);
		~Stream();									// the socket stays open: its owner closes it
		Stream(const Stream&) = delete;
		Stream& operator=(const Stream&) = delete;

		// Negotiates TLS with the server `host`, each answer within `ms`
		bool secure(const std::string& host, int ms, std::string& error);
		bool send_all(const std::string& data);
		// 1 when bytes can be read or the stream has ended, 0 after `ms`, -1 broken
		int wait(int ms);
		// As tcp::receive: up to `n` bytes; 0 at the end of the stream or after the delay, -1 broken
		int receive(char* to, int n, int ms);
		bool receive_exact(char* to, int n, int ms);

	private:
		struct Tls;
		intptr_t _socket;
		std::unique_ptr<Tls> _tls;					// none: in clear
	};
}

#endif
