// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A Bluetooth Low Energy device paired with the computer, in a thread of its own: its characteristics are followed by
// their notifications, or read at a steady pace when they send none. Windows only.
// A characteristic is named by its UUID, short (2a37) or whole.

#pragma once
#ifndef _BLE_H
#define _BLE_H

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace net
{
	class Ble
	{
	public:
		enum class State { Connecting, Connected, Failed };
		struct Device
		{
			std::string id;							// its address, 12 hexadecimal digits
			std::string name;
		};
		// The devices paired with the computer
		static std::vector<Device> devices();

		// Opens the device and follows the characteristics of `wanted` that can be read or notify
		Ble(const std::string& id, const std::vector<std::string>& wanted, double period);
		// Sends what is queued, then closes
		~Ble();
		Ble(const Ble&) = delete;
		Ble& operator=(const Ble&) = delete;

		State state() const;
		std::string error() const;
		// The values received since the last call: the characteristic as named in `wanted`, its bytes
		std::vector<std::pair<std::string, std::string>> take();
		void write(const std::string& characteristic, const std::string& bytes);

		struct Shared;							// the state of the thread, defined in ble.cpp

	private:
		std::unique_ptr<Shared> _shared;
	};
}

#endif
