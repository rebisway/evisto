// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the data widgets, shared with the window which imports a file

#pragma once
#include "editor/panels/panel_host.h"
#include "model/widgets/data.h"
#include "data/table.h"

namespace ui
{
	const char* view_label(model::DataWidget::View v);
	// Rows which choose what is shown of a table; true when something has changed
	bool view_rows(model::DataWidget& d, const data::Table& t);

	class DataPanel
	{
	public:
		explicit DataPanel(PanelHost& host) : _host(host) {}
		void draw(model::DataWidget& d);

	private:
		PanelHost& _host;
	};
}
