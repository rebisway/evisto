// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A small MQTT 3.1.1 client, without dependency: it connects to a broker over TCP, subscribes to topics, receives their
// messages and publishes others, at quality of service 0 or 1. It runs in a thread of its own and connects again by itself
// when the broker goes away. TLS verifies the certificate of the broker (Windows).

#pragma once
#ifndef _MQTT_CLIENT_H
#define _MQTT_CLIENT_H

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace net
{
	class Stream;

	class MqttClient
	{
	public:
		enum class State { Stopped, Connecting, Connected, Failed };
		struct Settings
		{
			std::string host;
			int port = 1883;
			bool secure = false;					// over TLS
			int qos = 0;							// 1: a message is sent again until the broker acknowledges it
			std::string client_id, user, password;
			std::vector<std::string> topics;		// subscribed to, wildcards + and # allowed
			// The testament: published by the broker when the connection is lost without goodbye; none without a topic
			std::string will_topic, will_payload;
			bool will_retain = false;
		};
		~MqttClient() { stop(); }

		void start(const Settings& settings);
		void stop();
		State state() const { return _state; }
		// Why the last connection failed, in English for the log; empty while all goes well
		std::string error() const;
		// Sends a message once connected; dropped while there is no connection
		void publish(const std::string& topic, const std::string& payload, bool retain = false);
		// Messages received since the last call: topic, payload
		std::vector<std::pair<std::string, std::string>> take_messages();

		// Whether a topic matches a filter with the wildcards + (one level) and # (all the levels that follow)
		static bool matches(const std::string& filter, const std::string& topic);

	private:
		void run();
		bool session(Stream& stream);
		// Sends one message, and remembers it at quality of service 1
		bool send_message(Stream& stream, const std::string& topic, const std::string& flagged);

		Settings _settings;
		std::atomic<bool> _running{ false };
		std::atomic<State> _state{ State::Stopped };
		std::thread _thread;
		std::atomic<intptr_t> _socket{ -1 };
		// of the thread only: the messages not yet acknowledged (identifier, packet), kept across the connections
		std::vector<std::pair<uint16_t, std::string>> _unacked;
		uint16_t _packet_id = 1;
		void acknowledged(const std::string& answer);

		mutable std::mutex _lock;					// guards everything below, shared with the thread
		std::string _error;
		std::vector<std::pair<std::string, std::string>> _received, _outgoing;
	};
}

#endif
