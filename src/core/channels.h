// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Channels shared between threads. No thread touches the values: writes are queued in batches, one owner applies them and
// publishes an immutable snapshot, which the readers keep as long as they need it. An event is not a value: it is handed
// once to the queue of every subscriber of its channel.

#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

namespace core
{
	// States of a binary signal besides 0 and 1: nothing drives it, or what does is not known
	enum class Level { HighZ, Unknown };

	// A MIDI message is an event of the channel "midi:BUS" whose value is the vector of its three bytes
	inline const char* const midi_prefix = "midi:";

	// monostate: the channel has no value. A vector is a whole signal or table of numbers.
	using Value = std::variant<std::monostate, bool, double, std::string, Level, std::vector<double>>;

	// Value of a wire with two drivers: a high impedance leaves the other one, two different values are unknown
	Value resolved(const Value& a, const Value& b);

	double number_of(const Value& value);	// a boolean is 0 or 1, a text the number it starts with; 0 otherwise
	// The numbers of a vector, or of a list of a script, seen by the channels as the text "1, 2, 3"; false otherwise
	bool numbers_of(const Value& value, std::vector<double>& out);
	bool truth(const Value& value);			// true for a number other than 0 and for a text or a vector that is not empty

	struct Write
	{
		// Add and Toggle are applied to the latest value, so that concurrent writers lose nothing; Emit sends an event;
		// Default sets a channel which has no value
		enum class Operation { Set, Add, Toggle, Emit, Default };
		std::string channel;
		Value value;
		Operation operation = Operation::Set;
		std::string author = {};				// who writes: "slide/widget", the id of a node, "application" or "script"
	};

	// What is known of the writes of a channel
	struct Trace
	{
		std::string author;						// of the last write
		double time = 0.0;						// of the last write, seconds since the channels were made
		uint64_t batch = 0;
		uint64_t writes = 0;
		// Two authors which set different values before the same apply(): the loser and how often it happened
		std::string other;
		uint64_t conflicts = 0;
	};

	// One change of a value, or one event
	struct Change
	{
		double time = 0.0;
		uint64_t batch = 0;
		std::string channel, author;
		Value value;
		bool event = false;
	};

	// Author whose Set replaces the value of a channel and forgets what its sources wrote
	inline const char* const reset_author = "reset";

	// How often a channel may change, per second, and the smallest change of a number it takes; 0 for no limit
	using Limit = std::array<double, 2>;

	// The last value of each source of a channel, the latest written at the back
	using Sources = std::vector<std::pair<std::string, Value>>;

	// The value a rule makes of the sources: "min", "max", "sum", or "priority:author,author" (the first of the list which
	// wrote wins, else the last written). An empty rule keeps the last written. No value without any source.
	Value arbitrated(const std::string& rule, const Sources& sources);

	// Value of a channel after a write
	Value applied(const Value& current, const Write& write);

	// Read only channels which every node can use: on, off, true, false, pi, tau, e, g
	const Value* constant(const std::string& name);

	struct Snapshot
	{
		std::map<std::string, Value> values;
		uint64_t batch = 0;					// number of the last batch applied
		Value get(const std::string& name) const;
	};

	// The events of one channel received by one reader
	class Subscription
	{
	public:
		// The oldest event and the value it carries; false when there is none. Any thread.
		bool take(Value& value);

	private:
		friend class Channels;
		std::mutex _mutex;
		std::deque<Value> _events;
	};

	class Channels
	{
	public:
		// Queues writes, applied together and in order; returns the number of the batch. Any thread.
		uint64_t post(std::vector<Write> writes);
		// Applies the queued batches and publishes the result. Owner thread only.
		void apply();
		// The values published by the last apply(). Any thread.
		std::shared_ptr<const Snapshot> snapshot() const;
		// Receives the events of a channel applied from now on, until the subscription is released. Any thread.
		std::shared_ptr<Subscription> subscribe(const std::string& channel);
		// False when the channel has never been written. Any thread.
		bool trace(const std::string& channel, Trace& out) const;
		// The last changes and events, the oldest first. Any thread.
		std::vector<Change> journal() const;
		// Debugging: a held channel keeps this value and ignores the writes until it is released. Any thread.
		void force(const std::string& channel, Value value);
		void release(const std::string& channel);
		bool held(const std::string& channel) const;
		// Arbitration rules by channel, see arbitrated(); applied by the next apply(). Any thread.
		void set_rules(const std::map<std::string, std::string>& rules);
		// Limits by channel. A change held back by the rate is published once its time has come. Any thread.
		void set_limits(const std::map<std::string, Limit>& limits);
		// Who wrote the channel and what. Owner thread only.
		const Sources& sources(const std::string& channel) const;
		// Seconds since the channels were made, the time of the traces and of the journal
		double elapsed() const;
		// Those of the batches after `batch`, which becomes the last one. The channels "@..." are not kept in the journal.
		std::vector<Change> journal_since(uint64_t& batch) const;
		static constexpr size_t journal_size = 1000;

	private:
		// What was last written to a limited channel, published or not
		struct Limited
		{
			Value value;
			std::string author;
			double published = -1e9;		// time of its last change
		};
		// True when a value waits in `limited` and may be published at `time`
		static bool due(const Limited& limited, const Limit& limit, const Value& current, double time);

		mutable std::mutex _mutex;			// protects what follows
		std::vector<std::vector<Write>> _queue;
		uint64_t _posted = 0;
		std::multimap<std::string, std::weak_ptr<Subscription>> _subscribers;
		std::shared_ptr<const Snapshot> _snapshot = std::make_shared<Snapshot>();
		std::map<std::string, Trace> _traces;
		std::deque<Change> _journal;
		std::map<std::string, Value> _held;
		std::map<std::string, std::string> _rules;
		std::map<std::string, Limit> _limits;
		std::map<std::string, Limited> _limited;	// of the owner thread
		std::map<std::string, Sources> _sources;	// of the owner thread; vectors are not kept without a rule
		const std::chrono::steady_clock::time_point _start = std::chrono::steady_clock::now();
	};
}
