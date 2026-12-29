// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/edit_part.h"
#include "app/camera_controller.h"
#include "common/i18n.h"
#include "editor/editor.h"
#include "model/presentation.h"

namespace ui
{
	EditPart::EditPart(const Context& c)
		: _presentation(c.presentation), _camera_controller(c.camera_controller), _camera(c.camera_controller.camera), _layout(c.camera_controller.layout),
		  _prefs(c.prefs), _editor(c.editor), _slide(c.slide), _widget(c.widget), _editing(c.editing), _show_widget(c.show_properties),
		  _touch(c.touch), _save_preferences(c.save_preferences), _show_status(c.show_status), _text_editing(c.text_editing)
	{
	}

	std::vector<int> EditPart::selection() const { return _editor.selection(); }
	std::vector<int> EditPart::free_selection() const { return _editor.free_selection(); }
	bool EditPart::is_selected(int slide, int widget) const { return _editor.is_selected(slide, widget); }
	bool EditPart::is_locked(int slide, int widget) const { return _editor.is_locked(slide, widget); }
	void EditPart::select(int slide, const std::vector<int>& widgets) { _editor.select(slide, widgets); }
	view::Camera EditPart::slide_camera(int slide) const { return _camera_controller.slide_camera(slide); }

	bool EditPart::refuse_locked(int slide) const
	{
		if (is_locked(slide))
			return status(TR("MSG_LOCKED"), true), true;
		return false;
	}

	model::Widget* EditPart::selected_widget() const
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size())
			return nullptr;
		auto& widgets = _presentation.slides[_slide].widgets;
		return _widget >= 0 && _widget < (int)widgets.size() ? widgets[_widget].get() : nullptr;
	}
}
