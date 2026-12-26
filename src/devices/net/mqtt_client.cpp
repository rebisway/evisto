// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/net/mqtt_client.h"
#include "devices/net/tls.h"
#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef _WIN32
#	define WIN32_LEAN_AND_MEAN
#	include <winsock2.h>
#	include <ws2tcpip.h>
#	pragma comment(lib, "ws2_32.lib")
static void close_socket(intptr_t s) { closesocket((SOCKET)s); }
using native_socket = SOCKET;
using socklen_t = int;
#else
#	include <fcntl.h>
#	include <netdb.h>
#	include <sys/select.h>
#	include <sys/socket.h>
#	include <sys/time.h>
#	include <unistd.h>
static void close_socket(intptr_t s) { close((int)s); }
using native_socket = int;
#endif

namespace net
{
	namespace
	{
		constexpr size_t max_packet = 256 * 1024;			// a larger message from the broker ends the connection
		constexpr int keep_alive = 30;						// seconds
		constexpr int max_queue = 1000;						// messages kept while the program does not take them

		void put_string(std::string& out, const std::string& s)
		{
			const size_t n = std::min(s.size(), (size_t)65535);
			out += (char)(n >> 8), out += (char)(n & 0xFF);
			out.append(s, 0, n);
		}

		// A packet: its type and flags, the length of what follows in 1 to 4 bytes, then the rest
		std::string packet(unsigned char head, const std::string& body)
		{
			std::string out(1, (char)head);
			size_t n = body.size();
			do
			{
				unsigned char b = n % 128;
				n /= 128;
				if (n > 0)
					b |= 0x80;
				out += (char)b;
			} while (n > 0);
			return out + body;
		}

		// connect() that gives up after `ms`, so that stop() never waits long on a host that does not answer
		bool connect_within(native_socket c, const sockaddr* to, int size, int ms)
		{
#ifdef _WIN32
			u_long on = 1, off = 0;
			ioctlsocket(c, FIONBIO, &on);
#else
			const int mode = fcntl(c, F_GETFL, 0);
			fcntl(c, F_SETFL, mode | O_NONBLOCK);
#endif
			bool done = connect(c, to, size) == 0;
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
#ifdef _WIN32
			ioctlsocket(c, FIONBIO, &off);
#else
			fcntl(c, F_SETFL, mode);
#endif
			return done;
		}

		// One packet from the broker: its first byte and its body
		bool read_packet(Stream& s, unsigned char& head, std::string& body)
		{
			constexpr int rest_ms = 5000;			// a packet begun arrives whole
			char c;
			if (!s.receive_exact(&c, 1, rest_ms))
				return false;
			head = (unsigned char)c;
			size_t length = 0, factor = 1;
			for (int i = 0; i < 4; i++)
			{
				if (!s.receive_exact(&c, 1, rest_ms))
					return false;
				length += ((unsigned char)c & 0x7F) * factor;
				factor *= 128;
				if (!((unsigned char)c & 0x80))
					break;
				if (i == 3)
					return false;
			}
			if (length > max_packet)
				return false;
			body.resize(length);
			return length == 0 || s.receive_exact(body.data(), (int)length, rest_ms);
		}
	}

	bool MqttClient::matches(const std::string& filter, const std::string& topic)
	{
		size_t f = 0, t = 0;
		while (f <= filter.size())
		{
			const size_t fe = std::min(filter.find('/', f), filter.size());
			const std::string level = filter.substr(f, fe - f);
			if (level == "#")
				return true;
			if (t > topic.size())
				return false;
			const size_t te = std::min(topic.find('/', t), topic.size());
			if (level != "+" && level != topic.substr(t, te - t))
				return false;
			f = fe + 1, t = te + 1;
			if (f > filter.size())
				return t > topic.size();
		}
		return false;
	}

