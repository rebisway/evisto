// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "engine/channels.h"

namespace ui
{
	// The channels of the current presentation, linked to Python
	class ChannelManager : public engine::Channels
	{
	public:
		ChannelManager();
	};
}
