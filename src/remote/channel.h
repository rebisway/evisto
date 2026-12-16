// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#ifndef REMOTE_CHANNEL_H
#define REMOTE_CHANNEL_H

// Local channel by which other programs of the same user drive the open window: a named pipe on Windows, a Unix socket
// elsewhere. Never the network. One connection = one request and its answer, each a line of text (JSON, see tools.h).

#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace remote
{
	// The side of the window. A thread waits for the requests; the window takes them one by one in its own thread.
	class Server
	{
	public:
		~Server() { stop(); }
		// False when another window of Evisto already listens
		bool start();
		void stop();
		bool running() const { return _running; }
		// The request waiting for an answer, once
		bool take(std::string& request);
		void answer(const std::string& text);

	private:
		void serve();								// the thread
		std::string exchange(const std::string& request);	// gives a request to the window and waits for its answer

		std::thread _thread;
		std::mutex _mutex;
		std::condition_variable _done;
		std::string _request, _answer;
		enum class State { Idle, Asked, Taken, Answered } _state = State::Idle;
		bool _running = false, _stopping = false;
#ifdef _WIN32
		void* _pipe = nullptr;
		void* _stop_event = nullptr;
#else
		int _socket = -1;
		int _stop_pipe[2] = { -1, -1 };
#endif
	};

	enum class CallResult { Done, NobodyListens, Failed };
	// The side of the other program: sends a request to the open window and waits for the answer
	CallResult call(const std::string& request, std::string& answer);
}

#endif
