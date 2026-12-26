// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Rows of the properties which a script declares

#pragma once
#include "editor/panels/panel_host.h"
#include "model/widgets/script.h"

namespace ui
{
	void script_properties(PanelHost& host, model::ScriptWidget& script, const std::vector<model::ScriptProperty>& declared);
}
