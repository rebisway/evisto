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
			std::string code;
			std::vector<std::string> in, out;
			struct Run { std::string code; std::any state; bool failed = false; };

			Script(ScriptRuntime& r, std::string source) : runtime(r), code(std::move(source)) { runtime.channels(code, in, out); }
			bool continuous() const override { return true; }
			std::vector<std::string> inputs() const override { return in; }
			std::vector<std::string> outputs() const override { return out; }

			// A script which failed is not run again; the others go on
			void update(Context& context, std::any& state, double dt) const override
			{
				// a code which changed starts again
				if (!state.has_value() || std::any_cast<Run&>(state).code != code)
					state = Run{ code, {}, false };
				Run& run = std::any_cast<Run&>(state);
				if (!run.failed)
					run.failed = !runtime.step(code, run.state, context, dt);
			}
		};
	}

	std::unique_ptr<Widget> create_script(const json::Value& w, const Source& source)
	{
		if (!source.scripts)
			return nullptr;
		return std::make_unique<Script>(*source.scripts, w.str("code"));
	}
}
