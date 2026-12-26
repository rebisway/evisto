// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Everything is a widget. The widgets of a slide form a sequence: the flow goes to the next one, unless a widget jumps to
// another, named by its identifier. A widget can also refresh itself continuously, and hold other widgets (a group).
// A sequence holds no run state, so several threads can go through it.

#pragma once
#include "core/channels.h"
#include <any>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace core
{
	// "name", "!name", "score >= 10", "city == Paris"; an empty condition holds
	bool holds(const std::string& condition, const std::function<Value(const std::string&)>& read);

	// What the widgets declare of a channel
	struct ChannelInfo
	{
		enum class Type { Any, Switch, Number, Text };
		Type type = Type::Any;
		bool ranged = false;						// min and max apply
		double min = 0.0, max = 0.0;
		std::string unit;
		Value initial;							// monostate: no first value
		// False when a value is not of the type or is out of the range; no value always fits
		bool fits(const Value& value) const;
	};
	using ChannelInfos = std::map<std::string, ChannelInfo>;
	// The writes which give their first value back to the channels which declare one
	std::vector<Write> reset_writes(const ChannelInfos& channels);

	// What a step reads and writes while a thread is on it
	class Context
	{
	public:
		virtual ~Context() = default;
		virtual Value read(const std::string& channel) const = 0;
		virtual void write(Write write) = 0;
		// The next event of a channel; false when there is none
		virtual bool take(const std::string& channel, Value& value) = 0;
		virtual double elapsed() const = 0;		// seconds since the thread arrived on the widget
		// What a thread keeps for `key`, empty at first: shared by the widgets which give the same key
		virtual std::any& memory(const void* key) = 0;
		// Age in seconds of the last write of a channel (negative: never written), its time and whether it is forced
		virtual double age(const std::string&, double& time, bool& held) const { time = 0.0, held = false; return -1.0; }
		bool holds(const std::string& condition) const { return core::holds(condition, [this](const std::string& name) { return read(name); }); }
	};

	struct Flow
	{
		enum class Kind { Next, Jump, Call, Return, Wait, Stop, Enter, Fail };	// Enter: into a Group
		Kind kind = Kind::Next;
		std::string target;						// Jump, Call; Fail: the key of the message, if any
	};

	// Nothing here is specific to a kind of widget: each one overrides what it needs
	class Widget
	{
	public:
		virtual ~Widget() = default;
		std::string id;							// empty: no jump can reach it
		std::string origin;						// "slide/widget" from 1, the author of its writes; empty: its id
		std::string enabled;					// condition; a widget that is not enabled neither runs nor refreshes
		bool breakpoint = false;				// a controlled thread pauses before running it
		std::string probe;						// channel where a widget publishes what the view draws of it

		// When the flow arrives on the widget
		virtual Flow run(Context&) const { return {}; }

		// A continuous widget is refreshed at every tick of its thread, wherever the flow is, after the widgets which write
		// what it reads
		virtual bool continuous() const { return false; }
		// A latched widget is refreshed after the others, and what it writes is only seen once all latched widgets are: those
		// which share a clock advance together, whatever their order
		virtual bool latched() const { return false; }
		virtual std::vector<std::string> inputs() const { return {}; }
		virtual std::vector<std::string> outputs() const { return {}; }
		// Adds what is known of its channels; a channel already declared keeps what it has
		virtual void describe(ChannelInfos&) const {}
		// `state` belongs to the widget in the thread and is empty at first; `dt`: seconds since the previous tick
		virtual void update(Context&, std::any&, double) const {}
		// Instead of update() while the widget is not enabled
		virtual void idle(Context&, std::any&) const {}

		// Channel whose events the widget takes, and widgets it holds: a thread subscribes to them before it runs
		virtual std::string awaited() const { return {}; }
		virtual const class Sequence* children() const { return nullptr; }
	};

	class Sequence
	{
	public:
		template<class T> T& add(T widget, const std::string& id = std::string())
		{
			auto owned = std::make_unique<T>(std::move(widget));
			T& ref = *owned;
			add(std::unique_ptr<Widget>(std::move(owned)), id);
			return ref;
		}
		void add(std::unique_ptr<Widget> widget, const std::string& id = std::string())
		{
			widget->id = id;
			_widgets.push_back(std::move(widget));
		}
		size_t size() const { return _widgets.size(); }
		const Widget& at(size_t i) const { return *_widgets[i]; }
		// Position of the widget with this identifier; false when there is none, or more than one
		bool find(const std::string& id, size_t& position) const;

	private:
		std::vector<std::unique_ptr<Widget>> _widgets;
	};

	// Widgets of their own, such as a slide or a reusable part. A channel named inside a group belongs to it, under the name
	// "id/channel" outside, unless a port links it to a channel of the enclosing level. A group without an identifier shares
	// the channels of its level. A jump looks for its target in the group, then in the enclosing ones.
	struct Group : Widget
	{
		Sequence content;
		std::map<std::string, std::string> ports;	// name inside -> channel outside
		// Safe values of the outputs, under the names inside: written when the group is not enabled, and when a thread which
		// entered it ends, fails or is stopped
		std::map<std::string, Value> rest;
		std::vector<std::string> locals;		// names inside, emptied when a controlled thread starts again
		Flow run(Context&) const override { return { Flow::Kind::Enter, {} }; }
		const Sequence* children() const override { return &content; }
	};
}
