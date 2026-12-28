// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A Gantt chart or a Kanban board driven by the controls of its slide, through channels.

#include "app/app.h"
#include "app/runtime/channel_manager.h"
#include "common/i18n.h"
#include "model/widgets/control.h"
#include "model/widgets/project.h"
#include <algorithm>

namespace ui
{
	ProjectCommands App::project_commands(model::ProjectWidget& view, model::Project& p, bool edit)
	{
		ProjectCommands asked;
		if (view.commands.empty())
			return asked;
		const std::string prefix = view.commands + "_";

		// the lists: applied while their channel exists
		auto choice = [&](const char* name, int& value, int last) {
			double number = 0.0;
			if (_channels->number(prefix + name, number))
				value = std::clamp((int)number, 0, last);
		};
		choice("scale", view.timeline_scale, 4);
		choice("group", view.grouping, 3);
		choice("lanes", view.lanes, 3);
		// the group shown: 0 for all, then the groups in their order
		double number = 0.0;
		if (_channels->number(prefix + "filter", number))
		{
			int left = (int)number;
			view.group = 0;
			for (const auto& task : p.tasks)
				if (task.group && --left == 0)
					view.group = task.id;
		}
		const auto snapshot = _channels->store().snapshot();
		const auto search = snapshot->get(prefix + "search");
		if (const std::string* text = std::get_if<std::string>(&search))
			view.filter = *text;

		// a button acts when it goes down
		auto pressed = [&](const char* name) {
			double value = 0.0;
			if (!_channels->number(prefix + name, value))
				return false;
			const auto before = view.pressed.try_emplace(name, value).first;
			const bool down = value > before->second + 0.5;	// a held button or a count of presses
			before->second = value;
			return down && edit;
		};
		if (pressed("add_task"))
			p.add(TR("PROJECT_TASK"), view.group), touch(), asked.editor = true;
		if (pressed("add_group"))
			p.add(TR("PROJECT_GROUP"), view.group, true), touch(), asked.editor = true;
		if (pressed("edit"))
			asked.editor = p.task(p.selected) != nullptr;
		if (pressed("baseline"))
		{
			for (auto& t : p.tasks)
				t.baseline_start = t.start, t.baseline_duration = t.milestone ? 0 : t.duration, t.baseline_finish = p.finish(t);
			touch();
		}
		if (pressed("delete"))
			// the task selected, or else the group shown
			asked.remove = p.task(p.selected) ? p.selected : view.group;
		filter_choices(view.commands + "_filter", p);
		if (pressed("settings"))
			asked.settings = true;
		return asked;
	}

	// The radio buttons of the group filter follow the groups of the project
	void App::filter_choices(const std::string& channel, const model::Project& p)
	{
		std::vector<std::string> names = { "@PROJECT_ALL" };
		for (const auto& task : p.tasks)
			if (task.group)
				names.push_back(task.title);
		for (auto& slide : _presentation.slides)
			for (auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Control)
					if (auto& control = static_cast<model::ControlWidget&>(*widget); control.channel == channel)
						control.options = names, control.max = (double)names.size() - 1.0;
	}
}
