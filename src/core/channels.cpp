// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/channels.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace core
{
	double number_of(const Value& value)
	{
		if (const double* d = std::get_if<double>(&value))
			return *d;
		if (const bool* b = std::get_if<bool>(&value))
			return *b ? 1.0 : 0.0;
		// a text which reads as a number counts as one
		if (const std::string* s = std::get_if<std::string>(&value))
			return std::strtod(s->c_str(), nullptr);
		return 0.0;
	}

	bool numbers_of(const Value& value, std::vector<double>& out)
	{
		if (const std::vector<double>* v = std::get_if<std::vector<double>>(&value))
			return out = *v, true;
		const std::string* text = std::get_if<std::string>(&value);
		if (!text || text->empty())
			return false;
		std::vector<double> numbers;
		for (const char* at = text->c_str();;)
		{
			char* end = nullptr;
			numbers.push_back(std::strtod(at, &end));
			if (end == at)
				return false;
			if (!*end)
				return out = std::move(numbers), true;
			if (*end != ',')
				return false;
			at = end + 1;
		}
	}

	bool truth(const Value& value)
	{
		if (const std::string* s = std::get_if<std::string>(&value))
			return !s->empty();
		if (const std::vector<double>* v = std::get_if<std::vector<double>>(&value))
			return !v->empty();
		return number_of(value) != 0.0;
	}

	Value resolved(const Value& a, const Value& b)
	{
		auto absent = [](const Value& v) { return std::holds_alternative<std::monostate>(v) || v == Value(Level::HighZ); };
		if (absent(a))
			return absent(b) ? Value(Level::HighZ) : b;
		if (absent(b) || a == b)
			return a;
		return Level::Unknown;
	}

	Value applied(const Value& current, const Write& write)
	{
		switch (write.operation)
		{
		case Write::Operation::Add: return number_of(current) + number_of(write.value);
		case Write::Operation::Toggle: return !truth(current);
		case Write::Operation::Default: return std::holds_alternative<std::monostate>(current) ? write.value : current;
		default: return write.value;
		}
	}

	Value arbitrated(const std::string& rule, const Sources& sources)
	{
		if (sources.empty())
			return {};
		if (rule == "min" || rule == "max" || rule == "sum")
		{
			double result = number_of(sources.front().second);
			for (size_t i = 1; i < sources.size(); i++)
			{
				const double v = number_of(sources[i].second);
				result = rule == "min" ? std::min(result, v) : rule == "max" ? std::max(result, v) : result + v;
			}
			return result;
		}
		if (rule.starts_with("priority:"))
			for (size_t at = 9; at < rule.size();)
			{
				const size_t end = std::min(rule.find(',', at), rule.size());
				const std::string author = rule.substr(at, end - at);
				for (const auto& [name, value] : sources)
					if (name == author)
						return value;
				at = end + 1;
			}
		return sources.back().second;
	}

	// Keeps what an author wrote as the latest of the sources; returns the value of the channel
	static Value arbitrate(Sources& sources, const std::string& rule, const Value& current, const Write& write)
	{
		const auto own = std::find_if(sources.begin(), sources.end(), [&](const auto& s) { return s.first == write.author; });
		// Add and Toggle change what the author had written
		const Value value = applied(own != sources.end() ? own->second : current, write);
		if (own != sources.end())
			sources.erase(own);
		if (!std::holds_alternative<std::monostate>(value) && (!rule.empty() || !std::holds_alternative<std::vector<double>>(value)))
			sources.push_back({ write.author, value });
		return rule.empty() ? applied(current, write) : arbitrated(rule, sources);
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

	// Numbers the batches from 1, so that a writer knows when a snapshot holds its own
	uint64_t Channels::post(std::vector<Write> writes)
	{
		std::lock_guard<std::mutex> lock(_mutex);
		_queue.push_back(std::move(writes));
		return ++_posted;
	}

	bool Subscription::take(Value& value)
	{
		std::lock_guard<std::mutex> lock(_mutex);
		if (_events.empty())
			return false;
		value = std::move(_events.front());
		_events.pop_front();
		return true;
	}

	std::shared_ptr<Subscription> Channels::subscribe(const std::string& channel)
	{
		auto subscription = std::make_shared<Subscription>();
		std::lock_guard<std::mutex> lock(_mutex);
		_subscribers.emplace(channel, subscription);
		return subscription;
	}

	// Events of subscriptions since released are dropped, and their entries removed with them
	void Channels::apply()
	{
		std::vector<std::vector<Write>> batches;
		std::shared_ptr<const Snapshot> previous;
		std::map<std::string, Value> held;
		std::map<std::string, std::string> rules;
		std::map<std::string, Limit> limits;
		const double time = elapsed();
		{
			std::lock_guard<std::mutex> lock(_mutex);
			// a value which the rate held back makes a batch of its own once its time has come
			for (const auto& [name, limited] : _limited)
				if (const auto it = _limits.find(name); it != _limits.end() && !_held.count(name) && due(limited, it->second, _snapshot->get(name), time))
				{
					_queue.push_back({});
					++_posted;
					break;
				}
			batches.swap(_queue);
			limits = _limits;
			held = _held;
			rules = _rules;
			previous = _snapshot;
		}
		if (batches.empty())
			return;
		// built without the lock: the writers and the readers are not blocked
		auto next = std::make_shared<Snapshot>(*previous);
		std::vector<const Write*> events;
		std::vector<std::pair<const Write*, Change>> done;		// every write, with its change if any
		for (const auto& batch : batches)
		{
			for (const Write& write : batch)
				if (write.operation == Write::Operation::Emit)
				{
					events.push_back(&write);
					done.push_back({ &write, { time, next->batch + 1, write.channel, write.author, write.value, true } });
				}
				else if (!write.channel.empty() && !constant(write.channel) && !held.count(write.channel))
				{
					const bool reset = write.author == reset_author;
					const Value before = next->get(write.channel);
					const auto limit = limits.find(write.channel);
					Limited* limited = limit == limits.end() ? nullptr : &_limited.try_emplace(write.channel, Limited{ before }).first->second;
					// Add and Toggle go on from what was written, published or not
					const Value latest = limited ? limited->value : before;
					Value written;
					Value& value = limited ? written : next->values[write.channel];
					const auto rule = rules.find(write.channel);
					if (reset)
						_sources.erase(write.channel), value = applied(latest, write);
					else if (write.operation == Write::Operation::Default)
						value = applied(latest, write);
					else
						value = arbitrate(_sources[write.channel], rule == rules.end() ? std::string() : rule->second, latest, write);
					if (limited)
					{
						limited->value = value, limited->author = write.author;
						// going back to a first value does not wait; the others are published below
						if (reset)
							next->values[write.channel] = value, limited->published = time;
						else
							value = before;
					}
					done.push_back({ &write, { time, next->batch + 1, value != before ? write.channel : std::string(), write.author, value } });
				}
			++next->batch;
		}
		// a rule which was just set or changed takes effect without a new write
		for (const auto& [name, rule] : rules)
			if (const auto it = _sources.find(name); it != _sources.end() && !it->second.empty() && !held.count(name))
			{
				if (const auto limited = _limited.find(name); limited != _limited.end())
					limited->second.value = arbitrated(rule, it->second);
				else
					next->values[name] = arbitrated(rule, it->second);
			}
		std::vector<Change> forced;			// the changes which no write made
		for (auto it = _limited.begin(); it != _limited.end();)
		{
			auto& [name, limited] = *it;
			const auto limit = limits.find(name);
			const bool removed = limit == limits.end();
			if (!held.count(name) && (removed ? next->get(name) != limited.value : due(limited, limit->second, next->get(name), time)))
			{
				next->values[name] = limited.value;
				limited.published = time;
				forced.push_back({ time, next->batch, name, limited.author, limited.value });
			}
			if (removed)
				it = _limited.erase(it);
			else
				++it;
		}
		for (const auto& [name, value] : held)
			if (next->get(name) != value)
			{
				next->values[name] = value;
				forced.push_back({ time, next->batch, name, "forced", value });
			}
		std::lock_guard<std::mutex> lock(_mutex);
		std::map<std::string, const Write*> set;					// last Set of each channel in this apply
		for (auto& [write, change] : done)
		{
			Trace& trace = _traces[write->channel];
			trace.author = write->author;
			trace.time = time;
			trace.batch = change.batch;
			++trace.writes;
			// the sources of an arbitrated channel do not conflict
			if (write->operation == Write::Operation::Set && !write->author.empty() && !rules.count(write->channel))
			{
				const Write*& last = set[write->channel];
				if (last && last->author != write->author && last->value != write->value)
					trace.other = last->author, ++trace.conflicts;
				last = write;
			}
			if (change.channel.empty() || change.channel.front() == '@')
				continue;
			_journal.push_back(std::move(change));
			if (_journal.size() > journal_size)
				_journal.pop_front();
		}
		for (Change& change : forced)
		{
			Trace& trace = _traces[change.channel];
			trace.author = change.author;
			trace.time = change.time;
			trace.batch = change.batch;
			_journal.push_back(std::move(change));
			if (_journal.size() > journal_size)
				_journal.pop_front();
		}
		_snapshot = std::move(next);
		// after the values, under the same lock: who takes an event finds the values written before it
		for (const Write* event : events)
		{
			auto [it, end] = _subscribers.equal_range(event->channel);
			while (it != end)
				if (const auto subscriber = it->second.lock())
				{
					std::lock_guard<std::mutex> queue(subscriber->_mutex);
					subscriber->_events.push_back(event->value);
					++it;
				}
				else
					it = _subscribers.erase(it);
		}
	}

	bool Channels::due(const Limited& limited, const Limit& limit, const Value& current, double time)
	{
		if (limited.value == current || (limit[0] > 0.0 && time - limited.published < 1.0 / limit[0]))
			return false;
		const double* to = std::get_if<double>(&limited.value);
		const double* from = std::get_if<double>(&current);
		return !to || !from || std::abs(*to - *from) >= limit[1];
	}

	void Channels::set_limits(const std::map<std::string, Limit>& limits)
	{
		{
			std::lock_guard<std::mutex> lock(_mutex);
			if (_limits == limits)
				return;
			_limits = limits;
		}
		post({});		// so that the next apply() publishes what waited
	}

	void Channels::set_rules(const std::map<std::string, std::string>& rules)
	{
		{
			std::lock_guard<std::mutex> lock(_mutex);
			if (_rules == rules)
				return;
			_rules = rules;
		}
		post({});		// so that the next apply() publishes it
	}

	const Sources& Channels::sources(const std::string& channel) const
	{
		static const Sources none;
		const auto it = _sources.find(channel);
		return it == _sources.end() ? none : it->second;
	}

	bool Channels::trace(const std::string& channel, Trace& out) const
	{
		std::lock_guard<std::mutex> lock(_mutex);
		const auto it = _traces.find(channel);
		if (it == _traces.end())
			return false;
		out = it->second;
		return true;
	}

	std::vector<Change> Channels::journal() const
	{
		std::lock_guard<std::mutex> lock(_mutex);
		return { _journal.begin(), _journal.end() };
	}

	std::vector<Change> Channels::journal_since(uint64_t& batch) const
	{
		std::lock_guard<std::mutex> lock(_mutex);
		auto first = _journal.end();
		while (first != _journal.begin() && (first - 1)->batch > batch)
			--first;
		batch = _snapshot->batch;
		return { first, _journal.end() };
	}

	void Channels::force(const std::string& channel, Value value)
	{
		if (channel.empty() || constant(channel))
			return;
		{
			std::lock_guard<std::mutex> lock(_mutex);
			_held[channel] = std::move(value);
		}
		post({});		// so that the next apply() publishes it
	}

	void Channels::release(const std::string& channel)
	{
		std::lock_guard<std::mutex> lock(_mutex);
		_held.erase(channel);
	}

	bool Channels::held(const std::string& channel) const
	{
		std::lock_guard<std::mutex> lock(_mutex);
		return _held.count(channel) != 0;
	}

	double Channels::elapsed() const
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - _start).count();
	}

	std::shared_ptr<const Snapshot> Channels::snapshot() const
	{
		std::lock_guard<std::mutex> lock(_mutex);
		return _snapshot;
	}
}
