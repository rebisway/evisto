// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/widget.h"
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace model
{
	std::string color_to_text(uint32_t rgba)
	{
		char b[16];
		snprintf(b, sizeof(b), "#%08X", rgba);
		return b;
	}

	// "#RRGGBBAA" or "#RRGGBB" (opaque)
	uint32_t color_from_text(const std::string& text, uint32_t fallback)
	{
		if ((text.size() != 7 && text.size() != 9) || text[0] != '#')
			return fallback;
		char* end = nullptr;
		const uint32_t value = (uint32_t)std::strtoul(text.c_str() + 1, &end, 16);
		if (*end != '\0')
			return fallback;
		return text.size() == 7 ? (value << 8) | 0xFF : value;
	}

	static const char* type_names[] = { "text", "image", "code" };

	const char* type_name(WidgetType type)
	{
		return type_names[(int)type];
	}

	std::unique_ptr<Widget> Widget::create(WidgetType type)
	{
		switch (type)
		{
		case WidgetType::Text: return std::make_unique<TextWidget>();
		case WidgetType::Image: return std::make_unique<ImageWidget>();
		case WidgetType::Code: return std::make_unique<CodeWidget>();
		}
		return nullptr;
	}

	static const char* link_names[] = { "none", "url", "file", "command" };

	const char* link_name(LinkKind kind)
	{
		return link_names[(int)kind];
	}

	std::unique_ptr<Widget> Widget::from_json(const json::Value& value)
	{
		const std::string name = value.str("type");
		for (int i = 0; i < (int)std::size(type_names); i++)
		{
			if (name != type_names[i])
				continue;
			std::unique_ptr<Widget> widget = create((WidgetType)i);
			const json::Value& f = value.get("frame");
			widget->frame = { (float)f.num("x"), (float)f.num("y"), (float)f.num("w", 400), (float)f.num("h", 300) };
			const std::string link = value.str("link");
			for (int k = 0; k < (int)std::size(link_names); k++)
				if (link == link_names[k])
					widget->link = (LinkKind)k;
			widget->target = value.str("target");
			widget->tooltip = value.str("tooltip");
			widget->read(value);
			return widget;
		}
		return nullptr;
	}

	json::Value Widget::to_json() const
	{
		json::Value value = json::Value::object();
		value.set("type", type_name(type()));
		value.set("frame", json::Value::object().set("x", frame.x).set("y", frame.y).set("w", frame.w).set("h", frame.h));
		if (link != LinkKind::None)
		{
			value.set("link", link_name(link));
			value.set("target", target);
		}
		if (!tooltip.empty())
			value.set("tooltip", tooltip);
		write(value);
		return value;
	}

	// ---- Text ----

	static const char* align_names[] = { "left", "center", "right" };

	void TextWidget::read(const json::Value& value)
	{
		markdown = value.str("markdown");
		font = value.str("font");
		size = (float)value.num("size", size);
		color = color_from_text(value.str("color"), color);
		const std::string a = value.str("align");
		for (int i = 0; i < (int)std::size(align_names); i++)
			if (a == align_names[i])
				align = (Align)i;
	}

	void TextWidget::write(json::Value& value) const
	{
		value.set("markdown", markdown).set("font", font).set("size", size).set("color", color_to_text(color))
			.set("align", align_names[(int)align]);
	}

	// ---- Image ----

	void ImageWidget::read(const json::Value& value)
	{
		file = value.str("file");
		const json::Value& c = value.get("crop");
		if (c.type == json::Value::Object)
			crop = { (float)c.num("x"), (float)c.num("y"), (float)c.num("w", 1), (float)c.num("h", 1) };
		rotation = (float)value.num("rotation");
		const json::Value& k = value.get("corners");
		for (size_t i = 0; i < corners.size() && i < k.items.size(); i++)
			corners[i] = { (float)k.items[i].num("x"), (float)k.items[i].num("y") };
	}

	void ImageWidget::write(json::Value& value) const
	{
		value.set("file", file);
		value.set("crop", json::Value::object().set("x", crop.x).set("y", crop.y).set("w", crop.w).set("h", crop.h));
		value.set("rotation", rotation);
		json::Value k = json::Value::array();
		for (const Point& p : corners)
			k.add(json::Value::object().set("x", p.x).set("y", p.y));
		value.set("corners", std::move(k));
	}

	// ---- Code ----

	void CodeWidget::read(const json::Value& value)
	{
		code = value.str("code");
		language = value.str("language");
		size = (float)value.num("size", size);
	}

	void CodeWidget::write(json::Value& value) const
	{
		value.set("code", code).set("language", language).set("size", size);
	}
}