	void MqttClient::start(const Settings& settings)
	{
		stop();
		_settings = settings;
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error.clear();
			_received.clear(), _outgoing.clear();
		}
		_unacked.clear();
		_running = true;
		_state = State::Connecting;
		_thread = std::thread([this] { run(); });
	}

	void MqttClient::stop()
	{
		_running = false;
		// a session under way ends by itself, after what is queued; a socket not yet accepted is closed to end the wait
		if (_state != State::Connected)
			if (const intptr_t s = _socket.exchange(-1); s >= 0)
				close_socket(s);
		if (_thread.joinable())
			_thread.join();
		_state = State::Stopped;
	}

	std::string MqttClient::error() const
	{
		std::lock_guard<std::mutex> guard(_lock);
		return _error;
	}

	void MqttClient::publish(const std::string& topic, const std::string& payload, bool retain)
	{
		if (topic.empty() || topic.find_first_of("+#") != std::string::npos)
			return;										// a message goes to one topic
		std::lock_guard<std::mutex> guard(_lock);
		if (_state == State::Connected && (int)_outgoing.size() < max_queue)
			_outgoing.push_back({ topic, std::string(retain ? "1" : "0") + payload });
	}

	std::vector<std::pair<std::string, std::string>> MqttClient::take_messages()
	{
		std::lock_guard<std::mutex> guard(_lock);
		std::vector<std::pair<std::string, std::string>> out;
		out.swap(_received);
		return out;
	}

	void MqttClient::run()
	{
#ifdef _WIN32
		WSADATA data;
		WSAStartup(MAKEWORD(2, 2), &data);
#endif
		while (_running)
		{
			_state = State::Connecting;
			std::string failure;
			addrinfo hints{}, *found = nullptr;
			hints.ai_family = AF_UNSPEC;
			hints.ai_socktype = SOCK_STREAM;
			if (getaddrinfo(_settings.host.c_str(), std::to_string(_settings.port).c_str(), &hints, &found) != 0 || !found)
				failure = "unknown host " + _settings.host;
			else
			{
				intptr_t s = -1;
				for (addrinfo* a = found; a && s < 0; a = a->ai_next)
				{
					const native_socket c = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
					if ((intptr_t)c < 0)
						continue;
					if (connect_within(c, a->ai_addr, (int)a->ai_addrlen, 3000))
						s = (intptr_t)c;
					else
						close_socket((intptr_t)c);
				}
				freeaddrinfo(found);
				if (s < 0)
					failure = "no answer from " + _settings.host + ":" + std::to_string(_settings.port);
				else
				{
					_socket = s;
					Stream stream(s);
					std::string refused;
					if (_settings.secure && !stream.secure(_settings.host, 5000, refused))
						failure = refused;
					else if (!session(stream))
					{
						std::lock_guard<std::mutex> guard(_lock);
						failure = _error.empty() ? "connection lost" : _error;
					}
					const intptr_t still = _socket.exchange(-1);
					if (still >= 0)
						close_socket(still);
				}
			}
			if (!_running)
				break;
			_state = State::Failed;
			{
				std::lock_guard<std::mutex> guard(_lock);
				_error = failure;
			}
			// tries again after a while, without blocking stop()
			for (int i = 0; i < 50 && _running; i++)
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}

	// One connection: CONNECT, SUBSCRIBE, then the messages both ways until it breaks or is stopped
	bool MqttClient::send_message(Stream& stream, const std::string& topic, const std::string& flagged)
	{
		const bool retain = flagged[0] == '1';
		std::string p;
		put_string(p, topic);
		unsigned char head = retain ? 0x31 : 0x30;
		if (_settings.qos > 0)
		{
			if (++_packet_id < 2)
				_packet_id = 2;						// 1 is the one of the subscription
			p += (char)(_packet_id >> 8), p += (char)(_packet_id & 0xFF);
			head |= 0x02;
		}
		p.append(flagged, 1, std::string::npos);
		const std::string message = packet(head, p);
		if (_settings.qos > 0 && (int)_unacked.size() < max_queue)
			_unacked.push_back({ _packet_id, message });
		return stream.send_all(message);
	}

	// PUBACK: the broker has the message
	void MqttClient::acknowledged(const std::string& answer)
	{
		const uint16_t id = (uint16_t)(((unsigned char)answer[0] << 8) | (unsigned char)answer[1]);
		_unacked.erase(std::remove_if(_unacked.begin(), _unacked.end(), [id](const auto& m) { return m.first == id; }), _unacked.end());
	}

	bool MqttClient::session(Stream& s)
	{
		std::string body;
		put_string(body, "MQTT");
		body += (char)4;									// protocol level 3.1.1
		unsigned char flags = 0x02;							// clean session
		if (!_settings.user.empty())
			flags |= 0x80 | (_settings.password.empty() ? 0 : 0x40);
		const bool will = !_settings.will_topic.empty() && _settings.will_topic.find_first_of("+#") == std::string::npos;
		if (will)
			flags |= 0x04 | (_settings.will_retain ? 0x20 : 0);
		body += (char)flags;
		body += (char)(keep_alive >> 8), body += (char)(keep_alive & 0xFF);
		put_string(body, _settings.client_id);
		if (will)
			put_string(body, _settings.will_topic), put_string(body, _settings.will_payload);
		if (!_settings.user.empty())
		{
			put_string(body, _settings.user);
			if (!_settings.password.empty())
				put_string(body, _settings.password);
		}
		if (!s.send_all(packet(0x10, body)))
			return false;
		unsigned char head = 0;
		std::string answer;
		if (s.wait(5000) <= 0 || !read_packet(s, head, answer) || head != 0x20 || answer.size() < 2)
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error = "the broker did not accept the connection";
			return false;
		}
		if (answer[1] != 0)
		{
			static const char* reasons[] = { "", "protocol refused", "client id refused", "broker unavailable", "bad user name or password", "not authorised" };
			const int code = (unsigned char)answer[1];
			std::lock_guard<std::mutex> guard(_lock);
			_error = std::string("refused: ") + (code < 6 ? reasons[code] : "unknown reason");
			return false;
		}
		if (!_settings.topics.empty())
		{
			std::string sub;
			sub += (char)0, sub += (char)1;					// packet id
			for (const std::string& t : _settings.topics)
				put_string(sub, t), sub += (char)_settings.qos;
			if (!s.send_all(packet(0x82, sub)))
				return false;
		}
		_state = State::Connected;
		{
			std::lock_guard<std::mutex> guard(_lock);
			_error.clear();
		}
		// what was not acknowledged before the connection broke, marked as sent again
		for (auto& [id, message] : _unacked)
		{
			message[0] = (char)(message[0] | 0x08);
			if (!s.send_all(message))
				return false;
		}
		auto last_sent = std::chrono::steady_clock::now();
		while (_running)
		{
			// what the program publishes
			std::vector<std::pair<std::string, std::string>> out;
			{
				std::lock_guard<std::mutex> guard(_lock);
				out.swap(_outgoing);
			}
			for (const auto& [topic, flagged] : out)
			{
				if (!send_message(s, topic, flagged))
					return false;
				last_sent = std::chrono::steady_clock::now();
			}
			if (std::chrono::steady_clock::now() - last_sent > std::chrono::seconds(keep_alive / 2))
			{
				if (!s.send_all(packet(0xC0, "")))		// PINGREQ
					return false;
				last_sent = std::chrono::steady_clock::now();
			}
			const int r = s.wait(50);
			if (r < 0)
				return false;
			if (r == 0)
				continue;
			if (!read_packet(s, head, answer))
				return false;
			if ((head & 0xF0) == 0x30 && answer.size() >= 2)
			{
				// PUBLISH: topic, a packet id from QoS 1 on, then the payload
				const size_t n = ((unsigned char)answer[0] << 8) | (unsigned char)answer[1];
				const int qos = (head >> 1) & 3;
				size_t at = 2 + n;
				if (at > answer.size())
					return false;
				std::string topic = answer.substr(2, n);
				std::string id;
				if (qos > 0)
				{
					if (at + 2 > answer.size())
						return false;
					id = answer.substr(at, 2), at += 2;
					if (!s.send_all(packet(qos == 1 ? 0x40 : 0x50, id)))	// PUBACK, or PUBREC
						return false;
				}
				std::lock_guard<std::mutex> guard(_lock);
				if ((int)_received.size() < max_queue)
					_received.push_back({ std::move(topic), answer.substr(at) });
			}
			else if ((head & 0xF0) == 0x40 && answer.size() >= 2)
				acknowledged(answer);
			else if ((head & 0xF0) == 0x60 && answer.size() >= 2)
			{
				if (!s.send_all(packet(0x70, answer.substr(0, 2))))		// PUBREL answered by PUBCOMP
					return false;
			}
		}
		std::vector<std::pair<std::string, std::string>> out;
		{
			std::lock_guard<std::mutex> guard(_lock);
			out.swap(_outgoing);
		}
		for (const auto& [topic, flagged] : out)
			send_message(s, topic, flagged);
		// a short wait for the last acknowledgements
		for (int i = 0; i < 20 && !_unacked.empty() && s.wait(50) >= 0; i++)
			if (s.wait(0) > 0)
			{
				if (!read_packet(s, head, answer))
					break;
				if ((head & 0xF0) == 0x40 && answer.size() >= 2)
					acknowledged(answer);
			}
		s.send_all(packet(0xE0, ""));						// DISCONNECT
		return true;
	}
}
