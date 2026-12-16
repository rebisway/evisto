// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Values written by the scripts (ui.data, ui.shared) and shown elsewhere in the presentation: {{name}} in the texts,
// and the condition under which a widget is shown

#pragma once
#include "common/json.h"
#include <string>

namespace model
{
	class Fields
	{
	public:
		// The two dictionaries as JSON; a name found in both is read in `shared`
		void set(const std::string& data, const std::string& shared);
		// {{name}}, {{quote.total}}, {{scores.0}}, {{total:.2f}}, {{rate:.1%}}, {{name|text when missing}}. A name missing
		// without its text stays as it is written. False when nothing is replaced.
		bool fill(const std::string& text, std::string& out) const;
		// "name", "!name", "score >= 10", "city == Paris"; an empty condition holds
		bool holds(const std::string& condition) const;
		// Value of a name, as {{name}} reads it; null when there is none
		const json::Value* value(const std::string& name) const { return find(name); }

	private:
		const json::Value* find(const std::string& path) const;
		json::Value _data, _shared;
		std::string _data_text, _shared_text;
	};
}
