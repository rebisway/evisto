// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// USB and Bluetooth HID devices read and written report by report, without blocking: Windows and Linux (hidraw); none on
// macOS. A report starts with its identifier, 0 for a device which has none.

#pragma once
#ifndef _HID_H
#define _HID_H

#include <memory>
#include <string>
#include <vector>

namespace net
{
	class Hid
	{
	public:
		struct Device
		{
			std::string id;							// vendor:product in hexadecimal, 2341:8036
			std::string name;
		};
		// The devices which can be opened
		static std::vector<Device> devices();

		Hid();
		~Hid();
		Hid(const Hid&) = delete;
		Hid& operator=(const Hid&) = delete;

		// The first device of this id
		bool open(const std::string& id);
		bool is_open() const;
		const std::string& error() const { return _error; }
		// The reports received since the last call
		std::vector<std::string> take();
		bool write(const std::string& report);

	private:
		struct State;
		std::unique_ptr<State> _state;
		std::string _error;
	};
}

#endif
