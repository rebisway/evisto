// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Scripts. The core does not know their language: a runtime, given by the application, reads their channels and runs
// their calculation. Drawing them belongs to the view.

#pragma once
#include "core/sequence.h"
#include "core/widgets/source.h"

namespace core
{
	class ScriptRuntime
	{
	public:
		virtual ~ScriptRuntime() = default;
		// The channels a code declares
		virtual void channels(const std::string& code, std::vector<std::string>& inputs, std::vector<std::string>& outputs) = 0;
		// One step of the calculation; `state` is kept from a step to the next. False when the script failed.
		// `properties`: values of ui.property set in the panel, as a JSON object, or empty.
		// Called from the thread of the widget: several threads can call at the same time.
		virtual bool step(const std::string& code, const std::string& properties, std::any& state, Context& context, double dt) = 0;
		// The widget stopped being enabled; its next step() starts it again
		virtual void pause(std::any&) {}
	};

	std::unique_ptr<Widget> create_script(const json::Value& widget, const Source& source);
}
