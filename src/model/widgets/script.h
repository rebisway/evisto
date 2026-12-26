// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Python script

#pragma once
#include "model/widget.h"

namespace model
{
	// Python code drawing live controls and plots in the slide (see script/pyscript.h)
	// A property which a script declares with ui.property: edited in the panel of its widget
	struct ScriptProperty
	{
		std::string name, kind;						// text, number, check, color, file, choice, list
		std::string initial;						// JSON
		std::vector<std::string> options;			// of a choice
	};

	class ScriptWidget : public Widget
	{
	public:
		WidgetType type() const override { return WidgetType::Script; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<ScriptWidget>(*this); }

		std::string code;
		float size = 22.0f;							// of the text of the controls, slide units
		std::map<std::string, json::Value> properties;	// values changed in the panel, by name

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
