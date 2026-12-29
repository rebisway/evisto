// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Text of a widget edited directly on the slide, over the widget

#pragma once
#include "editor/edit_part.h"
#include "editor/prose_field.h"
#include "imgui.h"
#include <functional>
#include <string>

namespace analysis { class Checker; }
namespace view { class FontCache; }

namespace ui
{
	class InlineEditor : private EditPart
	{
	public:
		using EditPart::Context;
		// `frame_widget`: brings the current widget closer, when its text is too small on screen
		InlineEditor(const Context& context, std::function<void()> frame_widget);
		// Text of a widget that can be edited in place, null when it has none
		static std::string* text_of(model::Widget& w, float* size = nullptr);
		bool open();								// on the selected widget; false when it has no such text
		void close() { _open = false; }
		bool is_open() const { return _open; }
		bool focused() const { return _open && _field.focused(); }
		void draw(ImFont* text_font, ImFont* mono_font, view::FontCache& fonts, analysis::Checker& checker);

	private:
		std::function<void()> _frame_widget;
		ProseField _field;
		bool _open = false;
		int _focus = 0;								// frames left to give it the focus
		int _frame = -1;							// frame of the request: the field comes in the next one, the Enter key is not typed in it
		int _open_slide = -1, _open_widget = -1;
	};
}
