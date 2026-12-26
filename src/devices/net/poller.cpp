// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/poller.h"
#include "devices/net/socket.h"
#include "devices/net/tls.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace net
{
	namespace
	{
		constexpr int answer_ms = 2000;				// a device that is silent longer is lost
		constexpr size_t max_page = 256 * 1024;		// a larger page is cut there
		constexpr size_t max_pending = 200;			// writes and requests kept while the device is away
	}

	Poller::~Poller() { stop(); }

	bool Poller::parse_point(const std::string& name, Point& out)
	{
		if (name.size() < 3)
			return false;
		const std::string kind = name.substr(0, 2);
		out.function = kind == "co" ? 1 : kind == "di" ? 2 : kind == "hr" ? 3 : kind == "ir" ? 4 : 0;
		if (!out.function)
			return false;
		char* end = nullptr;
		const long address = std::strtol(name.c_str() + 2, &end, 10);
		if (end == name.c_str() + 2 || address < 0 || address > 65535)
			return false;
		out.address = (int)address;
		out.type = *end == 's' || *end == 'f' ? *end : 'u';
		return *end == 0 || end[1] == 0;
	}

	void Poller::start(const Settings& settings)
	{
		stop();
		_settings = settings;
		_settings.period = std::clamp(_settings.period, 0.1, 3600.0);
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error.clear(), _page.clear(), _values.clear(), _writes.clear(), _requests.clear();
		}
		_running = true;
		_state = State::Connecting;
		_thread = std::thread(&Poller::run, this);
	}

	void Poller::stop()
	{
		_running = false;
		if (_thread.joinable())
			_thread.join();
		_state = State::Stopped;
	}

	std::string Poller::error() const
	{
		std::lock_guard<std::mutex> guard(_lock);
		return _error;
	}

	std::map<std::string, double> Poller::take_values()
	{
		std::lock_guard<std::mutex> guard(_lock);
		std::map<std::string, double> out;
		out.swap(_values);
		return out;
	}

	std::string Poller::take_page()
	{
		std::lock_guard<std::mutex> guard(_lock);
		std::string out;
		out.swap(_page);
		return out;
	}

	void Poller::write(const std::string& point, double value)
	{
		std::lock_guard<std::mutex> guard(_lock);
		if (_writes.size() < max_pending)
			_writes.push_back({ point, value });
	}

	void Poller::request(const std::string& path)
	{
		std::lock_guard<std::mutex> guard(_lock);
		if (_requests.size() < max_pending)
			_requests.push_back(path);
	}

	// A turn every period; a failure waits a few seconds before the next try
	void Poller::run()
	{
		intptr_t s = -1;
		auto next = std::chrono::steady_clock::now();
		while (_running)
		{
			if (std::chrono::steady_clock::now() < next)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(20));
				continue;
			}
			bool ok = true;
			if (_settings.kind == Kind::Modbus)
				ok = modbus_turn(s);
			else
			{
				std::vector<std::string> asked;
				{
					std::lock_guard<std::mutex> guard(_lock);
					asked.swap(_requests);
				}
				std::string body;
				for (const std::string& path : asked)
					ok = ok && http_ask(path, body);
				if (ok && http_ask(_settings.path, body))
				{
					std::lock_guard<std::mutex> guard(_lock);
					_page = body;
				}
				else
					ok = false;
			}
			_state = ok ? State::Connected : State::Failed;
			next = std::chrono::steady_clock::now() + std::chrono::milliseconds(ok ? (int)(_settings.period * 1000.0) : 3000);
		}
		// what was asked just before the stop is still done
		std::vector<std::string> asked;
		bool writes = false;
		{
			std::lock_guard<std::mutex> guard(_lock);
			asked.swap(_requests);
			writes = !_writes.empty();
		}
		if (writes && (s >= 0 || _port.is_open()))
			modbus_turn(s);
		std::string body;
		for (const std::string& path : asked)
			http_ask(path, body);
		tcp::close(s);
	}

	// One question of Modbus TCP and its answer: the header MBAP, then the function and its data
	static bool modbus_ask(intptr_t s, uint16_t id, int unit, const std::string& pdu, std::string& answer, std::string& error)
	{
		std::string frame;
		frame += (char)(id >> 8), frame += (char)(id & 0xFF);
		frame += '\0', frame += '\0';
		const size_t length = pdu.size() + 1;
		frame += (char)(length >> 8), frame += (char)(length & 0xFF);
		frame += (char)unit;
		frame += pdu;
		if (!tcp::send_all(s, frame))
			return error = "connection lost", false;
		char head[7];
		if (!tcp::receive_exact(s, head, 7, answer_ms))
			return error = "no answer", false;
		const int n = ((unsigned char)head[4] << 8 | (unsigned char)head[5]) - 1;
		if (n <= 0 || n > 260)
			return error = "bad answer", false;
		answer.resize(n);
		if (!tcp::receive_exact(s, answer.data(), n, answer_ms))
			return error = "no answer", false;
		if ((unsigned char)answer[0] & 0x80)
			return error = "exception " + std::to_string(answer.size() > 1 ? (unsigned char)answer[1] : 0), false;
		return true;
	}

	// CRC-16 of Modbus: polynomial 0xA001, sent low byte first
	static uint16_t crc16(const std::string& data, size_t n)
	{
		uint16_t crc = 0xFFFF;
		for (size_t i = 0; i < n; i++)
		{
			crc ^= (unsigned char)data[i];
			for (int bit = 0; bit < 8; bit++)
				crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
		}
		return crc;
	}

	bool Poller::rtu_ask(const std::string& pdu, std::string& answer, std::string& error)
	{
		std::string frame(1, (char)_settings.unit);
		frame += pdu;
		const uint16_t crc = crc16(frame, frame.size());
		frame += (char)(crc & 0xFF), frame += (char)(crc >> 8);
		// the silence which separates two frames, then nothing left of a late answer
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
		_port.take_bytes();
		_port.write(frame);
		std::string got;
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(answer_ms);
		while (std::chrono::steady_clock::now() < end)
		{
			got += _port.take_bytes();
			// the length follows from the function: an exception, data with its count, or the echo of a write
			size_t length = 0;
			if (got.size() >= 3)
				length = (got[1] & 0x80) ? 5 : (unsigned char)got[1] <= 4 ? 5 + (unsigned char)got[2] : 8;
			if (length && got.size() >= length)
			{
				const uint16_t sum = crc16(got, length - 2);
				if ((unsigned char)got[length - 2] != (sum & 0xFF) || (unsigned char)got[length - 1] != (sum >> 8))
					return error = "bad checksum", false;
				if (got[0] != frame[0])
					return error = "answer of another unit", false;
				answer = got.substr(1, length - 3);
				if (got[1] & 0x80)
					return error = "exception " + std::to_string((unsigned char)got[2]), false;
				return true;
			}
			if (!_port.is_open())
				return error = "port lost", false;
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		return error = "no answer", false;
	}

	bool Poller::modbus_turn(intptr_t& s)
	{
		std::string error;
		const bool rtu = !_settings.serial.empty();
		if (rtu && !_port.is_open() && !_port.open(_settings.serial, _settings.baud, true, _settings.even))
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = _port.error();
			return false;
		}
		if (!rtu && s < 0)
		{
			s = tcp::connect_to(_settings.host, _settings.port, answer_ms, error);
			if (s < 0)
			{
				std::lock_guard<std::mutex> guard(_lock);
				_error = error;
				return false;
			}
		}
		auto fail = [&](const std::string& why) {
			tcp::close(s);
			s = -1;
			_port.close();
			std::lock_guard<std::mutex> guard(_lock);
			_error = why;
			return false;
		};
		auto word = [](std::string& out, int v) { out += (char)(v >> 8 & 0xFF), out += (char)(v & 0xFF); };

		auto ask = [&](const std::string& pdu, std::string& answer) {
			return rtu ? rtu_ask(pdu, answer, error) : modbus_ask(s, ++_transaction, _settings.unit, pdu, answer, error);
		};

		// the writes first, so that a value read just after already holds them
		std::vector<std::pair<std::string, double>> writes;
		{
			std::lock_guard<std::mutex> guard(_lock);
			writes.swap(_writes);
		}
		std::string answer;
		for (const auto& [name, value] : writes)
		{
			Point p;
			if (!parse_point(name, p) || (p.function != 1 && p.function != 3))
				continue;
			std::string pdu;
			if (p.function == 1)
				pdu += (char)5, word(pdu, p.address), word(pdu, value != 0.0 ? 0xFF00 : 0);
			else if (p.type == 'f')
			{
				const float f = (float)value;
				uint32_t bits;
				std::memcpy(&bits, &f, 4);
				pdu += (char)16, word(pdu, p.address), word(pdu, 2), pdu += (char)4, word(pdu, bits >> 16), word(pdu, bits & 0xFFFF);
			}
			else
				pdu += (char)6, word(pdu, p.address), word(pdu, (int)std::lround(std::clamp(value, p.type == 's' ? -32768.0 : 0.0, p.type == 's' ? 32767.0 : 65535.0)) & 0xFFFF);
			if (!ask(pdu, answer))
				return fail(error);
		}

		// then each point: one question each, the devices differ too much in what they gather
		std::map<std::string, double> read;
		for (const std::string& name : _settings.points)
		{
			Point p;
			if (!parse_point(name, p))
				continue;
			const int count = p.type == 'f' ? 2 : 1;
			std::string pdu;
			pdu += (char)p.function, word(pdu, p.address), word(pdu, count);
			if (!ask(pdu, answer))
			{
				// a point the device refuses is skipped; a lost connection ends the turn
				if (error.rfind("exception", 0) == 0)
				{
					std::lock_guard<std::mutex> guard(_lock);
					_error = name + ": " + error;
					continue;
				}
				return fail(error);
			}
			const unsigned char* d = (const unsigned char*)answer.data();
			if (answer.size() < 3)
				continue;
			double v = 0.0;
			if (p.function <= 2)
				v = d[2] & 1;
			else if (p.type == 'f' && answer.size() >= 6)
			{
				const uint32_t bits = (uint32_t)d[2] << 24 | (uint32_t)d[3] << 16 | (uint32_t)d[4] << 8 | d[5];
				float f;
				std::memcpy(&f, &bits, 4);
				v = std::isfinite(f) ? f : 0.0;
			}
			else if (answer.size() >= 4)
			{
				const int raw = d[2] << 8 | d[3];
				v = p.type == 's' && raw >= 32768 ? raw - 65536 : raw;
			}
			read[name] = v;
		}
		std::lock_guard<std::mutex> guard(_lock);
		for (const auto& [name, v] : read)
			_values[name] = v;
		return true;
	}

	bool Poller::http_ask(const std::string& request, std::string& body)
	{
		std::string method = "GET", path = request, sent;
		if (request.rfind("POST ", 0) == 0 || request.rfind("PUT ", 0) == 0)
		{
			const size_t first = request.find(' '), second = request.find(' ', first + 1);
			method = request.substr(0, first);
			path = request.substr(first + 1, second == std::string::npos ? second : second - first - 1);
			if (second != std::string::npos)
				sent = request.substr(second + 1);
		}
		// the path and host come from the presentation: a control character or a space would add lines or words to the request
		const auto unsafe = [](const std::string& text) { return std::any_of(text.begin(), text.end(), [](unsigned char c) { return c <= ' ' || c == 0x7F; }); };
		if (unsafe(path) || unsafe(_settings.host))
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = "invalid address";
			return false;
		}
		std::string error;
		const intptr_t s = tcp::connect_to(_settings.host, _settings.port, answer_ms, error);
		if (s < 0)
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = error;
			return false;
		}
		// HTTP/1.0: the device closes the connection at the end of the page, no chunks
		const std::string target = path.empty() || path[0] != '/' ? "/" + path : path;
		std::string ask = method + " " + target + " HTTP/1.0\r\nHost: " + _settings.host + "\r\nAccept: application/json\r\nConnection: close\r\n";
		if (!_settings.user.empty())
			ask += "Authorization: Basic " + tcp::base64(_settings.user + ":" + _settings.password) + "\r\n";
		if (method != "GET")
			ask += std::string("Content-Type: ") + (!sent.empty() && (sent[0] == '{' || sent[0] == '[') ? "application/json" : "text/plain")
				+ "\r\nContent-Length: " + std::to_string(sent.size()) + "\r\n";
		ask += "\r\n" + sent;
		std::string page;
		Stream stream(s);
		if (_settings.secure && !stream.secure(_settings.host, answer_ms, error))
		{
			tcp::close(s);
			std::lock_guard<std::mutex> guard(_lock);
			_error = error;
			return false;
		}
		bool ok = stream.send_all(ask);
		const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(answer_ms * 2);
		char buffer[4096];
		while (ok && page.size() < max_page && std::chrono::steady_clock::now() < end)
		{
			const int got = stream.receive(buffer, sizeof(buffer), 200);
			if (got < 0)
				ok = false;
			else if (got == 0)
			{
				if (page.find("\r\n\r\n") != std::string::npos)
				{
					// the end of the stream, or a pause after a page whose length is known
					const size_t at = page.find("\r\n\r\n");
					std::string head = page.substr(0, at);
					std::transform(head.begin(), head.end(), head.begin(), [](unsigned char c) { return (char)std::tolower(c); });
					const size_t cl = head.find("content-length:");
					if (cl == std::string::npos || page.size() - at - 4 >= (size_t)std::atol(head.c_str() + cl + 15))
						break;
				}
			}
			else
				page.append(buffer, got);
			if (got == 0 && page.empty())
				continue;
		}
		tcp::close(s);
		const size_t at = page.find("\r\n\r\n");
		const int status = page.rfind("HTTP/", 0) == 0 && page.size() > 12 ? std::atoi(page.c_str() + 9) : 0;
		if (!ok || at == std::string::npos || status < 200 || status >= 300)
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = !ok || at == std::string::npos ? "no answer" : "HTTP " + std::to_string(status);
			return false;
		}
		body = page.substr(at + 4);
		return true;
	}
}
