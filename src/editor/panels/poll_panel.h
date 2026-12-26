// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the poll widgets

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class PollWidget;
}

namespace net
{
	class VoteServer;
}

namespace ui
{
	class PollPanel
	{
	public:
		PollPanel(PanelHost& host, net::VoteServer& votes) : _host(host), _votes(votes) {}
		void draw(model::PollWidget& p);

	private:
		PanelHost& _host;
		net::VoteServer& _votes;
	};
}
