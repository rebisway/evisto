// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A thread goes through a sequence: it holds the position, the return addresses and the writes not published yet.
// tick() runs it from any caller (synchronous mode: tests, replay); a Runner calls it on a thread of its own.

#pragma once
#include "core/sequence.h"
#include <atomic>
#include <thread>

namespace core
{
	class Thread : private Context
	{
	public:
		enum class State { Running, Done, Failed };
		// Steps run by one tick at most, so that an endless loop does not hold the caller
		static constexpr int budget = 256;
		static constexpr size_t max_calls = 128;

		Thread(const Sequence& sequence, Channels& channels) : _sequence(sequence), _channels(channels) {}
		// Runs the steps due at the time `now` (seconds), then queues their writes as one batch
		void tick(double now);
		State state() const { return _state; }
		size_t position() const { return _position; }

	private:
		Value read(const std::string& channel) const override;
		void write(Write write) override;
		double elapsed() const override { return _now - _arrived; }
		void move(size_t position);

		struct Own { Value value; uint64_t batch; };

		const Sequence& _sequence;
		Channels& _channels;
		std::shared_ptr<const Snapshot> _snapshot;
		// Values written by this thread, read until the snapshot holds their batch; 0: not queued yet
		std::map<std::string, Own> _own;
		std::vector<Write> _writes;
		std::vector<size_t> _returns;
		size_t _position = 0;
		double _now = 0.0, _arrived = 0.0;
		bool _fresh = true;						// the arrival time of the position is not set yet
		State _state = State::Running;
	};

	// Ticks a Thread at a fixed period on a system thread; the Thread must not be used elsewhere until stop()
	class Runner
	{
	public:
		Runner(Thread& thread, double period);
		~Runner() { stop(); }
		void stop();

	private:
		std::atomic<bool> _stop{ false };
		std::thread _worker;
	};
}
