#pragma once
#include <string>

namespace model
{
	// A slide used as a program of its own, in a tab
	struct Application
	{
		std::string name;
		int slide = 0;				// id of the slide, which follows it when the order changes
		bool at_start = false;		// opened with the presentation
		bool fixed = false;			// widgets keep their size: the window only changes the room of the stretched ones
	};
}
