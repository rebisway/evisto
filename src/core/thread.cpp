// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/thread.h"
#include <chrono>

namespace core
{
	std::string Thread::resolve(std::string name, size_t depth) const
	{
		if (name.empty())
			return name;
		for (size_t d = depth; d > 0 && !constant(name); d--)
		{
			const Group& group = *_stack[d].group;
			if (const auto port = group.ports.find(name); port != group.ports.end())
				name = port->second;
			else if (!group.id.empty())
				name = group.id + "/" + name;
		}
		return name;
	}

	Value Thread::read(const std::string& channel) const
	{
		const std::string name = resolve(channel, _stack.size() - 1);
		const auto it = _own.find(name);
		return it == _own.end() ? _snapshot->get(name) : it->second.value;
	}

	void Thread::subscribe()
	{
		const Sequence& sequence = *_stack.back().sequence;
		for (size_t i = 0; i < sequence.size(); i++)
		{
			const Step& step = sequence.at(i);
			if (const std::string name = resolve(step.awaited(), _stack.size() - 1); !name.empty() && !_events.count(name))
				_events[name] = _channels.subscribe(name);
			if (const Sequence* content = step.steps())
			{
				_stack.push_back({ content, 0, static_cast<const Group*>(&step) });
				subscribe();
				_stack.pop_back();
			}
		}
	}

	bool Thread::take(const std::string& channel, Value& value)
	{
		const auto it = _events.find(resolve(channel, _stack.size() - 1));
		if (it == _events.end() || !it->second->take(value))
			return false;
		_snapshot = _channels.snapshot();		// holds what was written before the event
		return true;
	}

	void Thread::write(Write w)
	{
		const Value current = read(w.channel);
		w.channel = resolve(w.channel, _stack.size() - 1);
		if (w.channel.empty() || constant(w.channel))
			return;
		if (w.operation != Write::Operation::Emit)
			_own[w.channel] = { applied(current, w), 0 };
		_writes.push_back(std::move(w));
	}

	void Thread::move(size_t position)
	{
		_stack.back().position = position;
		_fresh = true;
	}

	// The innermost group of the stack is at `depth`: its rest values are written
	void Thread::write_rest(size_t depth)
	{
		const std::vector<Frame> inner(_stack.begin() + depth + 1, _stack.end());
		_stack.resize(depth + 1);
		for (const auto& [name, value] : _stack.back().group->rest)
			write({ name, value });
		_stack.insert(_stack.end(), inner.begin(), inner.end());
	}

	bool Thread::suspended(double now)
	{
		const std::vector<Frame> all = _stack;
		for (size_t d = 1; d < all.size(); d++)
		{
			// the condition of a group is read at the level which holds it
			_stack.assign(all.begin(), all.begin() + d);
			const bool enabled = holds(all[d].group->enabled);
			_stack = all;
			if (enabled)
				continue;
			if (_suspended_at < 0.0)
			{
				_suspended_at = now;
				for (size_t inner = all.size() - 1; inner >= d; inner--)
					write_rest(inner);
			}
			return true;
		}
		if (_suspended_at >= 0.0)
			_arrived += now - _suspended_at, _suspended_at = -1.0;	// a delay does not run while suspended
		return false;
	}

	bool Thread::jump(const Flow& flow)
	{
		for (size_t d = _stack.size(); d-- > 0;)
		{
			size_t target = 0;
			if (!_stack[d].sequence->find(flow.target, target))
				continue;
			if (flow.kind == Flow::Kind::Call)
			{
				if (_returns.size() >= max_calls)
					return false;
				std::vector<Frame> back = _stack;
				++back.back().position;
				_returns.push_back(std::move(back));
			}
			_stack.resize(d + 1);
			move(target);
			return true;
		}
		return false;
	}

	// Queues the writes as one batch, followed by the rest values when the run is over
	void Thread::publish()
	{
		if (_state != State::Running)
		{
			for (const auto& [channel, value] : _rest)
				if (!channel.empty() && !constant(channel))
					_writes.push_back({ channel, value });
			_rest.clear();
		}
		if (_writes.empty())
			return;
		const uint64_t batch = _channels.post(std::move(_writes));
		_writes.clear();
		for (auto& [channel, own] : _own)
			if (own.batch == 0)
				own.batch = batch;
	}

	void Thread::stop()
	{
		if (_state != State::Running)
			return;
		_state = State::Done;
		publish();
	}

	void Thread::tick(double now)
	{
		if (_state != State::Running)
			return;
		_now = now;
		_snapshot = _channels.snapshot();
		std::erase_if(_own, [&](const auto& own) { return own.second.batch > 0 && own.second.batch <= _snapshot->batch; });

		for (int count = 0; count < budget && _state == State::Running && !suspended(now); count++)
		{
			const Frame frame = _stack.back();
			if (frame.position >= frame.sequence->size())
			{
				if (_stack.size() == 1)
					_state = State::Done;
				else
					_stack.pop_back(), next();
				continue;
			}
			if (_fresh)
				_arrived = now, _fresh = false;
			const Step& step = frame.sequence->at(frame.position);
			if (!holds(step.enabled))
			{
				if (const Group* group = dynamic_cast<const Group*>(&step))
				{
					_stack.push_back({ &group->content, 0, group });
					write_rest(_stack.size() - 1);
					_stack.pop_back();
				}
				next();
				continue;
			}
			const Flow flow = step.run(*this);
			if (flow.kind == Flow::Kind::Wait)
				break;
			switch (flow.kind)
			{
			case Flow::Kind::Next: next(); break;
			case Flow::Kind::Stop: _state = State::Done; break;
			case Flow::Kind::Enter:
			{
				const Group& group = static_cast<const Group&>(step);
				_stack.push_back({ &group.content, 0, &group });
				_fresh = true;
				for (const auto& [name, value] : group.rest)
					_rest[resolve(name, _stack.size() - 1)] = value;
				break;
			}
			case Flow::Kind::Return:
				if (_returns.empty())
					_state = State::Failed;
				else
					_stack = std::move(_returns.back()), _returns.pop_back(), _fresh = true;
				break;
			default:
				if (!jump(flow))
					_state = State::Failed;
				break;
			}
		}

		publish();
	}

	Runner::Runner(Thread& thread, double period)
	{
		_worker = std::thread([this, &thread, period] {
			using Clock = std::chrono::steady_clock;
			const auto start = Clock::now();
			auto next = start;
			while (!_stop && thread.state() == Thread::State::Running)
			{
				thread.tick(std::chrono::duration<double>(Clock::now() - start).count());
				next += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(period));
				std::this_thread::sleep_until(next);
			}
		});
	}

	void Runner::stop()
	{
		_stop = true;
		if (_worker.joinable())
			_worker.join();
	}
}
