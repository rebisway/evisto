// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the form widgets: their fields

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class FormWidget;
}

namespace ui
{
	class FormPanel
	{
	public:
		explicit FormPanel(PanelHost& host) : _host(host) {}
		void draw(model::FormWidget& form);

	private:
		PanelHost& _host;
		int _field = 0;								// field being edited
	};
}
