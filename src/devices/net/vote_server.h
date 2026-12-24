// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Live vote of the audience: a small web server on the local network. Phones open its page (through the QR code shown on
// the slide), see the question of the slide being presented and send one answer each. Nothing goes through the Internet.

#pragma once
#ifndef _VOTE_SERVER_H
#define _VOTE_SERVER_H

#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace net
{
	class VoteServer
	{
	public:
		~VoteServer() { stop(); }

		// Listens on every interface of the computer, on `port` or, when it is taken, on one of the next ones; false with
		// the reason when none can be used
		bool start(int port, std::string& error);
		int port() const { return _port; }
		void stop();
		bool running() const { return _running; }
		// http://<address on the local network>:<port>/ ; empty when the computer has no network
		std::string address() const { return _address; }

		// The question shown on the phones; an empty id closes the vote
		void set_poll(const std::string& id, const std::string& question, const std::vector<std::string>& options);
		// Forgets who voted for a poll whose results were cleared: everyone may answer again
		void reset_poll(const std::string& id);
		// Texts of the page in the language of the interface
		void set_texts(const std::string& waiting, const std::string& thanks, const std::string& closed);
		// Votes received since the last call: poll id and option
		std::vector<std::pair<std::string, int>> take_votes();

	private:
		void serve();
		void answer(intptr_t client);
		std::string state_json();

		std::atomic<bool> _running{ false };
		std::thread _thread;
		intptr_t _socket = -1;
		std::string _address;
		int _port = 0;

		std::mutex _lock;							// guards everything below, shared with the thread
		std::string _id, _question;
		std::vector<std::string> _options;
		std::string _waiting = "Waiting for the next question", _thanks = "Thank you!", _closed = "The vote is closed";
		std::set<std::pair<std::string, std::string>> _voters;	// poll id, token of the phone
		std::vector<std::pair<std::string, int>> _votes;
	};
}

#endif
