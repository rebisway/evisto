// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the controls and of the instruments

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class InstrumentWidget;
	class ControlWidget;
}

namespace ui
{
	class InstrumentPanel
	{
	public:
		explicit InstrumentPanel(PanelHost& host) : _host(host) {}
		void control(model::ControlWidget& c);
		void instrument(model::InstrumentWidget& m);

	private:
		PanelHost& _host;
	};
}
