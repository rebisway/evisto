// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Blocks of calculation: they read up to three inputs and write one channel at each tick

#pragma once
#include "core/widgets/input.h"
#include "core/widgets/source.h"
#include <deque>
#include <random>

namespace core
{
	struct Block : Widget
	{
		// What a block remembers from a tick to the next
		struct Memory
		{
			double out = 0.0, since = 0.0, integral = 0.0, error = 0.0, step = 0.0, held = 0.0, time = 0.0;
			bool last_high = false, started = false, running = false;
			std::minstd_rand random{ 12345 };
			std::deque<std::pair<double, double>> history;	// (time, value) of the samples kept
		};
		Input in[3];
		std::string output;

		// The new output; `m.out` is the previous one and `m.time` the seconds since the block started
		virtual double value(double a, double b, double c, Memory& m, double dt) const = 0;

		bool continuous() const override { return true; }
		std::vector<std::string> inputs() const override { return { in[0].channel, in[1].channel, in[2].channel }; }
		std::vector<std::string> outputs() const override { return { output }; }
		void update(Context& context, std::any& state, double dt) const override;
		void idle(Context& context, std::any& state) const override;
	};

	// Reads the inputs and the output of a block
	std::unique_ptr<Widget> connect(std::unique_ptr<Block> block, const json::Value& widget);

	std::unique_ptr<Widget> create_compare(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_counter(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_formula(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_generator(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_integrator(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_math(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_pid(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_signal(const json::Value& widget, const Source& source);	// the kinds of blocks/signal.cpp
	std::unique_ptr<Widget> create_relay(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_smooth(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_stopwatch(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_timer(const json::Value& widget, const Source& source);
}
