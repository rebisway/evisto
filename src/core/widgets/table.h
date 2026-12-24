// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Truth tables and logic blocks

#pragma once
#include "core/widgets/source.h"
#include "core/widgets/input.h"

namespace core
{
	// Truth table: the inputs index a row, the first one as the high bit; the bits of the row go to the outputs
	struct Table : Widget
	{
		std::vector<Input> in;
		std::vector<std::string> out;
		std::vector<int> rows;
		bool continuous() const override { return true; }
		std::vector<std::string> inputs() const override;
		std::vector<std::string> outputs() const override { return out; }
		void update(Context& context, std::any& state, double dt) const override;
		void idle(Context& context, std::any& state) const override;
	};

	std::unique_ptr<Widget> create_logic(const json::Value& widget, const Source& source);
	std::unique_ptr<Widget> create_table(const json::Value& widget, const Source& source);
}
