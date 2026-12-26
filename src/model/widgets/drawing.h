// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Free hand drawing

#pragma once
#include "model/widget.h"

namespace model
{
	class DrawingWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Drawing; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<DrawingWidget>(*this); }

		std::string file;							// relative to the folder of the presentation
		uint32_t background = 0;					// 0xRRGGBBAA, behind the drawing; alpha 0 = transparent
		uint32_t tint = 0;							// 0xRRGGBBAA, the only colour of the drawing; alpha 0 = its own colours
		float line_width = 2.0f;					// of the lines without a width (DXF), slide units

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
