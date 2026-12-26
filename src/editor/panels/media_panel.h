// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the media widgets

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class MediaWidget;
}

namespace ui
{
	class MediaPanel
	{
	public:
		explicit MediaPanel(PanelHost& host) : _host(host) {}
		void draw(model::MediaWidget& m);

	private:
		PanelHost& _host;
	};
}
