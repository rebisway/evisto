// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Gantt chart and Kanban board

#pragma once
#include "model/widget.h"

namespace model
{
	// Both views reference the same project in Presentation::projects.
	class ProjectWidget : public Widget
	{
	public:
		bool gantt = true;
		WidgetType type() const override { return gantt ? WidgetType::Gantt : WidgetType::Kanban; }
		std::unique_ptr<Widget> clone() const override { return Widget::from_json(to_json()); }
		int project_id=1, group=0, grouping=0, state_filter=-1, timeline_scale=1;
		int lanes=0;				// Kanban swimlanes: none, owner, priority or group
		std::string filter;
		std::vector<int> collapsed_groups;
		bool editable=true, show_archived=false;
		int drag_task=0, drag_start=0, drag_duration=0, drag_mode=0;
		float drag_mouse=0;
		bool edit_requested=false;
	protected:
		void read(const json::Value& v) override;
		void write(json::Value& v) const override;
	};
}
