// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Base of the parts of the creation mode which work on the view: what they need of the application

#pragma once
#include <functional>
#include <string>
#include <vector>

namespace model
{
	class Presentation;
	class Widget;
}
namespace view
{
	class Camera;
	struct Layout;
}

namespace ui
{
	class CameraController;
	class Editor;
	struct Preferences;

	class EditPart
	{
	public:
		struct Context
		{
			model::Presentation& presentation;
			CameraController& camera_controller;
			Preferences& prefs;
			Editor& editor;
			int& slide;								// current position, see App
			int& widget;
			const bool& editing;					// creation mode
			bool& show_properties;					// the panel of the widget
			std::function<void()> touch;			// the presentation changed
			std::function<void(const std::string& text, bool error)> show_status;
			std::function<void()> save_preferences;
			std::function<bool()> text_editing;		// typing in a field: the keys are not those of the view
		};

	protected:
		explicit EditPart(const Context& context);
		std::vector<int> selection() const;
		std::vector<int> free_selection() const;	// without its locked widgets
		bool is_selected(int slide, int widget) const;
		bool is_locked(int slide, int widget = -1) const;
		bool refuse_locked(int slide) const;		// says so when the slide is locked
		void select(int slide, const std::vector<int>& widgets);
		model::Widget* selected_widget() const;
		view::Camera slide_camera(int slide) const;	// as the slide sees it, upright and at its normal size
		void touch() const { _touch(); }
		void status(const std::string& text, bool error = false) const { _show_status(text, error); }
		void save_preferences() const { _save_preferences(); }
		bool text_editing() const { return _text_editing(); }

		model::Presentation& _presentation;
		CameraController& _camera_controller;
		view::Camera& _camera;
		view::Layout& _layout;
		Preferences& _prefs;
		Editor& _editor;
		int& _slide;
		int& _widget;
		const bool& _editing;
		bool& _show_widget;

	private:
		std::function<void()> _touch, _save_preferences;
		std::function<void(const std::string&, bool)> _show_status;
		std::function<bool()> _text_editing;
	};
}
