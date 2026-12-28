// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A thread goes through a sequence and its groups: it holds the position and the return addresses.
// A group that stops being enabled while the thread is inside suspends it. A thread which ends, for any
// reason, leaves the outputs of the groups it entered at their rest values.
// The continuous widgets of the sequence and of its groups are refreshed by this thread at every tick, drivers first; a
// thread which holds some does not end at the last widget.
// A controlled thread waits for commands, sent as events to the channels "@name/run" (start, or stop when running),
// "@name/step" and "@name/reset". "@name/speed" sets its pace: 0 by steps only, 1 slow, 2 normal, 3 as fast as possible.
// It publishes "@name/state" (idle, running, paused, done, failed) and "@name/node", the widget about to run.
// tick() runs it from any caller (synchronous mode: tests, replay); a Runner calls it on a thread of its own.

#pragma once
#include "core/sequence.h"
#include <atomic>
#include <deque>
#include <set>
#include <thread>

namespace core
{
	class Thread : private Context
	{
	public:
		enum class State { Running, Done, Failed };
		// Widgets run by one tick at most, so that an endless loop does not hold the caller
		static constexpr int budget = 256;
		static constexpr size_t max_calls = 128;

		struct Control
		{
			std::string name;					// empty: the thread is not controlled and runs at once
			int speed = 2;						// while "@name/speed" has no value
		};

		// The events emitted from now on are kept for the widgets which await them
		Thread(const Sequence& sequence, Channels& channels, Control control);
		// Not controlled. An overload: GCC rejects '= {}' for a nested struct with member initializers
		Thread(const Sequence& sequence, Channels& channels) : Thread(sequence, channels, Control{}) {}
		// A step run by a controlled thread, with the values of the variables of its group after it
		struct Step
		{
			std::string node;
			std::map<std::string, Value> values;
		};
		static constexpr size_t max_history = 256;
		// The states of the widgets and the values of the channels, to come back to them. The position of the flow is not
		// kept, and the globals of a script stay as they are.
		struct Checkpoint
		{
			std::vector<std::pair<const void*, std::any>> states;
			std::map<const void*, std::any> memory;
			std::map<std::string, Value> values;
		};
		Checkpoint checkpoint() const;
		// Queues the values; the owner of the channels still has to apply them. For a checkpoint of this thread.
		void restore(const Checkpoint& saved);
		// The authors of the continuous widgets which depend on themselves: one of them reads the others one tick late
		const std::vector<std::string>& cycles() const { return _cycles; }
		// Time spent in a widget, in seconds; measured while profiling
		struct Cost
		{
			std::string author;
			uint64_t calls = 0;
			double total = 0.0, worst = 0.0;
		};
		void profile(bool on) { _profiling = on; _costs.clear(); }
		std::vector<Cost> costs() const;
		const std::deque<Step>& history() const { return _history; }

		// Takes the states of the continuous widgets of `previous` which are at the same place and of the same class, so that
		// a presentation can be read again while it runs
		void adopt(Thread& previous);
		// False once a tick can have no more effect
		bool alive() const { return !_control.name.empty() || _state == State::Running; }
		~Thread() { stop(); }
		// Ends the run and queues the rest values; the owner of the channels still has to apply them
		void stop();
		// Runs the widgets due at the time `now` (seconds), then queues their writes as one batch
		void tick(double now);
		State state() const { return _state; }
		size_t position() const { return _stack.back().position; }	// in the innermost group

	private:
		Value read(const std::string& channel) const override;
		void write(Write write) override;
		bool take(const std::string& channel, Value& value) override;
		// To the events awaited by the widgets of the innermost level, and of its groups
		void subscribe();
		double elapsed() const override { return _now - _arrived; }
		std::any& memory(const void* key) override { return _memory[key]; }
		double age(const std::string& channel, double& time, bool& held) const override;
		// One level of the position: the root sequence, then the groups entered
		struct Frame { const Sequence* sequence; size_t position; const Group* group; };

		enum class Mode { Idle, Running, Paused };
		void command(double now);
		void restart();
		void show();

		void move(size_t position);
		void next() { move(_stack.back().position + 1); }
		// Name in the channels of a name used at the level `depth`
		std::string resolve(std::string name, size_t depth) const;
		void write_rest(size_t depth);
		bool suspended(double now);
		bool jump(const Flow& flow);
		void publish();
		void collect();							// the continuous widgets of the innermost level and of its groups
		void order();
		void compute(double dt);

		// A continuous widget keeps its groups (`stack`) and its own state from a tick to the next
		struct Own { Value value; uint64_t batch; };
		struct Computed { const Widget* widget; std::vector<Frame> stack; std::any state; };

		Channels& _channels;
		Control _control;
		std::shared_ptr<Subscription> _run, _step, _reset;
		Mode _mode = Mode::Idle;
		bool _single = false;					// one step is asked
		double _next_step = 0.0;
		const Widget* _passed = nullptr;		// breakpoint which has already paused the thread
		std::string _shown_state, _shown_node, _shown_error;
		std::string _error;						// of the step which failed
		std::deque<Step> _history;
		std::shared_ptr<const Snapshot> _snapshot;
		// Values written by this thread, read until the snapshot holds their batch (0 while they are in _writes)
		std::map<std::string, Own> _own;
		// one subscription by awaited channel
		std::map<std::string, std::shared_ptr<Subscription>> _events;
		std::vector<Write> _writes;
		std::map<std::string, Value> _rest;		// of the groups entered, under the names in the channels
		std::vector<Frame> _stack;
		std::vector<Computed> _computed;		// continuous widgets, in the order of the calculation
		std::vector<std::string> _cycles;
		bool _profiling = false;
		std::map<const Widget*, Cost> _costs;
		// Runs `work` and counts its time to the widget while profiling
		template<class F> void timed(const Widget& widget, F&& work)
		{
			if (!_profiling)
				return work();
			const auto start = std::chrono::steady_clock::now();
			work();
			count(widget, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
		}
		void count(const Widget& widget, double seconds);
		std::map<const void*, std::any> _memory;
		bool _latching = false;					// the latched widgets are being refreshed
		const Widget* _current = nullptr;		// widget which is running, the author of the writes
		std::set<const Group*> _resting;		// disabled groups whose rest values are written
		double _last = -1.0;					// time of the previous tick
		// positions to come back to, one by call
		std::vector<std::vector<Frame>> _returns;
		double _now = 0.0, _arrived = 0.0;
		double _suspended_at = -1.0;			// negative: not suspended
		bool _fresh = true;						// the next step run sets the arrival time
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
