// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the gear widgets

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class GearWidget;
}

namespace ui
{
	class GearPanel
	{
	public:
		explicit GearPanel(PanelHost& host) : _host(host) {}
		void draw(model::GearWidget& g);


	private:
		PanelHost& _host;
	};
}
