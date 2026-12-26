// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/thread.h"
#include <algorithm>
#include <chrono>
#include <typeinfo>

namespace core
{
	Thread::Thread(const Sequence& sequence, Channels& channels, Control control) : _channels(channels), _control(std::move(control)), _stack{ { &sequence, 0, nullptr } }
	{
		if (!_control.name.empty())
		{
			_run = channels.subscribe("@" + _control.name + "/run");
			_step = channels.subscribe("@" + _control.name + "/step");
			_reset = channels.subscribe("@" + _control.name + "/reset");
		}
		subscribe();
		collect();
		order();
	}

	void Thread::adopt(Thread& previous)
	{
		for (Computed& computed : _computed)
			for (Computed& old : previous._computed)
				if (!computed.widget->probe.empty() && old.widget->probe == computed.widget->probe && typeid(*old.widget) == typeid(*computed.widget))
					computed.state = std::move(old.state);
	}

	Thread::Checkpoint Thread::checkpoint() const
	{
		Checkpoint saved;
		for (const Computed& computed : _computed)
			saved.states.emplace_back(computed.widget, computed.state);
		saved.memory = _memory;
		saved.values = _channels.snapshot()->values;
		return saved;
	}

	void Thread::restore(const Checkpoint& saved)
	{
		for (Computed& computed : _computed)
			for (const auto& [widget, state] : saved.states)
				if (widget == computed.widget)
					computed.state = state;
		_memory = saved.memory;
		_own.clear();
		std::vector<Write> writes;
		for (const auto& [name, value] : _channels.snapshot()->values)
			if (!saved.values.count(name) && !name.starts_with('@'))
				writes.push_back({ name, {}, Write::Operation::Set, "application" });	// written since
		for (const auto& [name, value] : saved.values)
			if (!name.starts_with('@'))
				writes.push_back({ name, value, Write::Operation::Set, "application" });
		_channels.post(std::move(writes));
	}

	void Thread::count(const Widget& widget, double seconds)
	{
		Cost& cost = _costs[&widget];
		cost.author = widget.origin.empty() ? widget.id : widget.origin;
		++cost.calls;
		cost.total += seconds;
		cost.worst = std::max(cost.worst, seconds);
	}

	std::vector<Thread::Cost> Thread::costs() const
	{
		std::vector<Cost> list;
		for (const auto& [widget, cost] : _costs)
			list.push_back(cost);
		return list;
	}

	// Back to the first widget, as a new thread
	void Thread::restart()
	{
		_stack.resize(1);
		move(0);
		_returns.clear();
		_memory.clear();
		_history.clear();
		_error.clear();
		_computed.clear();
		_resting.clear();
		collect();
		order();
		const Sequence& root = *_stack.back().sequence;
		for (size_t i = 0; i < root.size(); i++)
			if (const Group* group = dynamic_cast<const Group*>(&root.at(i)))
			{
				_stack.push_back({ &group->content, 0, group });
				for (const std::string& name : group->locals)
					write({ name, {} });
				_stack.pop_back();
			}
		_state = State::Running;
		_suspended_at = -1.0;
		_passed = nullptr;
		_next_step = 0.0;
	}

	// The commands received since the previous tick
	void Thread::command(double now)
	{
		auto received = [](Subscription& events) {
			Value value;
			bool any = false;
			while (events.take(value))
				any = true;
			return any;
		};
		const Value set = _snapshot->get("@" + _control.name + "/speed");
		const int speed = std::holds_alternative<std::monostate>(set) ? _control.speed : (int)number_of(set);
		_single = false;
		if (received(*_reset))
			restart(), _mode = Mode::Paused;
		const bool over = _state != State::Running || _mode == Mode::Idle;
		if (received(*_run))
		{
			if (_mode == Mode::Running && !over)
				_mode = Mode::Idle;
			else
			{
				if (over)
					restart();
				_mode = speed != 0 ? Mode::Running : Mode::Paused;
				_next_step = now;
			}
		}
		if (received(*_step))
		{
			if (_state != State::Running || _mode == Mode::Idle)
				restart();
			_mode = Mode::Paused;
			_single = true;
		}
	}

