// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Channels shared between threads. No thread touches the values: writes are queued in batches, one owner applies them and
// publishes an immutable snapshot, which the readers keep as long as they need it. An event is not a value: it is handed
// once to the queue of every subscriber of its channel.

#pragma once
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
	// monostate: the channel has no value
	using Value = std::variant<std::monostate, bool, double, std::string>;

	double number_of(const Value& value);	// a boolean is 0 or 1, a text the number it starts with; 0 otherwise
	bool truth(const Value& value);			// true for a number other than 0 and for a text that is not empty

	struct Write
	{
		// Add and Toggle are applied to the latest value, so that concurrent writers lose nothing; Emit sends an event;
		// Default sets a channel which has no value yet
		enum class Operation { Set, Add, Toggle, Emit, Default };
		std::string channel;
		Value value;
		Operation operation = Operation::Set;
	};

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

	// The events of one channel received by one reader and not taken yet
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

	private:
		mutable std::mutex _mutex;			// protects what follows
		std::vector<std::vector<Write>> _queue;
		uint64_t _posted = 0;
		std::multimap<std::string, std::weak_ptr<Subscription>> _subscribers;
		std::shared_ptr<const Snapshot> _snapshot = std::make_shared<Snapshot>();
	};
}
