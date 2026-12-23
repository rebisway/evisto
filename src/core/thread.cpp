// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/thread.h"
#include <chrono>

namespace core
{
	Value Thread::read(const std::string& channel) const
	{
		const auto it = _own.find(channel);
		return it == _own.end() ? _snapshot->get(channel) : it->second.value;
	}

	void Thread::write(Write w)
	{
		if (w.channel.empty() || constant(w.channel))
			return;
		_own[w.channel] = { applied(read(w.channel), w), 0 };
		_writes.push_back(std::move(w));
	}

	void Thread::move(size_t position)
	{
		_position = position;
		_fresh = true;
	}

	void Thread::tick(double now)
	{
		if (_state != State::Running)
			return;
		_now = now;
		_snapshot = _channels.snapshot();
		std::erase_if(_own, [&](const auto& own) { return own.second.batch <= _snapshot->batch; });

		for (int count = 0; count < budget && _state == State::Running; count++)
		{
			if (_position >= _sequence.size())
			{
				_state = State::Done;
				break;
			}
			if (_fresh)
				_arrived = now, _fresh = false;
			const Step& step = _sequence.at(_position);
			const Flow flow = holds(step.enabled) ? step.run(*this) : Flow();
			if (flow.kind == Flow::Kind::Wait)
				break;
			switch (flow.kind)
			{
			case Flow::Kind::Next: move(_position + 1); break;
			case Flow::Kind::Stop: _state = State::Done; break;
			case Flow::Kind::Return:
				if (_returns.empty())
					_state = State::Failed;
				else
					move(_returns.back()), _returns.pop_back();
				break;
			default:
			{
				size_t target = 0;
				if (!_sequence.find(flow.target, target) || (flow.kind == Flow::Kind::Call && _returns.size() >= max_calls))
				{
					_state = State::Failed;
					break;
				}
				if (flow.kind == Flow::Kind::Call)
					_returns.push_back(_position + 1);
				move(target);
				break;
			}
			}
		}

		if (_writes.empty())
			return;
		const uint64_t batch = _channels.post(std::move(_writes));
		_writes.clear();
		for (auto& [channel, own] : _own)
			if (own.batch == 0)
				own.batch = batch;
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
