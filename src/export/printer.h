// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Printing of pictures of the slides, one per sheet (Windows only)

#pragma once
#include <cstdint>
#include <string>

namespace exporter
{
	class PrintJob
	{
	public:
		~PrintJob();
		// The printer dialog of the system: printer, paper, orientation. The choice is kept until the application closes
		static void setup();
		bool open(const std::string& title);				// on the printer chosen, else the default one
		bool page(const uint8_t* rgba, int width, int height);
		bool close();										// false when a sheet could not be sent
	private:
		void* _dc = nullptr;
		bool _failed = false;
	};
}