	// What the view reads of a controlled thread, written only when it changes
	void Thread::show()
	{
		std::string state = _state == State::Done ? "done" : _state == State::Failed ? "failed"
			: _mode == Mode::Running ? "running" : _mode == Mode::Paused ? "paused" : "idle";
		std::string node;
		if (state == "running" || state == "paused")
		{
			const Frame& frame = _stack.back();
			if (frame.position < frame.sequence->size())
			{
				const Widget* widget = &frame.sequence->at(frame.position);
				while (widget->children() && widget->children()->size())
					widget = &widget->children()->at(0);
				node = widget->id;
			}
		}
		if (state != _shown_state)
			_writes.push_back({ "@" + _control.name + "/state", _shown_state = state });
		if (_error != _shown_error)
			_writes.push_back({ "@" + _control.name + "/error", _shown_error = _error });
		if (node != _shown_node)
			_writes.push_back({ "@" + _control.name + "/node", _shown_node = node });
	}

	std::string Thread::resolve(std::string name, size_t depth) const
	{
		if (name.empty() || name.front() == '@')
			return name;				// the channels of the threads and of the view belong to no group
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

	// Groups are visited as if the thread were inside, to resolve the names they declare
	void Thread::subscribe()
	{
		const Sequence& sequence = *_stack.back().sequence;
		for (size_t i = 0; i < sequence.size(); i++)
		{
			const Widget& widget = sequence.at(i);
			if (const std::string name = resolve(widget.awaited(), _stack.size() - 1); !name.empty() && !_events.count(name))
				_events[name] = _channels.subscribe(name);
			if (const Sequence* content = widget.children())
			{
				_stack.push_back({ content, 0, static_cast<const Group*>(&widget) });
				subscribe();
				_stack.pop_back();
			}
		}
	}

	// Lists the continuous widgets with the groups which lead to each, and notes the rest values of those groups
	void Thread::collect()
	{
		const Sequence& sequence = *_stack.back().sequence;
		for (size_t i = 0; i < sequence.size(); i++)
		{
			const Widget& widget = sequence.at(i);
			if (widget.continuous())
			{
				_computed.push_back({ &widget, _stack, {} });
				for (size_t d = 1; d < _stack.size(); d++)
					for (const auto& [name, value] : _stack[d].group->rest)
						_rest[resolve(name, d)] = value;
			}
			if (const Sequence* content = widget.children())
			{
				_stack.push_back({ content, 0, static_cast<const Group*>(&widget) });
				collect();
				_stack.pop_back();
			}
		}
	}

	// Drivers before driven; the declared order is kept between independent nodes and inside a loop
	void Thread::order()
	{
		const std::vector<Frame> root = _stack;
		auto names = [&](const Computed& computed, const std::vector<std::string>& local) {
			std::set<std::string> result;
			_stack = computed.stack;
			for (const std::string& name : local)
				if (!name.empty() && !constant(name))
					result.insert(resolve(name, _stack.size() - 1));
			return result;
		};
		std::vector<std::set<std::string>> reads, writes;
		for (const Computed& computed : _computed)
			{
			// a latched widget is read one tick later: nothing waits for it
			reads.push_back(names(computed, computed.widget->inputs()));
			writes.push_back(computed.widget->latched() ? std::set<std::string>() : names(computed, computed.widget->outputs()));
		}
		_stack = root;

		// a widget is in a cycle when what it writes comes back to what it reads
		auto feeds = [&](size_t from, size_t to) {
			return from != to && std::any_of(reads[to].begin(), reads[to].end(), [&](const std::string& n) { return writes[from].count(n) > 0; });
		};
		_cycles.clear();
		for (size_t i = 0; i < _computed.size(); i++)
		{
			std::vector<bool> reached(_computed.size(), false);
			std::vector<size_t> next{ i };
			while (!next.empty() && !reached[i])
			{
				const size_t from = next.back();
				next.pop_back();
				for (size_t to = 0; to < _computed.size(); to++)
					if (!reached[to] && feeds(from, to))
						reached[to] = true, next.push_back(to);
			}
			if (reached[i])
				_cycles.push_back(_computed[i].widget->origin);
		}

		std::vector<Computed> sorted;
		std::vector<bool> done(_computed.size(), false);
		auto waits = [&](size_t i) {
			for (size_t j = 0; j < _computed.size(); j++)
				if (j != i && !done[j] && std::any_of(reads[i].begin(), reads[i].end(), [&](const std::string& n) { return writes[j].count(n) > 0; }))
					return true;
			return false;
		};
		while (sorted.size() < _computed.size())
		{
			size_t pick = _computed.size();
			for (size_t i = 0; i < _computed.size() && pick == _computed.size(); i++)
				if (!done[i] && !waits(i))
					pick = i;
			for (size_t i = 0; i < _computed.size() && pick == _computed.size(); i++)
				if (!done[i])
					pick = i;					// a loop: one step of delay
			done[pick] = true;
			sorted.push_back(_computed[pick]);
		}
		_computed = std::move(sorted);
	}

	// One refresh of the continuous widgets, each within the frames of its own groups
	void Thread::compute(double dt)
	{
		const std::vector<Frame> position = _stack;
		const size_t first = _writes.size();
		std::vector<Computed*> turn;
		for (const bool latched : { false, true })
			for (Computed& computed : _computed)
				if (computed.widget->latched() == latched)
					turn.push_back(&computed);
		for (Computed* next_computed : turn)
		{
			Computed& computed = *next_computed;
			_latching = computed.widget->latched();
			const std::vector<Frame>& stack = computed.stack;
			bool active = true;
			for (size_t d = 1; d < stack.size() && active; d++)
			{
				_stack.assign(stack.begin(), stack.begin() + d);
				active = holds(stack[d].group->enabled);
				_stack = stack;
				if (active)
					_resting.erase(stack[d].group);
				else if (_resting.insert(stack[d].group).second)
					write_rest(d);
			}
			if (!active)
				continue;
			_stack = stack;
			_current = computed.widget;
			const bool enabled = holds(computed.widget->enabled);
			timed(*computed.widget, [&] {
				if (enabled)
					computed.widget->update(*this, computed.state, dt);
				else
					computed.widget->idle(*this, computed.state);
			});
		}
		_latching = false;
		_current = nullptr;
		// the latched writes are now seen by the steps of this tick
		for (size_t i = first; i < _writes.size(); i++)
			if (const Write& w = _writes[i]; w.operation == Write::Operation::Set)
				_own[w.channel] = { w.value, 0 };
		_stack = position;
	}

	// Events are subscribed under the names in the channels
	bool Thread::take(const std::string& channel, Value& value)
	{
		const auto it = _events.find(resolve(channel, _stack.size() - 1));
		if (it == _events.end())
		{
			// a channel nothing declared, asked by a script: listened from now on
			const std::string name = resolve(channel, _stack.size() - 1);
			if (!name.empty())
				_events[name] = _channels.subscribe(name);
			return false;
		}
		if (!it->second->take(value))
			return false;
		_snapshot = _channels.snapshot();		// holds what was written before the event
		return true;
	}

	double Thread::age(const std::string& channel, double& time, bool& held) const
	{
		const std::string name = resolve(channel, _stack.size() - 1);
		held = _channels.held(name);
		Trace trace;
		const bool written = _channels.trace(name, trace);
		time = written ? trace.time : 0.0;
		return written ? std::max(_channels.elapsed() - trace.time, 0.0) : -1.0;
	}

	// The thread reads its own write at once, the others after the owner has applied it
	void Thread::write(Write w)
	{
		const Value current = read(w.channel);
		w.channel = resolve(w.channel, _stack.size() - 1);
		if (w.channel.empty() || constant(w.channel))
			return;
		if (w.operation != Write::Operation::Emit && !_latching)
			_own[w.channel] = { applied(current, w), 0 };
		if (_current && w.author.empty())
			w.author = _current->origin.empty() ? _current->id : _current->origin;
		_writes.push_back(std::move(w));
	}

	// The arrival time is taken at the next step run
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

	// True while a group around the position is not enabled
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

	// The innermost level which holds the target; a call records where to come back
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
		_control.name.clear();
		if (_state != State::Running)
			return;
		_state = State::Done;
		publish();
	}

