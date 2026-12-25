// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/project.h"
#include "model/project.h"

namespace core
{
	namespace
	{
		// Publishes the figures of a project, only when they change
		struct ProjectMetrics : Widget
		{
			model::Project project;
			bool continuous() const override { return true; }
			std::vector<std::string> outputs() const override
			{
				std::vector<std::string> names;
				for (const char* suffix : { "_progress", "_remaining", "_late", "_work", "_milestones" })
					names.push_back(project.channel_prefix + suffix);
				return names;
			}
			void update(Context& context, std::any&, double) const override
			{
				const auto s = project.summary();
				const double figures[] = { s.progress, double(s.remaining), double(s.late), double(s.work), double(s.milestones) };
				const std::vector<std::string> names = outputs();
				for (size_t i = 0; i < names.size(); i++)
					if (context.read(names[i]) != Value(figures[i]))
						context.write({ names[i], figures[i] });
			}
		};
	}

	// One thread for all the projects
	void add_projects(const json::Value& presentation, Loaded& out, Sequence& all)
	{
		Group group;
		bool found = false;
		for (const json::Value& value : presentation.get("projects").items)
		{
			auto metrics = std::make_unique<ProjectMetrics>();
			metrics->project = model::Project::read(value);
			if (metrics->project.channel_prefix.empty())
				continue;
			group.content.add(std::unique_ptr<Widget>(std::move(metrics)));
			found = true;
		}
		if (!found)
			return;
		if (out.single_group)
		{
			all.add(std::move(group));
			return;
		}
		Program program{ "projects", std::make_unique<Sequence>() };
		program.sequence->add(std::move(group));
		out.groups.push_back(std::move(program));
	}
}
