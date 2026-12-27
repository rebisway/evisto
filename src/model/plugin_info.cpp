// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/plugin_info.h"

namespace model
{
	static std::string prefix(const std::string& code)
	{
		return code.substr(0, code.find_first_of("-_"));
	}

	std::string PluginInfo::pick(const Texts& texts, const std::string& language)
	{
		if (texts.empty())
			return {};
		if (const auto it = texts.find(language); it != texts.end() && !it->second.empty())
			return it->second;
		for (const std::string& wanted : { prefix(language), std::string("en") })
			for (const auto& [code, text] : texts)
				if (prefix(code) == wanted && !text.empty())
					return text;
		for (const auto& [code, text] : texts)
			if (!text.empty())
				return text;
		return {};
	}

	static json::Value write_texts(const PluginInfo::Texts& texts)
	{
		json::Value v = json::Value::object();
		for (const auto& [code, text] : texts)
			if (!text.empty())
				v.set(code, text);
		return v;
	}

	// An object of texts by language; a single string counts as English
	static PluginInfo::Texts read_texts(const json::Value& v)
	{
		PluginInfo::Texts texts;
		if (v.type == json::Value::String)
			texts["en-us"] = v.string;
		for (const auto& [code, text] : v.members)
			if (text.type == json::Value::String && !code.empty() && code.size() <= 16)
				texts[code] = text.string;
		return texts;
	}

	json::Value PluginInfo::to_json() const
	{
		json::Value v = json::Value::object();
		if (!name.empty())
			v.set("name", write_texts(name));
		if (!description.empty())
			v.set("description", write_texts(description));
		if (!guide.empty())
			v.set("guide", write_texts(guide));
		if (!author.empty())
			v.set("author", author);
		if (!version.empty())
			v.set("version", version);
		if (!id.empty())
			v.set("id", id);
		return v;
	}

	PluginInfo PluginInfo::from_json(const json::Value& value)
	{
		PluginInfo info;
		info.name = read_texts(value.get("name"));
		info.description = read_texts(value.get("description"));
		info.guide = read_texts(value.get("guide"));
		info.author = value.str("author");
		info.version = value.str("version");
		info.id = value.str("id");
		return info;
	}
}
