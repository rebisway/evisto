// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Speed test of the graphics cards. A card is chosen when the graphics API starts, so each one is measured by a process of
// its own: a small window which draws a heavy shader as fast as it can for a few seconds.

#pragma once
#include <string>
#include <vector>

namespace gpu_test
{
	// The measuring process (evisto --gpu-test CARD FILE): writes the pictures per second on `card` into `file`
	int run(const std::string& card, const std::string& file);

	struct State
	{
		bool running = false;
		std::vector<std::string> cards;			// those of the last test
		std::vector<double> speeds;				// pictures per second, one per card measured so far; 0 = failed
	};
	// Measures the cards one after the other, without blocking; does nothing while a test runs
	void start(const std::vector<std::string>& cards);
	State state();
}
