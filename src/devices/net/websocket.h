// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A small WebSocket client for text messages, in a thread of its own; it connects again by itself when the server goes
// away. No TLS: ws:// only.

#pragma once
#ifndef _WEBSOCKET_H
#define _WEBSOCKET_H

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace net
{
	class WebSocket
	{
	public:
		enum class State { Stopped, Connecting, Connected, Failed };
		WebSocket() = default;
		~WebSocket() { stop(); }
		WebSocket(const WebSocket&) = delete;
		WebSocket& operator=(const WebSocket&) = delete;

		void start(const std::string& host, int port, const std::string& path);
		void stop();
		State state() const { return _state; }
		std::string error() const;
		// Sends a text message once connected; dropped while there is no connection
		void send(const std::string& text);
		// Messages received since the last call
		std::vector<std::string> take();

	private:
		void run();
		// One connection, until it breaks or is stopped; returns why it ended
		std::string session(intptr_t s);

		std::string _host, _path;
		int _port = 80;
		std::atomic<bool> _running{ false };
		std::atomic<State> _state{ State::Stopped };
		std::thread _thread;

		mutable std::mutex _lock;					// guards everything below, shared with the thread
		std::string _error;
		std::vector<std::string> _received, _outgoing;
	};
}

#endif
