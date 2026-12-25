// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/load.h"
#include "core/widgets/registry.h"
#include "common/json.h"
#include <set>

namespace core
{
	bool load(const std::string& text, Loaded& out)
	{
		json::Value root;
		if (!json::parse(text, root))
			return false;
		std::set<std::string> names;
		int number = 0;
		Program all{ "slides", std::make_unique<Sequence>() };
		create_shared(root, out, *all.sequence);
		for (const json::Value& slide : root.get("slides").items)
		{
			++number;
			Group group;						// without identifier: the channels are those of the presentation
			bool refreshed = false;
			int index = 0;
			for (const json::Value& w : slide.get("widgets").items)
				if (w.str("type").empty())
					++index;						// a place left empty by the caller
				else if (std::unique_ptr<Widget> widget = create(w, slide, { number - 1, index++ }, out))
				{
					widget->origin = std::to_string(number) + "/" + std::to_string(index);
					refreshed |= widget->continuous();
					widget->describe(out.channels);
					group.content.add(std::move(widget));
				}
			// a slide with nothing to refresh needs no thread
			if (refreshed && out.single_group)
				all.sequence->add(std::move(group));
			else if (refreshed)
			{
				Program program{ "slide " + std::to_string(number), std::make_unique<Sequence>() };
				program.sequence->add(std::move(group));
				out.groups.push_back(std::move(program));
			}
			create_programs(slide, number, names, out);
		}
		if (all.sequence->size())
			out.groups.push_back(std::move(all));
		return true;
	}
}
