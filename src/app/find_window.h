// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Find and replace window (Ctrl+F)

#pragma once
#include <functional>
#include <string>

namespace model
{
	class Presentation;
	class Widget;
}

namespace ui
{
	class FindWindow
	{
	public:
		// What the window asks of the application
		struct Actions
		{
			std::function<std::string(const model::Widget&)> label;
			std::function<void(int slide, int widget)> go_to;
			std::function<bool(const std::string&)> is_channel;
			std::function<void(const std::string& from, const std::string& to)> rename_channel;
			std::function<void()> touch;			// the presentation changed
		};
		bool show = false;
		std::string text, replacement;
		void draw(model::Presentation& presentation, const Actions& actions);

	private:
		bool _match_case = false;
	};
}
