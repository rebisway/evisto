// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the Gantt and Kanban views, and what they share with the project windows

#pragma once
#include "editor/panels/panel_host.h"

namespace model
{
	class ProjectWidget;
}
#include <string>

namespace ui
{
	extern const char* const project_status_keys[4];
	std::string project_status_text(const model::Project& p, int status);
	// The groups of a project which `task` may join (all of them without a task)
	bool group_combo(const char* id, const model::Project& p, int& group, const model::ProjectTask* task = nullptr);

	class ProjectPanel
	{
	public:
		explicit ProjectPanel(PanelHost& host) : _host(host) {}
		void draw(model::ProjectWidget& view);

	private:
		PanelHost& _host;
	};
}
