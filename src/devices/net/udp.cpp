// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/udp.h"
#include <cstring>

#ifdef _WIN32
#	define WIN32_LEAN_AND_MEAN
#	include <winsock2.h>
#	include <ws2tcpip.h>
#	pragma comment(lib, "ws2_32.lib")
using native_socket = SOCKET;
#else
#	include <fcntl.h>
#	include <netdb.h>
#	include <netinet/in.h>
#	include <sys/socket.h>
#	include <unistd.h>
using native_socket = int;
#endif

namespace net::udp
{
	Socket::~Socket()
	{
		if (_socket < 0)
			return;
#ifdef _WIN32
		closesocket((SOCKET)_socket);
#else
		::close((int)_socket);
#endif
	}

	bool Socket::open(int listen, const std::string& host, int port)
	{
#ifdef _WIN32
		static const bool started = [] { WSADATA data; return WSAStartup(MAKEWORD(2, 2), &data) == 0; }();
		(void)started;
#endif
		if (!host.empty())
		{
			addrinfo hints{}, *found = nullptr;
			hints.ai_family = AF_INET, hints.ai_socktype = SOCK_DGRAM;
			if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0 || !found)
				return _error = "unknown host " + host, false;
			_to.assign((const char*)found->ai_addr, found->ai_addrlen);
			freeaddrinfo(found);
		}
		const native_socket s = socket(AF_INET, SOCK_DGRAM, 0);
		if ((intptr_t)s < 0)
			return _error = "no socket", false;
		_socket = (intptr_t)s;
#ifdef _WIN32
		u_long nonblocking = 1;
		ioctlsocket(s, FIONBIO, &nonblocking);
		const BOOL broadcast = TRUE;
#else
		fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
		const int broadcast = 1;
#endif
		setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char*)&broadcast, sizeof(broadcast));
		if (listen > 0)
		{
			sockaddr_in here{};
			here.sin_family = AF_INET, here.sin_port = htons((uint16_t)listen), here.sin_addr.s_addr = htonl(INADDR_ANY);
			if (bind(s, (const sockaddr*)&here, sizeof(here)) != 0)
			{
				_error = "port " + std::to_string(listen) + " in use";
#ifdef _WIN32
				closesocket(s);
#else
				::close(s);
#endif
				_socket = -1;
				return false;
			}
			_listening = true;
		}
		return true;
	}

	std::vector<std::string> Socket::take()
	{
		std::vector<std::string> datagrams;
		if (_socket < 0 || !_listening)
			return datagrams;
		static char buffer[65536];
		// bounded, so that a flood does not hold the frame; an error of a former send is skipped
		for (int turn = 0; turn < 256; turn++)
		{
			const int n = (int)recv((native_socket)_socket, buffer, sizeof(buffer), 0);
			if (n > 0)
				datagrams.emplace_back(buffer, n);
#ifdef _WIN32
			else if (n < 0 && WSAGetLastError() == WSAECONNRESET)
				continue;
#endif
			else
				break;
		}
		return datagrams;
	}

	bool Socket::send(const std::string& data)
	{
		if (_socket < 0 || _to.empty())
			return false;
		return sendto((native_socket)_socket, data.data(), (int)data.size(), 0, (const sockaddr*)_to.data(), (int)_to.size()) == (int)data.size();
	}
}

namespace net::osc
{
	namespace
	{
		// A string of OSC: ended by zeros, up to a multiple of four bytes
		bool text(const std::string& d, size_t& at, std::string& out)
		{
			const size_t end = d.find('\0', at);
			if (end == std::string::npos)
				return false;
			out = d.substr(at, end - at);
			at = (end + 4) & ~size_t(3);
			return true;
		}

		bool word(const std::string& d, size_t& at, int bytes, uint64_t& out)
		{
			if (at + bytes > d.size())
				return false;
			out = 0;
			for (int i = 0; i < bytes; i++)
				out = (out << 8) | (unsigned char)d[at++];
			return true;
		}

		void read(const std::string& d, int depth, std::vector<Message>& out)
		{
			size_t at = 0;
			std::string head, types;
			if (!text(d, at, head) || head.empty())
				return;
			uint64_t v = 0;
			if (head == "#bundle")
			{
				at += 8;							// the time tag: the elements apply at once
				while (depth < 8 && word(d, at, 4, v) && v > 0 && v <= d.size() - at)
					read(d.substr(at, (size_t)v), depth + 1, out), at += (size_t)v;
				return;
			}
			if (head[0] != '/' || !text(d, at, types) || types.empty() || types[0] != ',')
				return;
			Message m{ head, {} };
			for (size_t i = 1; i < types.size(); i++)
			{
				const char t = types[i];
				if (t == 'i' || t == 'f')
				{
					if (!word(d, at, 4, v))
						break;
					const uint32_t bits = (uint32_t)v;
					float f;
					std::memcpy(&f, &bits, 4);
					m.values.push_back(t == 'i' ? (double)(int32_t)bits : (double)f);
				}
				else if (t == 'h' || t == 'd')
				{
					if (!word(d, at, 8, v))
						break;
					double f;
					std::memcpy(&f, &v, 8);
					m.values.push_back(t == 'h' ? (double)(int64_t)v : f);
				}
				else if (t == 'T' || t == 'F')
					m.values.push_back(t == 'T' ? 1.0 : 0.0);
				else if (t == 's')
				{
					std::string skipped;
					if (!text(d, at, skipped))
						break;
				}
				else
					break;							// an argument of unknown length
			}
			out.push_back(std::move(m));
		}
	}

	std::vector<Message> decode(const std::string& datagram)
	{
		std::vector<Message> out;
		read(datagram, 0, out);
		return out;
	}

	std::string encode(const std::string& address, double value)
	{
		std::string d;
		auto pad = [&](const std::string& s) { d += s; d.append(4 - s.size() % 4, '\0'); };
		pad(address);
		pad(",f");
		const float f = (float)value;
		uint32_t bits;
		std::memcpy(&bits, &f, 4);
		for (int shift = 24; shift >= 0; shift -= 8)
			d += (char)(bits >> shift);
		return d;
	}
}
