// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/socket.h"
#include <chrono>

#ifdef _WIN32
#	define WIN32_LEAN_AND_MEAN
#	include <winsock2.h>
#	include <ws2tcpip.h>
#	pragma comment(lib, "ws2_32.lib")
using native_socket = SOCKET;
using socklen_t = int;
#else
#	include <fcntl.h>
#	include <netdb.h>
#	include <sys/select.h>
#	include <sys/socket.h>
#	include <sys/time.h>
#	include <unistd.h>
using native_socket = int;
#endif

namespace net::tcp
{
	namespace
	{
		void blocking(native_socket c, bool on)
		{
#ifdef _WIN32
			u_long mode = on ? 0 : 1;
			ioctlsocket(c, FIONBIO, &mode);
#else
			const int mode = fcntl(c, F_GETFL, 0);
			fcntl(c, F_SETFL, on ? (mode & ~O_NONBLOCK) : (mode | O_NONBLOCK));
#endif
		}
	}

		std::string base64(const std::string& data)
		{
			static const char* digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
			std::string out;
			for (size_t i = 0; i < data.size(); i += 3)
			{
				unsigned v = 0;
				for (size_t k = 0; k < 3; k++)
					v = (v << 8) | (i + k < data.size() ? (unsigned char)data[i + k] : 0u);
				for (size_t k = 0; k < 4; k++)
					out += k <= data.size() - i ? digits[(v >> (18 - 6 * k)) & 63] : '=';
			}
			return out;
		}

	intptr_t connect_to(const std::string& host, int port, int ms, std::string& error)
	{
#ifdef _WIN32
		static const bool started = [] { WSADATA data; return WSAStartup(MAKEWORD(2, 2), &data) == 0; }();
		(void)started;
#endif
		addrinfo hints{}, *found = nullptr;
		hints.ai_family = AF_UNSPEC, hints.ai_socktype = SOCK_STREAM;
		if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0 || !found)
		{
			error = "unknown host " + host;
			return -1;
		}
		intptr_t result = -1;
		for (addrinfo* a = found; a && result < 0; a = a->ai_next)
		{
			const native_socket c = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
			if ((intptr_t)c < 0)
				continue;
			blocking(c, false);
			bool done = connect(c, a->ai_addr, (int)a->ai_addrlen) == 0;
			if (!done)
			{
				fd_set w, e;
				FD_ZERO(&w);
				FD_ZERO(&e);
				FD_SET(c, &w);
				FD_SET(c, &e);
				timeval tv{ ms / 1000, (ms % 1000) * 1000 };
				if (select((int)c + 1, nullptr, &w, &e, &tv) > 0 && FD_ISSET(c, &w))
				{
					int err = 0;
					socklen_t len = sizeof(err);
					done = getsockopt(c, SOL_SOCKET, SO_ERROR, (char*)&err, &len) == 0 && err == 0;
				}
			}
			blocking(c, true);
			if (done)
				result = (intptr_t)c;
			else
				close((intptr_t)c);
		}
		freeaddrinfo(found);
		if (result < 0)
			error = "no answer from " + host + ":" + std::to_string(port);
		return result;
	}

	void close(intptr_t s)
	{
		if (s < 0)
			return;
#ifdef _WIN32
		closesocket((SOCKET)s);
#else
		::close((int)s);
#endif
	}

	bool send_all(intptr_t s, const std::string& data)
	{
		size_t sent = 0;
		while (sent < data.size())
		{
			const int n = send((native_socket)s, data.data() + sent, (int)(data.size() - sent), 0);
			if (n <= 0)
				return false;
			sent += n;
		}
		return true;
	}

	int wait_readable(intptr_t s, int ms)
	{
		fd_set ready;
		FD_ZERO(&ready);
		FD_SET((native_socket)s, &ready);
		timeval tv{ ms / 1000, (ms % 1000) * 1000 };
		return select((int)s + 1, &ready, nullptr, nullptr, &tv);
	}

	int receive(intptr_t s, char* to, int n, int ms)
	{
		const int r = wait_readable(s, ms);
		if (r < 0)
			return -1;
		if (r == 0)
			return 0;
		const int got = recv((native_socket)s, to, n, 0);
		return got < 0 ? -1 : got;
	}

	bool receive_exact(intptr_t s, char* to, int n, int ms)
	{
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
		while (n > 0)
		{
			const int left = (int)std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count();
			if (left <= 0)
				return false;
			const int got = receive(s, to, n, left);
			if (got <= 0)
				return false;
			to += got, n -= got;
		}
		return true;
	}
}
