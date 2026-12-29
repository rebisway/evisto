// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/widgets/script.h"
#include "common/json.h"

namespace core
{
	namespace
	{
		// Refreshed continuously; the runtime gives the channels the code declares
		struct Script : Widget
		{
			ScriptRuntime& runtime;
			std::string code, properties;
			std::vector<std::string> in, out;
			struct Run { std::string code, properties; std::any state; bool failed = false; };

			Script(ScriptRuntime& r, std::string source, std::string set) : runtime(r), code(std::move(source)), properties(std::move(set)) { runtime.channels(code, in, out); }
			bool continuous() const override { return true; }
			std::vector<std::string> inputs() const override { return in; }
			std::vector<std::string> outputs() const override { return out; }

			// A script which failed is not run again; the others go on
			void update(Context& context, std::any& state, double dt) const override
			{
				// a code or a property which changed starts again
				if (!state.has_value() || std::any_cast<Run&>(state).code != code || std::any_cast<Run&>(state).properties != properties)
					state = Run{ code, properties, {}, false };
				Run& run = std::any_cast<Run&>(state);
				if (!run.failed)
					run.failed = !runtime.step(code, properties, run.state, context, dt);
			}

			void idle(Context&, std::any& state) const override
			{
				if (state.has_value())
					runtime.pause(std::any_cast<Run&>(state).state);
			}
		};
	}

	std::unique_ptr<Widget> create_script(const json::Value& w, const Source& source)
	{
		if (!source.scripts)
			return nullptr;
		return std::make_unique<Script>(*source.scripts, w.str("code"),
			w.get("properties").members.empty() ? std::string() : json::dump(w.get("properties"), false));
	}
}
