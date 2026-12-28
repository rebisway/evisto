// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The equipment of the computer. The core does not drive it: a widget says what it wants from it, and the application
// gives it. Called from the threads of the widgets: several can call at the same time.

#pragma once
#include "core/channels.h"
#include "core/widgets/source.h"
#include "core/sound_node.h"
#include <vector>

namespace core
{
	// One row of a connection: the value sent or received
	struct Exchange
	{
		int row = 0;
		Value value;
		std::string channel;					// sent: where the value was read
	};

	class Devices
	{
	public:
		virtual ~Devices() = default;
		// The sound node of a widget at this tick; null: it makes none. The place lets the application find what the core does not read. It sets the `id` of the node, resolves `file`, and
		// decides which slides are heard.
		virtual void sound(Place place, const media::audio::Node* node) = 0;
		// One tick of a connection: `sent` holds the values of its sending rows, the returned ones those received since the
		// previous call. The protocol, its configuration and the permission to open it belong to the application.
		virtual std::vector<Exchange> exchange(Place place, const std::vector<Exchange>& sent) = 0;
		// The connection is not enabled
		virtual void close(Place place) = 0;
		// What is heard of the sound node of a widget, from 0 to 1
		virtual double level(Place) { return 0.0; }
	};
}
