// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Reads the presentations of the application into the core, without changing their format. What each kind of widget does
// is in core/widgets.

#pragma once
#include "core/sequence.h"
#include "core/thread.h"
#include "core/widgets/source.h"
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace core
{
	class ScriptRuntime;
	class Devices;

	struct Program
	{
		std::string name;						// its variables are the channels "name/variable"
		std::unique_ptr<Sequence> sequence;		// for one thread
		Thread::Control control = {};			// of its thread, when the view commands it
		std::vector<Place> places = {};			// widgets which command it
	};

	struct Loaded
	{
		bool single_group = false;				// set before load(): the continuous widgets of all the slides in one program
		ScriptRuntime* scripts = nullptr;		// set before load() to run the scripts; it must outlive the widgets
		std::string folder;						// of the presentation, set before load(); the files of the widgets are in it
		Devices* devices = nullptr;				// set before load() to drive the equipment; it must outlive the widgets
		physics::Worlds* worlds = nullptr;		// set before load() to run the physics; it must outlive the threads
		std::vector<Program> programs;			// one per start node
		std::vector<Program> groups;			// the continuous nodes, one per slide which has some
		ChannelInfos channels;					// what the widgets declare of their channels
		std::map<std::string, int> ignored;		// widgets left out, by type ("algorithm/KIND" for a node of an algorithm)
	};

	// `text`: content of presentation.json. False when it cannot be read.
	bool load(const std::string& text, Loaded& out);
}
