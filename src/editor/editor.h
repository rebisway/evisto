// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "editor/editor_types.h"
#include "model/widget.h"
#include <array>
#include <memory>
#include <vector>

namespace model { class Presentation; }

namespace ui
{
	// Selection and model-level editing operations. The window handles gestures and user feedback.
	class Editor
	{
	public:
		Editor(model::Presentation& presentation, int& slide, int& widget);
		std::vector<int> selection() const;
		bool is_locked(int slide, int widget = -1) const;
		std::vector<int> free_selection() const;
		bool is_selected(int slide, int widget) const;
		void select(int slide, const std::vector<int>& widgets);
		void toggle_selected(int slide, int widget);
		void select_all();
		void clear_secondary() { _more.clear(); }
		bool delete_selection();
		void insert_widgets(std::vector<std::unique_ptr<model::Widget>> added);
		bool group_selection(bool on);
		bool order_selection(EditorOrder order);
		bool align_selection(EditorAlign align);
		// Keep the selected slide and widget in view in their lists.
		int slide_list_selection = -1, widget_list_slide = -1, widget_list_selection = -1;
		bool slide_list_reveal = false, widget_list_reveal = false;
		static EditorBox box_of(const model::Widget& widget);
		static EditorBox box_of(const std::vector<std::unique_ptr<model::Widget>>& widgets, const std::vector<int>& indices);

		// Geometry captured at the start of a drag, used by the window's mouse handlers.
		struct Guide { int axis; float at, from, to; };
		struct Drag
		{
			std::vector<int> list;
			std::vector<model::Rect> frames;
			std::vector<std::array<model::Point, 2>> ends;
			bool group = false;
			EditorBox box{};
			float turn = 0.0f;
			std::vector<float> angles;
			std::vector<std::vector<float>> lengths;
			std::vector<Guide> guides;
		};
		Drag& drag() { return _drag; }
		const Drag& drag() const { return _drag; }

	private:
		model::Presentation& _presentation;
		int& _slide;
		int& _widget;
		std::vector<int> _more;
		int _more_slide = -1, _more_widget = -1;
		Drag _drag;
	};
}
