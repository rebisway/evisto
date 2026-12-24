// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets which direct the flow: assignment, jump and call, delay, waits and end

#pragma once
#include "core/sequence.h"

namespace core
{
	// Writes a value, or the value of the channel `from`
	struct Assign : Widget
	{
		Write write;
		std::string from;
		Assign(Write w, std::string source = std::string()) : write(std::move(w)), from(std::move(source)) {}
		Flow run(Context& context) const override;
	};

	// Jumps to a widget, or calls it when `call` is set, if the condition holds
	struct Jump : Widget
	{
		std::string target, condition;
		bool call = false;
		Jump(std::string to, std::string when = std::string(), bool as_call = false)
			: target(std::move(to)), condition(std::move(when)), call(as_call) {}
		Flow run(Context& context) const override;
	};

	// Back to the widget which follows the last call
	struct Return : Widget
	{
		Flow run(Context&) const override { return { Flow::Kind::Return, {} }; }
	};

	// Holds the flow for a time counted from its arrival
	struct Delay : Widget
	{
		double seconds;
		explicit Delay(double duration) : seconds(duration) {}
		Flow run(Context& context) const override;
	};

	// Holds the flow until the condition is true
	struct WaitFor : Widget
	{
		std::string condition;
		explicit WaitFor(std::string until) : condition(std::move(until)) {}
		Flow run(Context& context) const override;
	};

	// Waits for an event, and writes its value into the channel `into` when one is named
	struct WaitEvent : Widget
	{
		std::string channel, into;
		explicit WaitEvent(std::string event, std::string target = std::string()) : channel(std::move(event)), into(std::move(target)) {}
		Flow run(Context& context) const override;
		std::string awaited() const override { return channel; }
	};

	// Ends the thread
	struct End : Widget
	{
		Flow run(Context&) const override { return { Flow::Kind::Stop, {} }; }
	};
}
