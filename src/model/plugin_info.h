// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What a widget file (.evw) says of itself, kept in its manifest.json: a name, a description and a guide in each language
// it was written in, so that the file travels with its own translations.

#pragma once
#ifndef _PLUGIN_INFO_H
#define _PLUGIN_INFO_H

#include "common/json.h"
#include <map>
#include <string>

namespace model
{
	struct PluginInfo
	{
		using Texts = std::map<std::string, std::string>;	// language code (as "fr-fr") -> text

		Texts name, description, guide;				// guide: Markdown
		std::string author, version;
		std::string id;								// system name, given once: files of the same id are versions of one component

		bool empty() const { return name.empty() && description.empty() && guide.empty() && author.empty() && version.empty(); }

		// The text in `language`, else in another variant of it (fr-ca for fr-fr), else in English, else the first one
		static std::string pick(const Texts& texts, const std::string& language);

		json::Value to_json() const;
		static PluginInfo from_json(const json::Value& value);
	};
}

#endif
