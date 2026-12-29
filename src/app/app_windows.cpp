// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What the windows with a class of their own ask of the application

#include "app/app.h"
#include "app/annotations.h"
#include "app/camera_controller.h"
#include "app/command_palette.h"
#include "app/comments.h"
#include "app/find_window.h"
#include "app/history_manager.h"
#include "app/recording_manager.h"
#include "app/history_window.h"
#include "app/modules_window.h"
#include "app/new_window.h"
#include "app/object_library.h"
#include "app/preferences_editor.h"
#include "app/rehearsal.h"
#include "app/script_manager.h"
#include "app/timeline_window.h"
#include "app/widget_export.h"
#include "app/widget_files.h"
#include "common/i18n.h"
#include "common/json.h"
#include "editor/canvas_editor.h"
#include "editor/inline_editor.h"
#include "editor/wires.h"
#include "editor/editor.h"
#include "editor/shape_edit.h"
#include "editor/widgets_window.h"
#include "script/pyscript.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <functional>
#include <utility>

namespace ui
{
	void App::make_windows()
	{
		_object_library = std::make_unique<ObjectLibrary>();
		_rehearsal = std::make_unique<Rehearsal>();
		_history_window = std::make_unique<HistoryWindow>();
		_modules = std::make_unique<ModulesWindow>();
		_widget_files = std::make_unique<WidgetFiles>();
		_widget_export = std::make_unique<WidgetExportWindow>(page_settle);

		Comments::Actions comments;
		comments.touch = [this] { touch(); };
		comments.save_preferences = [this] { save_preferences(); };
		comments.go_to = [this](int slide) { _editing = true, go_to(slide, -1); };
		_comments = std::make_unique<Comments>(_presentation, _layout, _camera, _prefs, std::move(comments));

		const EditPart::Context context{ _presentation, *_camera_controller, _prefs, *_editor, _slide, _widget, _editing, _show_widget, [this] { touch(); },
			[this](const std::string& text, bool error) { status(text, error); }, [this] { save_preferences(); }, [this] { return text_editing(); } };
		_wires = std::make_unique<Wires>(context, *_channels, [this](const std::string& stem) { return new_channel_name(stem); });
		CanvasEditor::Actions canvas;
		canvas.delete_selection = [this] { delete_selection(); };
		canvas.overview = [this] { overview(true); };
		canvas.name_step = [this](const std::string& name) { _history->name_next(name); };
		canvas.other_input = [this] { return _comments->input(_editing && !_presenting); };
		_canvas = std::make_unique<CanvasEditor>(context, *_wires, std::move(canvas));
		_inline_editor = std::make_unique<InlineEditor>(context, [this] { go_to(_slide, _widget); });

		Annotations::Actions annotations;
		annotations.add_event = [this](const model::RecordedEvent& e) { add_event(e); };
		annotations.touch = [this] { touch(); };
		annotations.status = [this](const std::string& text) { status(text); };
		_annotations = std::make_unique<Annotations>(_presentation, *_camera_controller, *_recording_manager, _presenting, std::move(annotations));

		WidgetsWindow::Actions widgets;
		widgets.add_builtin = [this](int id) { add_builtin_widget(id); };
		widgets.add_file = [this](const std::string& file) { import_plugin(file); };
		widgets.add_shape = [this](model::ShapeWidget::Kind kind) { add_widget(model::WidgetType::Shape, kind); };
		widgets.shape_grid = shape_grid;
		widgets.data_menu = [this] { data_menu(); };
		widgets.export_selection = [this] { open_plugin_export(); };
		widgets.show_guide = [this](const model::PluginInfo& info) { show_plugin_guide(info); };
		widgets.review_script = [this](const std::string& code) { findings_list(script_findings(code)); };
		widgets.adopt = [this](SlideModel& m) { adopt(m); };
		widgets.draw_model = [this](const SlideModel* m, const ImVec2& a, const ImVec2& b) { draw_model(m, a, b, true); };
		widgets.label = widget_label;
		widgets.status = [this](const std::string& text) { status(text); };
		widgets.save_preferences = [this] { save_preferences(); };
		_widgets_window = std::make_unique<WidgetsWindow>(_presentation, _prefs, _textures, *_widget_files, *_object_library, std::move(widgets));
	}

