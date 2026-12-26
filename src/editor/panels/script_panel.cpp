// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/script_panel.h"
#include "editor/panels/rows.h"
#include "imgui_widgets.h"
#include "model/widgets/script.h"
#include <algorithm>
#include <cfloat>
#include <cstdlib>

namespace w = imgui_widgets;

namespace ui
{
	// "#RRGGBB" or "#RRGGBBAA" as 0xRRGGBBAA
	static uint32_t color_of(const std::string& text)
	{
		const uint32_t v = text.size() > 1 ? (uint32_t)std::strtoul(text.c_str() + 1, nullptr, 16) : 0;
		return text.size() > 7 ? v : v << 8 | 0xFF;
	}

	static std::string color_text(uint32_t color)
	{
		static const char digits[] = "0123456789ABCDEF";
		std::string text = "#";
		for (int shift = 28; shift >= ((color & 0xFF) == 0xFF ? 8 : 0); shift -= 4)
			text += digits[color >> shift & 15];
		return text;
	}

	void script_properties(PanelHost& host, model::ScriptWidget& script, const std::vector<model::ScriptProperty>& declared)
	{
		for (const model::ScriptProperty& p : declared)
		{
			json::Value value;
			const auto kept = script.properties.find(p.name);
			if (kept != script.properties.end())
				value = kept->second;
			else
				json::parse(p.initial, value);
			ImGui::PushID(p.name.c_str());
			w::row(p.name.c_str());
			bool changed = false;
			if (p.kind == "check")
			{
				bool on = value.type == json::Value::Bool && value.boolean;
				if ((changed = ImGui::Checkbox("##value", &on)))
					value = json::Value::of(on);
			}
			else if (p.kind == "number")
			{
				double number = value.type == json::Value::Number ? value.number : 0.0;
				if ((changed = w::number("##value", number, 0.1f, -1e12, 1e12, "%g")))
					value = json::Value::of(number);
			}
			else if (p.kind == "color")
			{
				uint32_t color = color_of(value.string);
				if ((changed = color_edit("##value", color)))
					value = json::Value::of(color_text(color));
			}
			else if (p.kind == "file")
			{
				if (path_button("value", value.string))
					if (const std::string file = host.import_file(); !file.empty())
						value = json::Value::of(file), changed = true;
			}
			else if (p.kind == "choice")
			{
				int at = (int)(std::find(p.options.begin(), p.options.end(), value.string) - p.options.begin());
				if (w::combo("##value", p.options, at) && at >= 0 && at < (int)p.options.size())
					value = json::Value::of(p.options[at]), changed = true;
			}
			else if (p.kind == "list")
			{
				std::string lines;
				for (const json::Value& item : value.items)
					lines += (lines.empty() ? "" : "\n") + (item.type == json::Value::String ? item.string : json::dump(item, false));
				if ((changed = multiline_field("##value", lines, ImVec2(-FLT_MIN, 0.0f))))
				{
					value = json::Value::array();
					for (size_t start = 0; !lines.empty() && start <= lines.size();)
					{
						const size_t end = std::min(lines.find('\n', start), lines.size());
						value.add(json::Value::of(lines.substr(start, end - start)));
						start = end + 1;
					}
				}
			}
			else
			{
				std::string text = value.string;
				if ((changed = w::input("##value", text, "")))
					value = json::Value::of(text);
			}
			if (changed)
				script.properties[p.name] = std::move(value), host.touch();
			ImGui::PopID();
		}
	}
}