	// Refreshes the continuous widgets, then runs steps until one waits or the budget of the tick is spent
	void Thread::tick(double now)
	{
		if (!alive())
			return;
		_now = now;
		_snapshot = _channels.snapshot();
		std::erase_if(_own, [&](const auto& own) { return own.second.batch > 0 && own.second.batch <= _snapshot->batch; });
		const bool controlled = !_control.name.empty();
		if (controlled)
			command(now);
		// a late tick does not make a jump
		const double dt = _last < 0.0 ? 0.0 : std::clamp(now - _last, 0.0, 0.1);
		_last = now;
		if (_state == State::Running)
			compute(dt);

		const Value set = controlled ? _snapshot->get("@" + _control.name + "/speed") : Value();
		const int speed = std::holds_alternative<std::monostate>(set) ? _control.speed : (int)number_of(set);
		// a controlled thread runs one widget at a time, unless as fast as possible
		const bool paced = controlled && speed != 3;
		int allowed = !controlled ? budget : _single ? 1 : _mode != Mode::Running ? 0 : !paced ? budget : now >= _next_step ? 1 : 0;

		for (int count = 0; count < budget && allowed > 0 && _state == State::Running && !suspended(now); count++)
		{
			const Frame frame = _stack.back();
			if (frame.position >= frame.sequence->size())
			{
				if (_stack.size() == 1)
				{
					if (!_computed.empty())
						break;					// the continuous widgets keep the thread running
					_state = State::Done;
				}
				else
					_stack.pop_back(), next();
				continue;
			}
			if (_fresh)
				_arrived = now, _fresh = false;
			const Widget& step = frame.sequence->at(frame.position);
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
			if (controlled && step.breakpoint && !_single && _passed != &step)
			{
				_passed = &step, _mode = Mode::Paused;
				break;
			}
			_current = &step;
			Flow flow;
			if (step.children())
				flow = step.run(*this);		// entering a group costs nothing of its own
			else
				timed(step, [&] { flow = step.run(*this); });
			_current = nullptr;
			if (flow.kind == Flow::Kind::Wait)
				break;
			// entering a group is not a step of its own
			if (controlled && flow.kind != Flow::Kind::Enter)
			{
				--allowed;
				_passed = nullptr;
				if (paced)
					_next_step = now + (speed == 1 ? 1.0 : 0.15);
			}
			if (controlled && flow.kind != Flow::Kind::Enter && flow.kind != Flow::Kind::Fail)
			{
				Step done{ step.id, {} };
				if (frame.group)
					for (const std::string& name : frame.group->locals)
						if (const Value value = read(name); !std::holds_alternative<std::monostate>(value))
							done.values[name] = value;
				if (_history.size() >= max_history)
					_history.pop_front();
				_history.push_back(std::move(done));
			}
			switch (flow.kind)
			{
			case Flow::Kind::Next: next(); break;
			case Flow::Kind::Stop: _state = State::Done; break;
			case Flow::Kind::Fail: _state = State::Failed, _error = flow.target; break;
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
					_state = State::Failed, _error = "ALGO_BAD_LINK";
				else
					_stack = std::move(_returns.back()), _returns.pop_back(), _fresh = true;
				break;
			default:
				if (!jump(flow))
					_state = State::Failed, _error = "ALGO_BAD_LINK";
				break;
			}
		}

		if (controlled)
			show();
		publish();
	}

	// Ticks on a fixed schedule: the time of a tick does not shift the next ones
	Runner::Runner(Thread& thread, double period)
	{
		_worker = std::thread([this, &thread, period] {
			using Clock = std::chrono::steady_clock;
			const auto start = Clock::now();
			auto next = start;
			while (!_stop && thread.alive())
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
