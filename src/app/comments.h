// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Review comments: notes pinned on the slides in creation mode, with their replies; never shown in a talk or an export

#pragma once
#include "imgui.h"
#include "model/presentation.h"
#include <functional>
#include <string>

namespace view
{
	class Camera;
	struct Layout;
}

namespace ui
{
	struct Preferences;

	class Comments
	{
	public:
		// What the comments ask of the application
		struct Actions
		{
			std::function<void()> touch;			// the presentation changed
			std::function<void()> save_preferences;
			std::function<void(int slide)> go_to;	// in creation mode
		};
		Comments(model::Presentation& presentation, const view::Layout& layout, const view::Camera& camera, Preferences& prefs, Actions actions);
		bool show_list = false;
		void add(int slide);
		bool reply(const model::Comment::Message& message);	// to the open comment; false when none is
		// `active`: in creation mode, outside a talk
		void draw(ImDrawList* dl, bool active) const;
		bool input(bool active);
		void draw_open(bool active);				// the window of the open comment
		void draw_list(int slide, bool editing);

	private:
		bool shown(bool active) const;
		ImVec2 screen(int slide, const model::Comment& c) const;
		ImVec2 point(int slide, const ImVec2& screen) const;
		void open(int slide, int k);
		void close();

		model::Presentation& _presentation;
		const view::Layout& _layout;
		const view::Camera& _camera;
		Preferences& _prefs;
		Actions _actions;
		int _open_slide = -1, _open = -1;			// the comment open; -1 = none
		std::string _draft;
		bool _drag = false, _placed = false, _editing_author = false;
	};
}
