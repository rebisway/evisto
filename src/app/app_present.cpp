// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Presentation mode: the slides alone on the whole monitor, without title bar, menus or panels

#include "app/app.h"
#include "script_manager.h"
#include "editor/canvas_editor.h"
#include "editor/wires.h"
#include "app/rehearsal.h"
#include "model/recording.h"
#include "settings/preferences.h"
#include "app/link_manager.h"
#include "app/camera_controller.h"
#include "app/export_manager.h"
#include "app/recording_manager.h"
#include "app/presentation_player.h"
#include "view/opening.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <utility>

namespace ui
{
	static constexpr double refit_time = 1.0;			// seconds during which the new size of the window frames the step again
	static constexpr int refit_least = 10;				// frames, the same when they are slow

	void restore_window(GLFWwindow* window, const WindowPlacement& p)
	{
		if (p.width < 200 || p.height < 150)
			return;
		// the title bar must be within reach: the monitor of the last time may be gone
		int count = 0;
		GLFWmonitor** monitors = glfwGetMonitors(&count);
		for (int i = 0; i < count; i++)
		{
			int x, y, w, h;
			glfwGetMonitorWorkarea(monitors[i], &x, &y, &w, &h);
			const int seen = std::min(p.x + p.width, x + w) - std::max(p.x, x);
			if (seen < 100 || p.y < y || p.y > y + h - 50)
				continue;
			glfwSetWindowPos(window, p.x, p.y);
			break;
		}
		glfwSetWindowSize(window, p.width, p.height);
		if (p.maximized)
			glfwMaximizeWindow(window);
	}

