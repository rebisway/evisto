// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the nodes of a visual program

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class AlgorithmWidget;
}

namespace ui
{
	void algorithm_properties(PanelHost& host, model::AlgorithmWidget& node);
}
