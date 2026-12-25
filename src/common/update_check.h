// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Is there a newer version? The address of the latest release of the project redirects to the page of its tag
// (".../releases/tag/V1.3.0"): only this redirection is read. Nothing about the user nor the computer is sent.

#pragma once
#ifndef _UPDATE_CHECK_H
#define _UPDATE_CHECK_H

#include <memory>
#include <string>

namespace update
{
	constexpr const char* latest_release = "https://github.com/rebisway/evisto/releases/latest";

	// "1.3.0" from the address of a tag, empty if the address is not the one of a version
	std::string version_of(const std::string& address);

	// true if the version `other` comes after `current` (numbers separated by dots)
	bool newer(const std::string& other, const std::string& current);

	// The address which `address` redirects to, empty with an error text if there is none. It waits for the network.
	std::string redirection(const std::string& address, std::string& error);

	// The question asked in the background: the application never waits for the network
	class Check
	{
	public:
		void start();
		// true once, when the answer has arrived: the version of the latest release, or an error text
		bool finished(std::string& version, std::string& error);

	private:
		struct Answer;
		std::shared_ptr<Answer> _answer;		// shared with the thread, which may end after the object
	};
}

#endif
