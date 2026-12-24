// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The widgets of a slide as a sequence of steps: the flow goes to the next one, unless a step jumps to another, named by
// its identifier. A step can be a group of steps. A sequence holds no run state, so several threads can go through it.

#pragma once
#include "core/channels.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace core
{
	// What a step reads and writes while a thread is on it
	class Context
	{
	public:
		virtual ~Context() = default;
		virtual Value read(const std::string& channel) const = 0;
		virtual void write(Write write) = 0;
		// The next event of a channel; false when there is none
		virtual bool take(const std::string& channel, Value& value) = 0;
		virtual double elapsed() const = 0;		// seconds since the thread arrived on the step
		// "name" or "!name"; an empty condition holds
		bool holds(const std::string& condition) const;
	};

	struct Flow
	{
		enum class Kind { Next, Jump, Call, Return, Wait, Stop, Enter, Fail };	// Enter: into a Group
		Kind kind = Kind::Next;
		std::string target;						// Jump, Call
	};

	class Step
	{
	public:
		virtual ~Step() = default;
		virtual Flow run(Context& context) const = 0;
		std::string id;							// empty: no jump can reach it
		std::string enabled;					// condition; the flow passes over a step that is not enabled
		// Channel whose events the step takes, and steps it holds: a thread subscribes to them before it runs
		virtual std::string awaited() const { return {}; }
		virtual const class Sequence* steps() const { return nullptr; }
	};

	// A node computed continuously: at every tick of its thread, wherever the flow is
	class Continuous
	{
	public:
		virtual ~Continuous() = default;
		std::string enabled;					// condition
		// Channels read and written: a node is computed after those which write what it reads
		virtual std::vector<std::string> inputs() const = 0;
		virtual std::vector<std::string> outputs() const = 0;
		// `state` belongs to the node in the thread and starts at 0; `dt`: seconds since the previous tick
		virtual void compute(Context& context, double& state, double dt) const = 0;
		// Instead of compute() while the node is not enabled
		virtual void idle(Context&, double&) const {}
	};

	class Sequence
	{
	public:
		template<class T> T& add(T step, const std::string& id = std::string())
		{
			auto owned = std::make_unique<T>(std::move(step));
			owned->id = id;
			T& ref = *owned;
			_steps.push_back(std::move(owned));
			return ref;
		}
		template<class T> T& add_node(T node)
		{
			auto owned = std::make_unique<T>(std::move(node));
			T& ref = *owned;
			_nodes.push_back(std::move(owned));
			return ref;
		}
		const std::vector<std::unique_ptr<Continuous>>& nodes() const { return _nodes; }
		size_t size() const { return _steps.size(); }
		const Step& at(size_t i) const { return *_steps[i]; }
		// Position of the step with this identifier; false when there is none, or more than one
		bool find(const std::string& id, size_t& position) const;

	private:
		std::vector<std::unique_ptr<Step>> _steps;
		std::vector<std::unique_ptr<Continuous>> _nodes;
	};

	// Steps of their own, such as a slide or a reusable part. A channel named inside a group belongs to it, under the name
	// "id/channel" outside, unless a port links it to a channel of the enclosing level. A group without an identifier shares
	// the channels of its level. A jump looks for its target in the group, then in the enclosing ones.
	struct Group : Step
	{
		Sequence content;
		std::map<std::string, std::string> ports;	// name inside -> channel outside
		// Safe values of the outputs, under the names inside: written when the group is not enabled, and when a thread which
		// entered it ends, fails or is stopped
		std::map<std::string, Value> rest;
		Flow run(Context&) const override { return { Flow::Kind::Enter, {} }; }
		const Sequence* steps() const override { return &content; }
	};

	// ---- Steps of flow ----

	// Writes a value, or the value of the channel `from`
	struct Assign : Step
	{
		Write write;
		std::string from;
		Assign(Write w, std::string source = std::string()) : write(std::move(w)), from(std::move(source)) {}
		Flow run(Context& context) const override;
	};

	// Jumps to a step, or calls it when `call` is set, if the condition holds
	struct Jump : Step
	{
		std::string target, condition;
		bool call = false;
		Jump(std::string to, std::string when = std::string(), bool as_call = false)
			: target(std::move(to)), condition(std::move(when)), call(as_call) {}
		Flow run(Context& context) const override;
	};

	struct Return : Step
	{
		Flow run(Context&) const override { return { Flow::Kind::Return, {} }; }
	};

	struct Delay : Step
	{
		double seconds;
		explicit Delay(double duration) : seconds(duration) {}
		Flow run(Context& context) const override;
	};

	struct WaitFor : Step
	{
		std::string condition;
		explicit WaitFor(std::string until) : condition(std::move(until)) {}
		Flow run(Context& context) const override;
	};

	// Waits for an event, and writes its value into the channel `into` when one is named
	struct WaitEvent : Step
	{
		std::string channel, into;
		explicit WaitEvent(std::string event, std::string target = std::string()) : channel(std::move(event)), into(std::move(target)) {}
		Flow run(Context& context) const override;
		std::string awaited() const override { return channel; }
	};

	struct End : Step
	{
		Flow run(Context&) const override { return { Flow::Kind::Stop, {} }; }
	};
}
