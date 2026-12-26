// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the logic blocks and of the truth tables

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class TruthTableWidget;
	class BlockWidget;
}

namespace ui
{
	class LogicPanel
	{
	public:
		explicit LogicPanel(PanelHost& host) : _host(host) {}
		void truth_table(model::TruthTableWidget& table);
		void block(model::BlockWidget& b);


	private:
		PanelHost& _host;
	};
}
