// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/sequence.h"

namespace core
{
	bool Context::holds(const std::string& condition) const
	{
		if (condition.empty())
			return true;
		const bool no = condition[0] == '!';
		return truth(read(condition.substr(no ? 1 : 0))) != no;
	}

	bool Sequence::find(const std::string& id, size_t& position) const
	{
		int found = 0;
		for (size_t i = 0; i < _widgets.size(); i++)
			if (!id.empty() && _widgets[i]->id == id)
				position = i, ++found;
		return found == 1;
	}
}
