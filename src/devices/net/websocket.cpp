// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/websocket.h"
#include "devices/net/socket.h"
#include <chrono>
#include <random>

namespace net
{
	namespace
	{
		constexpr size_t max_message = 1 << 20;
		constexpr size_t max_queue = 1000;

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

		// A final frame of a client: its payload is masked
		std::string frame(int opcode, const std::string& payload, std::mt19937& random)
		{
			std::string f(1, (char)(0x80 | opcode));
			const size_t n = payload.size();
			if (n < 126)
				f += (char)(0x80 | n);
			else
			{
				const int bytes = n < 65536 ? 2 : 8;
				f += (char)(0x80 | (bytes == 2 ? 126 : 127));
				for (int i = bytes - 1; i >= 0; i--)
					f += (char)((uint64_t)n >> (8 * i));
			}
			const uint32_t key = random();
			char mask[4];
			for (int i = 0; i < 4; i++)
				mask[i] = (char)(key >> (8 * i)), f += mask[i];
			for (size_t i = 0; i < n; i++)
				f += (char)(payload[i] ^ mask[i & 3]);
			return f;
		}
	}

	void WebSocket::start(const std::string& host, int port, const std::string& path)
	{
		stop();
		_host = host, _port = port, _path = path.empty() || path[0] != '/' ? "/" + path : path;
		_running = true;
		_thread = std::thread([this] { run(); });
	}

	void WebSocket::stop()
	{
		_running = false;
		if (_thread.joinable())
			_thread.join();
		_state = State::Stopped;
	}

	std::string WebSocket::error() const
	{
		std::lock_guard<std::mutex> guard(_lock);
		return _error;
	}

	void WebSocket::send(const std::string& text)
	{
		std::lock_guard<std::mutex> guard(_lock);
		if (_state == State::Connected && _outgoing.size() < max_queue)
			_outgoing.push_back(text);
	}

	std::vector<std::string> WebSocket::take()
	{
		std::lock_guard<std::mutex> guard(_lock);
		std::vector<std::string> out;
		out.swap(_received);
		return out;
	}

	void WebSocket::run()
	{
		while (_running)
		{
			_state = State::Connecting;
			std::string failure;
			if (const intptr_t s = tcp::connect_to(_host, _port, 3000, failure); s >= 0)
			{
				failure = session(s);
				tcp::close(s);
			}
			if (!_running)
				break;
			{
				std::lock_guard<std::mutex> guard(_lock);
				_error = failure;
				_outgoing.clear();
			}
			_state = State::Failed;
			// tries again after a while, without blocking stop()
			for (int i = 0; i < 30 && _running; i++)
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}

	std::string WebSocket::session(intptr_t s)
	{
		std::mt19937 random(std::random_device{}());
		std::string key(16, '\0');
		for (char& c : key)
			c = (char)random();
		const std::string host = _host + ":" + std::to_string(_port);
		if (!tcp::send_all(s, "GET " + _path + " HTTP/1.1\r\nHost: " + host + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
			"Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " + base64(key) + "\r\n\r\n"))
			return "connection lost";
		// the headers of the answer, byte by byte so that the first frame is left to read
		std::string head;
		while (head.size() < 8192 && head.find("\r\n\r\n") == std::string::npos)
		{
			char c;
			if (!tcp::receive_exact(s, &c, 1, 3000))
				return "no answer from " + host;
			head += c;
		}
		if (head.compare(0, 5, "HTTP/") != 0 || head.find(" 101 ") == std::string::npos || head.find(" 101 ") > head.find('\r'))
			return "refused: " + head.substr(0, head.find('\r'));
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error.clear();
		}
		_state = State::Connected;

		std::string message;						// the fragments received so far
		bool text = false;
		auto last_ping = std::chrono::steady_clock::now();
		while (_running)
		{
			std::vector<std::string> out;
			{
				std::lock_guard<std::mutex> guard(_lock);
				out.swap(_outgoing);
			}
			for (const std::string& m : out)
				if (!tcp::send_all(s, frame(1, m, random)))
					return "connection lost";
			if (std::chrono::steady_clock::now() - last_ping > std::chrono::seconds(20))
			{
				if (!tcp::send_all(s, frame(9, "", random)))
					return "connection lost";
				last_ping = std::chrono::steady_clock::now();
			}
			const int ready = tcp::wait_readable(s, 50);
			if (ready < 0)
				return "connection lost";
			if (ready == 0)
				continue;
			unsigned char h[2];
			if (!tcp::receive_exact(s, (char*)h, 2, 3000))
				return "connection lost";
			const int opcode = h[0] & 0x0F;
			uint64_t n = h[1] & 0x7F;
			if (n >= 126)
			{
				unsigned char more[8];
				const int bytes = n == 126 ? 2 : 8;
				if (!tcp::receive_exact(s, (char*)more, bytes, 3000))
					return "connection lost";
				n = 0;
				for (int i = 0; i < bytes; i++)
					n = (n << 8) | more[i];
			}
			// a server does not mask its frames
			if ((h[1] & 0x80) || n > max_message || message.size() + n > max_message)
				return "message refused";
			std::string payload((size_t)n, '\0');
			if (n && !tcp::receive_exact(s, payload.data(), (int)n, 5000))
				return "connection lost";
			if (opcode == 8)
				return "closed by the server";
			if (opcode == 9 && !tcp::send_all(s, frame(10, payload, random)))
				return "connection lost";
			if (opcode > 2)
				continue;
			if (opcode != 0)
				text = opcode == 1, message.clear();
			message += payload;
			if (!(h[0] & 0x80))
				continue;
			if (text)
			{
				std::lock_guard<std::mutex> guard(_lock);
				if (_received.size() < max_queue)
					_received.push_back(message);
			}
			message.clear();
		}
		std::vector<std::string> last;
		{
			std::lock_guard<std::mutex> guard(_lock);
			last.swap(_outgoing);
		}
		for (const std::string& m : last)
			tcp::send_all(s, frame(1, m, random));
		tcp::send_all(s, frame(8, "", random));
		return "";
	}
}
