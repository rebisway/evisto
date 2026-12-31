// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the scripts save apart from the presentation, such as the games in progress: several numbered versions under each name.
// One file per version, <folder>/<name>/<version>.json: a line which describes it, then the value

#pragma once
#include <string>
#include <vector>

namespace saves
{
	struct Version
	{
		int number = 0;								// from 1
		std::string label;
		double time = 0.0;							// seconds since 1970
	};

	// The presentation whose scripts run, by its path: each one has its folder among the data of the program. Empty: none yet
	void open(const std::string& document);
	void set_folder(const std::string& folder);
	std::string folder();							// empty when there is none; from any thread

	// Why a name is refused; empty: it is a good one
	std::string refusal(const std::string& name);
	// From the oldest number to the newest
	std::vector<Version> versions(const std::string& folder, const std::string& name);
	std::vector<std::string> names(const std::string& folder);
	// Returns the number of the version, or 0 when it could not be written. `number` 0: a new one; else that one, replaced when it
	// exists. `keep` above 0: only the newest ones stay
	int save(const std::string& folder, const std::string& name, const std::string& value, int number, const std::string& label, int keep);
	// `number` 0: the newest one. False when there is none
	bool load(const std::string& folder, const std::string& name, int number, std::string& value);
	// One picture beside the versions of a name: writes the bytes of a PNG file in place of the one before; false on failure
	bool save_picture(const std::string& folder, const std::string& name, const std::vector<unsigned char>& png);
	// Its path, which changes with the picture; empty when there is none
	std::string picture(const std::string& folder, const std::string& name);
	// `number` 0: all of them, and the picture
	bool remove(const std::string& folder, const std::string& name, int number);
}
