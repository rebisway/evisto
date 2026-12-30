// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The graphics card asked for on the command line: evisto --gpus lists the cards, evisto --gpu CARD ... starts on one of them

#pragma once
#include <string>
#include <vector>

namespace gpu_choice
{
	// Writes one line per card which Vulkan can use, "NUMBER<tab>NAME", on the standard output; returns the code of the process
	int print_cards();
	// Removes "--gpu CARD" from the arguments, and puts in `card` the full name it designates: CARD is a number of the list,
	// or a part of the name whatever its case. False, with a message on the error output, when no card or several ones match.
	// Without the argument, true and `card` is left as it is
	bool take(std::vector<char*>& arguments, std::string& card);
}