	// What the panels ask of the parts of the creation mode
	model::ShapeWidget* App::edited_points() { return _canvas->edited_points(); }
	void App::edit_points(bool on) { _canvas->edit_points(on); }
	void App::convert_to_points(model::ShapeWidget& shape) { _canvas->convert_to_points(shape); }
	void App::grow_shape(model::ShapeWidget& shape, float by) { _canvas->grow_shape(shape, by); }
	float& App::grow_by() { return _canvas->grow_by; }
	bool App::join_rows(model::Slide& slide) { return _canvas->join_rows(slide); }
	bool App::convertible(const model::ShapeWidget& shape) { return can_convert(shape); }
	std::vector<ImVec2> App::points_of(const model::ShapeWidget& shape) { return local_points(shape); }
	void App::refit(model::ShapeWidget& shape, const ImVec2& center, const std::vector<ImVec2>& points) { fit_points(shape, center, points); }
	bool App::typed_port_row(const std::string& label, std::string& name, model::PortType type) { return typed_channel_row(_presentation, label, name, type); }

	void App::command_palette()
	{
		_palette->draw([this] { return palette_entries(); });
	}

	std::vector<PaletteEntry> App::palette_entries()
	{
		std::vector<PaletteEntry> entries;
		auto action = [&](const char* key, const char* shortcut, std::function<void()> run) {
			entries.push_back({ TR(key), shortcut, std::move(run) });
		};
		// during the talk, only the places to go and the channels
		if (!_presenting)
		{
			action("MENU_PRESENT", "F5", [this] { start_presenting(true); });
			action("MENU_PRESENT_HERE", "Shift+F5", [this] { start_presenting(false); });
			action("MENU_REHEARSE", "Ctrl+F5", [this] { start_rehearsal(); });
			action("MENU_OVERVIEW", "", [this] { overview(true); });
			action("MENU_CREATION_MODE", "Ctrl+E", [this] { _editing = !_editing; });
			action("MENU_NEW", "Ctrl+N", [this] { request(Pending::Choose); });
			action("MENU_OPEN", "Ctrl+O", [this] { ask_open(); });
			action("MENU_SAVE", "Ctrl+S", [this] { save(); });
			action("MENU_SAVE_AS", "Ctrl+Shift+S", [this] { save_as(); });
			action("MENU_FIND", "Ctrl+F", [this] { _find_window->show = true; });
			action("MENU_HISTORY", "Ctrl+H", [this] { _history_window->toggle(); });
			action("MENU_PRESENTER", "Ctrl+P", [this] { toggle_presenter(); });
			action("MENU_LOG", "Ctrl+L", [this] { toggle_panel(Panel::Log); });
			action("MENU_CHANNELS", "Ctrl+I", [this] { toggle_panel(Panel::Channels); });
			action("MENU_PREFERENCES", "Ctrl+,", [this] { _preferences_editor->open = true; });
		}
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			const model::Slide& slide = _presentation.slides[s];
			const std::string number = std::to_string(s + 1);
			entries.push_back({ number + "  " + i18n::local(slide.title), TR("PALETTE_SLIDE"), [this, s] { go_to(s, -1); } });
			for (int w = 0; w < (int)slide.widgets.size(); w++)
				entries.push_back({ number + " \xC2\xB7 " + widget_label(*slide.widgets[w]), TR("PALETTE_WIDGET"), [this, s, w] { go_to(s, w); } });
		}
		_channels_checked = -1.0;
		refresh_channel_rows();
		for (const auto& [name, row] : _channel_rows)
			entries.push_back({ name, TR("PALETTE_CHANNEL"), [this, name = name] {
				if (!_show_channels)
					toggle_panel(Panel::Channels);
				_panel_select = Panel::Channels;
				_channel_selected = name, std::snprintf(_channels_filter.InputBuf, sizeof _channels_filter.InputBuf, "%s", name.c_str()), _channels_filter.Build(), _channels_curves = false, _channel_forced_text.clear();
			} });
		return entries;
	}

	void App::find_window()
	{
		if (_presenting)
			return;
		FindWindow::Actions actions;
		actions.label = widget_label;
		actions.go_to = [this](int slide, int widget) { go_to(slide, widget); };
		actions.is_channel = [this](const std::string& name) {
			_channels_checked = -1.0;
			refresh_channel_rows();
			return taken(name);
		};
		actions.rename_channel = [this](const std::string& from, const std::string& to) { rename_channel(from, to); };
		actions.touch = [this] { touch(); };
		_find_window->draw(_presentation, actions);
	}

	void App::timeline_window()
	{
		if (_presenting)
			return;
		TimelineWindow::Actions actions;
		actions.clock = [this] { return opening_clock(); };
		actions.label = widget_label;
		actions.go_to = [this](int widget) { go_to(_slide, widget); };
		actions.locked = [this](int widget) { return is_locked(_slide, widget); };
		actions.touch = [this] { touch(); };
		const bool current = _slide >= 0 && _slide < (int)_presentation.slides.size();
		_timeline->draw(current ? &_presentation.slides[_slide] : nullptr, _widget, actions);
	}

	void App::new_window()
	{
		if (!_new_window->draw(*_renderer, _textures, _prefs.background))
			return;
		// a new document, without a folder: a blank one starts with a single empty slide
		new_presentation();
		_new_window->make(_presentation);
		if (_new_window->blank())
			_presentation.slides.clear(), _presentation.title.clear();
		else
			pyscript::set_data(_presentation.script_data);
		if (_presentation.styles.empty())
			default_styles();
		_presentation.meta.created = model::Meta::today(), _presentation.meta.modified.clear();
		reset_history();
	}

	void App::objects_window()
	{
		if (_presenting || !_editing)
			return;
		ObjectLibrary::Actions actions;
		actions.add_file = [this](const std::string& path) { return add_media(path); };
		actions.add_object = [this](const std::string& path) { return add_object(path); };
		actions.status = [this](const std::string& text) { status(text); };
		_object_library->draw(*_renderer, _textures, actions);
	}

	void App::widgets_window()
	{
		const bool locked = _slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].locked;
		_widgets_window->draw(_window.font("mono"), _editing && !_presenting, locked, !selection().empty());
	}

	void App::history_window()
	{
		if (!_history_window->show)
			return;
		HistoryWindow::Actions actions;
		actions.settle = [this] {
			if (_history->changed() && !ImGui::IsAnyItemActive() && !text_editing() && !_canvas->grabbing())
				commit();
		};
		actions.undo = [this] { undo(); };
		actions.redo = [this] { redo(); };
		actions.state = [this] { return json::dump(_presentation.to_json(), false); };
		actions.restore = [this](const std::string& file) { restore_version(file); };
		_history_window->draw(*_history, versions_folder(), _prefs.light(), actions);
	}

	void App::start_rehearsal()
	{
		start_presenting(true);
		if (!_presenting)
			return;
		_rehearsal->start(_presentation.slides.size());
		_talk_start = glfwGetTime();
	}

	void App::rehearsal_window()
	{
		if (_presenting)
			return;
		Rehearsal::Actions actions;
		actions.go_to = [this](int slide) { go_to(slide, -1); };
		actions.start = [this] { start_rehearsal(); };
		actions.touch = [this] { touch(); };
		_rehearsal->draw(_presentation, _slide, actions);
	}
}