	void App::follow_window()
	{
		GLFWwindow* window = _window.handle();
		if (!_keep_window || _covers_screen || glfwGetWindowAttrib(window, GLFW_ICONIFIED))
			return;
		_placement->maximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) != 0;
		if (_placement->maximized && _placement->width > 0)
			return;											// the place to come back to is the one before
		if (_placement->maximized)
		{
			// maximized from the start: the place comes from the last time, or is the size asked for
			*_placement = _prefs.window;
			_placement->maximized = true;
			if (_placement->width <= 0)
				*_placement = { 100, 100, 1280, 800, true };
			return;
		}
		glfwGetWindowPos(window, &_placement->x, &_placement->y);
		glfwGetWindowSize(window, &_placement->width, &_placement->height);
	}

	void App::save_window() const
	{
		if (!_keep_window || _placement->width <= 0)
			return;
		// read again: another window of Evisto may have saved other settings since the start
		Preferences latest = _prefs;
		latest.load(_prefs_path);
		latest.window = *_placement;
		latest.save(_prefs_path);
	}

	int App::window_monitor() const
	{
		int x, y, w, h, count = 0;
		glfwGetWindowPos(_window.handle(), &x, &y);
		glfwGetWindowSize(_window.handle(), &w, &h);
		GLFWmonitor** monitors = glfwGetMonitors(&count);
		const int cx = x + w / 2, cy = y + h / 2;
		for (int i = 0; i < count; i++)
		{
			int mx, my;
			glfwGetMonitorPos(monitors[i], &mx, &my);
			const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
			if (mode && cx >= mx && cx < mx + mode->width && cy >= my && cy < my + mode->height)
				return i;
		}
		return 0;
	}

	void App::start_presenting(bool from_start)
	{
		_full_widget = -1;
		if (_presenting)
			return;
		activate_app(0);
		if (!_export_manager->movie)										// a video is drawn off screen: the window stays as it is
			cover_screen();
		if (!_export_manager->movie && !_covers_screen)
			return;
		_wires->forget_talk_mode();
		_presenting = true;
		// the audience does not see the log or the channels unless they are opened during the talk
		_log_before_talk = std::exchange(_show_log, false);
		_channels_before_talk = std::exchange(_show_channels, false);
		_editing = false;
		_canvas->set_tool(CanvasEditor::Tool::None);
		_camera_controller->refit_until = ImGui::GetTime() + refit_time;
		_camera_controller->refit_frames = ImGui::GetFrameCount() + refit_least;
		if (from_start)
			_slide = _widget = -1;
		if (from_start && _presentation.full_script && !_export_manager->movie && start_on_script())
			return;
		if (from_start || _slide < 0)
		{
			overview(false);
			begin_opening();
		}
		else
			_overview_shown = false;
	}

	void App::autostart()
	{
		// the review of the scripts and the other dialogs come first
		if (!_autostart || _script_manager->open_scripts_dialog || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup))
			return;
		_autostart = false;
		if (_presentation.autostart)
		{
			start_presenting(true);
			_began_on_opening = _presenting;
		}
	}

	bool App::start_on_script()
	{
		int slide = -1, widget = -1, count = 0;
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			const auto& shown = _presentation.slides[s];
			for (int i = 0; !shown.hidden && i < (int)shown.widgets.size(); i++)
				if (shown.widgets[i]->type() == model::WidgetType::Script && !shown.widgets[i]->hidden)
					slide = s, widget = i, count++;
		}
		if (count != 1)
			return false;
		_slide = slide;
		_widget = widget;
		_overview_shown = false;
		toggle_full_widget();
		return true;
	}

	// A window without frame over the monitor where it is
	void App::cover_screen()
	{
		_covers_screen = false;
		GLFWwindow* window = _window.handle();
		int count = 0;
		GLFWmonitor** monitors = glfwGetMonitors(&count);
		const GLFWvidmode* mode = count > 0 ? glfwGetVideoMode(monitors[window_monitor()]) : nullptr;
		if (!mode)
			return;
		int mx, my;
		glfwGetMonitorPos(monitors[window_monitor()], &mx, &my);

		// a window without frame covering the monitor, not a full screen of GLFW: that one would stay above the page or the
		// file opened by a link
		_window_maximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) != 0;
		if (_window_maximized)
			glfwRestoreWindow(window);
		glfwGetWindowPos(window, &_window_x, &_window_y);
		glfwGetWindowSize(window, &_window_w, &_window_h);
		glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
		glfwSetWindowPos(window, mx, my);
		glfwSetWindowSize(window, mode->width, mode->height);
		glfwFocusWindow(window);
		_covers_screen = true;
	}

	void App::stop_presenting()
	{
		_full_widget = -1;
		if (!_presenting)
			return;
		finish_recording();
		if (_rehearsal->finish(_presentation, _slide))
			touch();
		stop_playback();
		_show_log = _log_before_talk;
		_show_channels = _channels_before_talk;
		_player->opening().kind = model::Opening::None;
		GLFWwindow* window = _window.handle();
		if (_covers_screen)
		{
			glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
			glfwSetWindowPos(window, _window_x, _window_y);
			glfwSetWindowSize(window, _window_w, _window_h);
			if (_window_maximized)
				glfwMaximizeWindow(window);
		}
		_covers_screen = false;
		_presenting = _began_on_opening = false;
		_editing = true;
		_back_from_talk = true;
		_camera_controller->refit_until = ImGui::GetTime() + refit_time;
		_camera_controller->refit_frames = ImGui::GetFrameCount() + refit_least;
	}

	void App::refit(const ImVec2& previous_size)
	{
		const ImVec2 size = _camera.viewport_size();
		const bool over = ImGui::GetTime() > _camera_controller->refit_until && ImGui::GetFrameCount() > _camera_controller->refit_frames;
		if (over || (size.x == previous_size.x && size.y == previous_size.y))
			return;
		_recording_manager->view_set = true;									// not a move of the presenter
		if (_player->opening().kind != model::Opening::None && _player->opening().holds_view)
			return;											// it frames the talk at each frame
		if (_overview_shown || _slide < 0 || _slide >= (int)_presentation.slides.size())
			overview(false);
		else
			_camera.set(_step_view = framing(_slide, _whole ? -1 : _widget));
	}

	void App::begin_opening() { _player->begin_opening(_presentation); }

	double App::opening_clock() const
	{
		return _recording_manager->playback.playing ? _recording_manager->playback.time : ImGui::GetTime();
	}

	float App::opening_progress() const { return _player->opening_progress(opening_clock()); }

	bool App::opening_left() const
	{
		const view::View& v = _camera.view(), & last = _player->opening().last;
		return _camera.animating() || v.center.x != last.center.x || v.center.y != last.center.y || v.scale != last.scale || v.angle != last.angle;
	}

	void App::end_opening() { _player->end_opening(opening_clock(), _prefs.animation_duration); }

	void App::rest_layout()
	{
		if (_player->opening().kind != model::Opening::None)
			_layout = view::Layout::compute(_presentation);
	}

	void App::opening_layout()
	{
		if (_player->opening().kind == model::Opening::None)
			return;
		if (_player->opening().start < 0.0)
		{
			_player->opening().start = opening_clock();
			_slide = _widget = -1;
			_overview_shown = true;
			_player->opening().last = _camera.fit(_layout.bounds_min, _layout.bounds_max, (float)_prefs.frame_margin);
			_camera.set(_player->opening().last);
		}
		const float t = opening_progress();
		if (t >= 1.0f)
		{
			if (_player->opening().holds_view && !opening_left())
				_camera.set(_camera.fit(_layout.bounds_min, _layout.bounds_max, (float)_prefs.frame_margin));
			_recording_manager->view_set |= _player->opening().holds_view;
			_player->opening().kind = model::Opening::None;
			fly_then();
			return;
		}
		const view::View rest = _camera.fit(_layout.bounds_min, _layout.bounds_max, (float)_prefs.frame_margin);
		view::open_layout(_player->opening().kind, t, _layout, rest, _camera.viewport_size());
	}

	void App::fly_then()
	{
		const int slide = _link_manager->then_slide, widget = _link_manager->then_widget;
		_link_manager->then_slide = _link_manager->then_widget = -1;
		if (slide < 0 || slide >= (int)_presentation.slides.size())
			return;
		go_to(slide, widget < (int)_presentation.slides[slide].widgets.size() ? widget : -1, 1);
	}

	void App::opening_view()
	{
		if (_player->opening().kind == model::Opening::None)
			return;
		if (_player->opening().holds_view && opening_left())
			end_opening();
		// a step taken in this frame was framed on the slides at rest
		rest_layout();
		const view::View rest = _camera.fit(_layout.bounds_min, _layout.bounds_max, (float)_prefs.frame_margin);
		const float t = opening_progress();
		const view::View opened = view::open_view(_player->opening().kind, t, _layout, rest, _camera.viewport_size());
		view::open_layout(_player->opening().kind, t, _layout, rest, _camera.viewport_size());
		if (!_player->opening().holds_view)
			return;
		_camera.set(opened);
		_player->opening().last = _camera.view();
		_recording_manager->view_set = true;									// not a move of the presenter
	}
}
