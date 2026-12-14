// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Widgets: the pieces of a slide (text, image, code). A widget has a frame in slide units (origin at the top left
// of the slide) and the properties of its type. Each type reads and writes its own JSON members.

#pragma once
#ifndef _WIDGET_H
#define _WIDGET_H

#include "common/json.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace model
{
	struct Point { float x = 0.0f, y = 0.0f; };
	struct Rect { float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f; };

	// Colour as 0xRRGGBBAA, written "#RRGGBBAA"
	std::string color_to_text(uint32_t rgba);
	uint32_t color_from_text(const std::string& text, uint32_t fallback);

	enum class WidgetType { Text, Image, Code };
	const char* type_name(WidgetType type);

	// What Alt+click on a widget does during the talk
	enum class LinkKind { None, Url, File, Command };
	const char* link_name(LinkKind kind);

	class Widget
	{
	public:
		virtual ~Widget() = default;
		virtual WidgetType type() const = 0;
		virtual std::unique_ptr<Widget> clone() const = 0;

		// A new widget of a type with its default properties
		static std::unique_ptr<Widget> create(WidgetType type);
		// Null when the type is unknown
		static std::unique_ptr<Widget> from_json(const json::Value& value);
		json::Value to_json() const;

		Rect frame{ 0.0f, 0.0f, 400.0f, 300.0f };
		LinkKind link = LinkKind::None;
		// Url: address; File: path, relative to the folder of the presentation or absolute; Command: command line,
		// run in the folder of the presentation
		std::string target;
		std::string tooltip;						// shown when the mouse rests on the widget; empty = none

	protected:
		virtual void read(const json::Value& value) = 0;
		virtual void write(json::Value& value) const = 0;
	};

	// Markdown with a style applied to the whole text
	class TextWidget : public Widget
	{
	public:
		enum class Align { Left, Center, Right };
		WidgetType type() const override { return WidgetType::Text; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<TextWidget>(*this); }

		std::string markdown;
		std::string font;							// file of the fonts folder; empty = default font
		float size = 48.0f;							// slide units
		uint32_t color = 0xFFFFFFFF;
		Align align = Align::Left;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// Image file of the assets folder, cropped, rotated, then fitted into four corners (perspective)
	class ImageWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Image; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ImageWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		Rect crop{ 0.0f, 0.0f, 1.0f, 1.0f };		// part of the image kept, as fractions of its size
		float rotation = 0.0f;						// degrees, clockwise
		// Offsets of the corners (top left, top right, bottom right, bottom left) as fractions of the frame; all zero = no perspective
		std::array<Point, 4> corners{};

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};

	// Source code shown with syntax colouring
	class CodeWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Code; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<CodeWidget>(*this); }

		std::string code;
		std::string language;						// name of the colouring (cpp, python...)
		float size = 32.0f;							// slide units

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}

#endif
