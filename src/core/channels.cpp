// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/channels.h"
#include <numbers>

namespace core
{
	double number_of(const Value& value)
	{
		if (const double* d = std::get_if<double>(&value))
			return *d;
		if (const bool* b = std::get_if<bool>(&value))
			return *b ? 1.0 : 0.0;
		return 0.0;
	}

	bool truth(const Value& value)
	{
		if (const std::string* s = std::get_if<std::string>(&value))
			return !s->empty();
		return number_of(value) != 0.0;
	}

	Value applied(const Value& current, const Write& write)
	{
		switch (write.operation)
		{
		case Write::Operation::Add: return number_of(current) + number_of(write.value);
		case Write::Operation::Toggle: return !truth(current);
		default: return write.value;
		}
	}

	const Value* constant(const std::string& name)
	{
		static const std::map<std::string, Value> constants = {
			{ "on", true }, { "off", false }, { "true", true }, { "false", false },
			{ "pi", std::numbers::pi }, { "tau", 2.0 * std::numbers::pi }, { "e", std::numbers::e }, { "g", 9.80665 } };
		const auto it = constants.find(name);
		return it == constants.end() ? nullptr : &it->second;
	}

	Value Snapshot::get(const std::string& name) const
	{
		if (const Value* v = constant(name))
			return *v;
		const auto it = values.find(name);
		return it == values.end() ? Value() : it->second;
	}

	uint64_t Channels::post(std::vector<Write> writes)
	{
		std::lock_guard<std::mutex> lock(_mutex);
		_queue.push_back(std::move(writes));
		return ++_posted;
	}

	void Channels::apply()
	{
		std::vector<std::vector<Write>> batches;
		std::shared_ptr<const Snapshot> previous;
		{
			std::lock_guard<std::mutex> lock(_mutex);
			batches.swap(_queue);
			previous = _snapshot;
		}
		if (batches.empty())
			return;
		// built without the lock: the writers and the readers are not blocked
		auto next = std::make_shared<Snapshot>(*previous);
		for (const auto& batch : batches)
		{
			for (const Write& write : batch)
				if (!write.channel.empty() && !constant(write.channel))
					next->values[write.channel] = applied(next->get(write.channel), write);
			++next->batch;
		}
		std::lock_guard<std::mutex> lock(_mutex);
		_snapshot = std::move(next);
	}

	std::shared_ptr<const Snapshot> Channels::snapshot() const
	{
		std::lock_guard<std::mutex> lock(_mutex);
		return _snapshot;
	}
}
