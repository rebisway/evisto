// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Recorder: a talk is recorded while it is given, then played again by itself. The steps and the moves of the view are
// recorded as such; the mouse and the keys are taken from the queue of ImGui, before it reads them, and put back there by
// the playback, so that the scripts react as they did.

#include "app/app.h"
#include "app/annotations.h"
#include "devices/media/player.h"
#include "devices/media/sound.h"
#include "model/recording.h"
#include "script/pyscript.h"
#include "settings/preferences.h"
#include "app/export_manager.h"
#include "app/recording_manager.h"
#include "app/script_manager.h"
#include "app/presentation_player.h"
#include "app/runtime/channel_manager.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_internal.h"
#include "devices/media/encoder.h"
#include "imgui_widgets.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <ctime>

namespace w = imgui_widgets;

namespace ui
{
	using Event = model::RecordedEvent;

	static constexpr double view_period = 0.05;			// seconds between two recorded places of the view, or of the mouse
	static constexpr double view_glide = 0.12;			// seconds the playback takes to reach the next one
	static constexpr double bar_delay = 2.5;			// seconds the bar stays after a move of the mouse
	static constexpr double voice_gap = 0.15;			// seconds between the narration and the talk before it is moved
	static constexpr double voice_settle = 0.5;			// seconds left to the player after that
	static constexpr double restart_after = 2.0;		// "previous" goes back to the start of the step when it is older

	static std::string time_text(double seconds)
	{
		const int s = (int)(seconds + 0.5);
		char text[32];
		if (s >= 3600)
			std::snprintf(text, sizeof(text), "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
		else
			std::snprintf(text, sizeof(text), "%d:%02d", s / 60, s % 60);
		return text;
	}

	// Bar of the level of the microphone, on a scale of 50 dB: a normal voice fills two thirds of it
	static void draw_level(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float level)
	{
		const float part = std::clamp(1.0f + std::log10(std::max(level, 1e-5f)) * 0.4f, 0.0f, 1.0f);
		const float r = (b.y - a.y) * 0.5f;
		dl->AddRectFilled(a, b, IM_COL32(120, 125, 140, 110), r);
		if (part > 0.0f)
			dl->AddRectFilled(a, ImVec2(a.x + std::max((b.x - a.x) * part, r * 2.0f), b.y), level > 0.95f ? IM_COL32(235, 70, 60, 255) : IM_COL32(90, 200, 120, 255), r);
	}

	static ImGuiKey key_named(const std::string& name)
	{
		for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; k++)
			if (name == ImGui::GetKeyName((ImGuiKey)k))
				return (ImGuiKey)k;
		for (ImGuiKey k : { ImGuiMod_Ctrl, ImGuiMod_Shift, ImGuiMod_Alt, ImGuiMod_Super })
			if (name == ImGui::GetKeyName(k))
				return k;
		return ImGuiKey_None;
	}

	void App::hook_inputs()
	{
		ImGuiContextHook hook;
		hook.Type = ImGuiContextHookType_NewFramePre;
		hook.UserData = this;
		hook.Callback = [](ImGuiContext*, ImGuiContextHook* h) { static_cast<App*>(h->UserData)->filter_inputs(); };
		_recording_manager->input_hook = ImGui::AddContextHook(ImGui::GetCurrentContext(), &hook);
		ImGuiContextHook drawn;
		drawn.Type = ImGuiContextHookType_RenderPost;
		drawn.UserData = this;
		drawn.Callback = [](ImGuiContext*, ImGuiContextHook* h) {
			if (App* app = static_cast<App*>(h->UserData); app->_export_manager->movie)
				app->movie_picture();
		};
		_recording_manager->drawn_hook = ImGui::AddContextHook(ImGui::GetCurrentContext(), &drawn);
	}

	void App::unhook_inputs()
	{
		if (!ImGui::GetCurrentContext())
			return;
		ImGui::RemoveContextHook(ImGui::GetCurrentContext(), _recording_manager->input_hook);
		ImGui::RemoveContextHook(ImGui::GetCurrentContext(), _recording_manager->drawn_hook);
	}

	// Before each frame, with the events ImGui is about to read
	void App::filter_inputs()
	{
		if (_export_manager->movie)
			movie_frame();
		if (_recording_manager->recording_now)
			record_inputs();
		else if (_recording_manager->playback.playing)
			play_inputs();
	}

	// ---- Recording ----

	void App::add_event(Event e) { _recording_manager->add_event(std::move(e), glfwGetTime()); }

	void App::start_recording()
	{
		if (_presenting || _export_manager->job || _presentation.slides.empty())
			return;
		// the scripts start again, as they will for the playback
		keep_script_data(true);
		pyscript::forget_all();
		pyscript::set_data(_presentation.script_data);
		start_presenting(true);
		if (!_presenting)
			return;
		pyscript::set_repeatable(true);
		_recording_manager->begin(_presentation, glfwGetTime());
		if (_prefs.record_voice)
			start_voice();
		Event e;
		e.kind = Event::Overview;
		add_event(e);
	}

	// Called when the presentation ends
	void App::finish_recording()
	{
		if (!_recording_manager->recording_now)
			return;
		_recording_manager->recording_now = false;
		pyscript::set_repeatable(false);
		_recording_manager->recording.duration = glfwGetTime() - _recording_manager->record_start;
		finish_voice();
		_modified = true;
		_recording_manager->show_recorder = true;
	}

	void App::record_step(int slide, int widget, bool whole)
	{
		if (!_recording_manager->recording_now)
			return;
		Event e;
		e.kind = slide < 0 ? Event::Overview : Event::Step;
		e.a = slide, e.b = widget, e.whole = whole && widget >= 0;
		add_event(e);
		_recording_manager->view_set = true;
	}

	// The view moved by hand, at the end of a frame
	void App::record_view()
	{
		if (!_recording_manager->recording_now)
			return;
		const view::View& v = _camera.target();
		const bool moved = v.center.x != _recording_manager->last_view.center.x || v.center.y != _recording_manager->last_view.center.y || v.scale != _recording_manager->last_view.scale || v.angle != _recording_manager->last_view.angle;
		const double now = glfwGetTime();
		if (_recording_manager->view_set || !moved)
		{
			_recording_manager->last_view = v;
			_recording_manager->view_set = false;
			return;
		}
		if (now - _recording_manager->recorded_view < view_period)
			return;
		const ImVec2 size = _camera.viewport_size();
		Event e;
		e.kind = Event::View;
		e.x = v.center.x, e.y = v.center.y, e.angle = v.angle;
		e.size = std::min(size.x, size.y) / v.scale;
		add_event(e);
		_recording_manager->last_view = v;
		_recording_manager->recorded_view = now;
	}

	void App::record_inputs()
	{
		ImGuiContext& g = *ImGui::GetCurrentContext();
		const double now = glfwGetTime();
		auto record_mouse = [&](const ImVec2& screen) {
			const ImVec2 world = _camera.to_world(screen);
			Event e;
			e.kind = Event::Mouse;
			e.x = world.x, e.y = world.y;
			add_event(e);
			_recording_manager->recorded_mouse = now;
			_recording_manager->mouse_waits = false;
		};
		for (const ImGuiInputEvent& in : g.InputEventsQueue)
		{
			if (in.EventId <= _recording_manager->record_id)						// left by ImGui for this frame
				continue;
			_recording_manager->record_id = in.EventId;
			Event e;
			switch (in.Type)
			{
			case ImGuiInputEventType_MousePos:
				if (in.MousePos.PosX == -FLT_MAX || (in.MousePos.PosX == _recording_manager->mouse_at.x && in.MousePos.PosY == _recording_manager->mouse_at.y))
					break;
				_recording_manager->mouse_at = ImVec2(in.MousePos.PosX, in.MousePos.PosY);
				_recording_manager->mouse_waits = true;
				break;
			case ImGuiInputEventType_MouseButton:
				record_mouse(_recording_manager->mouse_at);						// exactly there, whatever the view did since the last move
				e.kind = Event::Button;
				e.a = in.MouseButton.Button, e.b = in.MouseButton.Down;
				add_event(e);
				break;
			case ImGuiInputEventType_MouseWheel:
				e.kind = Event::Wheel;
				e.x = in.MouseWheel.WheelX, e.y = in.MouseWheel.WheelY;
				add_event(e);
				break;
			case ImGuiInputEventType_Key:
			{
				// only the keys meant for a script: the others make steps, recorded as such
				const ImGuiKey key = in.Key.Key;
				const bool held = std::find(_recording_manager->recorded_keys.begin(), _recording_manager->recorded_keys.end(), (int)key) != _recording_manager->recorded_keys.end();
				if (in.Key.Down ? !held && (g.IO.WantTextInput || pyscript::key_claimed(key)) : held)
				{
					e.kind = Event::Key;
					e.key = ImGui::GetKeyName(key);
					e.b = in.Key.Down;
					add_event(e);
					if (in.Key.Down)
						_recording_manager->recorded_keys.push_back(key);
					else
						_recording_manager->recorded_keys.erase(std::remove(_recording_manager->recorded_keys.begin(), _recording_manager->recorded_keys.end(), (int)key), _recording_manager->recorded_keys.end());
				}
				break;
			}
			case ImGuiInputEventType_Text:
				if (g.IO.WantTextInput)
				{
					e.kind = Event::Text;
					e.a = (int)in.Text.Char;
					add_event(e);
				}
				break;
			default:
				break;
			}
		}
		if (_recording_manager->mouse_waits && now - _recording_manager->recorded_mouse >= view_period)
			record_mouse(_recording_manager->mouse_at);
	}

	// ---- Narration ----

	// The microphone records from now on into a temporary file, copied beside the recording when the presentation is saved
	void App::start_voice()
	{
		_recording_manager->voice_path = new_work_folder() + "/" + model::Recording::voice_name;
		_recording_manager->microphone.start(_prefs.microphone, _recording_manager->voice_path);
	}

	void App::finish_voice()
	{
		if (!_recording_manager->microphone.running())
			return;
		const double seconds = _recording_manager->microphone.stop();
		const std::string error = _recording_manager->microphone.error();
		if (seconds > 0.0)
			_recording_manager->recording.set_voice(_recording_manager->voice_path, seconds), _modified = true;
		if (!error.empty())
			status(TR(error.c_str()), true);
	}

	// The talk plays again while the presenter speaks
	void App::start_dubbing()
	{
		if (!media::Microphone::available())
			return;
		start_playback();
		if (!_recording_manager->playback.playing)
			return;
		_recording_manager->dubbing = true;
		start_voice();
	}

	// Keeps the narration at the place of the talk: both go on at the same speed, so it is only moved after a jump
	void App::play_voice()
	{
		const double at = _recording_manager->playback.paused || _recording_manager->dubbing ? -1.0 : _recording_manager->recording.voice_at(_recording_manager->playback.time);
		if (at < 0.0)
		{
			if (_recording_manager->voice && _recording_manager->voice->playing())
				_recording_manager->voice->pause();
			return;
		}
		if (!_recording_manager->voice)
		{
			std::string error;
			if (_recording_manager->voice_failed)
				return;
			_recording_manager->voice = media::Player::open(_recording_manager->recording.voice_file, error);
			_recording_manager->voice_failed = !_recording_manager->voice;
			if (!_recording_manager->voice)
			{
				Logger::error("Narration: " + error);
				return;
			}
			_recording_manager->voice_moved = -voice_settle;
		}
		const double now = play_now(), gap = std::abs(_recording_manager->voice->time() - at);
		if (!_recording_manager->voice->playing())
		{
			if (gap > (_export_manager->movie ? 0.001 : voice_gap * 0.5))
				_recording_manager->voice->seek(at), _recording_manager->voice_moved = now;
			_recording_manager->voice->play();
		}
		else if (gap > voice_gap && now - _recording_manager->voice_moved > voice_settle)
			_recording_manager->voice->seek(at), _recording_manager->voice_moved = now;
	}

	// ---- Playback ----

	void App::start_playback()
	{
		if (_presenting || _export_manager->job || _recording_manager->recording.empty() || _presentation.slides.empty())
			return;
		// the scripts start again from the data they had; what the user typed comes back at the end
		keep_script_data(true);
		_recording_manager->playback.kept_scripts_used = _script_manager->scripts_used;
		start_presenting(true);
		if (!_presenting)
			return;
		_recording_manager->playback.playing = true;
		pyscript::set_repeatable(true);
		rewind_playback();
	}

	void App::rewind_playback()
	{
		pyscript::forget_all();
		_recording_manager->playback.data = _recording_manager->recording.data;
		pyscript::set_data(_recording_manager->playback.data);
		_channels->invalidate();
		release_inputs();
		_recording_manager->playback.moves.clear();
		_recording_manager->playback.time = 0.0;
		_recording_manager->playback.next = 0;
		_annotations->reset();
		_recording_manager->playback.clock = play_now();
		_recording_manager->playback.moved = -bar_delay;
		pause_playback(false);
	}

	void App::stop_playback()
	{
		if (!_recording_manager->playback.playing)
			return;
		pause_playback(false);
		release_inputs();
		_recording_manager->playback.playing = false;
		_recording_manager->voice.reset();										// it holds its file open
		_recording_manager->voice_failed = false;
		if (_recording_manager->dubbing)
		{
			finish_voice();
			_recording_manager->dubbing = false;
			_recording_manager->show_recorder = true;
		}
		pyscript::set_repeatable(false);
		_recording_manager->playback.moves.clear();
		ImGui::GetIO().MouseDrawCursor = false;
		pyscript::forget_all();
		pyscript::set_data(_presentation.script_data);
		_script_manager->scripts_used = _recording_manager->playback.kept_scripts_used;
		_channels->invalidate();
	}

	void App::pause_playback(bool paused)
	{
		_recording_manager->playback.paused = paused;
		_recording_manager->microphone.pause(paused);
		if (paused)
			release_inputs();
		for (const model::Slide& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Script)
					pyscript::set_paused(widget.get(), paused);
	}

	// Nothing stays pressed when the playback leaves the mouse and the keys
	void App::release_inputs()
	{
		ImGuiIO& io = ImGui::GetIO();
		for (int button : _recording_manager->playback.held_buttons)
			io.AddMouseButtonEvent(button, false);
		for (int key : _recording_manager->playback.held_keys)
			io.AddKeyEvent((ImGuiKey)key, false);
		_recording_manager->playback.held_buttons.clear();
		_recording_manager->playback.held_keys.clear();
	}

	int App::recorded_slide(int slide) const { return RecordingManager::recorded_slide(_presentation, _recording_manager->recording, slide); }

	void App::play_inputs()
	{
		ImGuiContext& g = *ImGui::GetCurrentContext();
		ImGuiIO& io = g.IO;
		const double now = play_now();
		// a window being built does not make the talk jump, but the one who speaks does not wait
		const double elapsed = _recording_manager->dubbing ? now - _recording_manager->playback.clock : std::min(now - _recording_manager->playback.clock, 0.25);
		_recording_manager->playback.clock = now;

		// the keys and the buttons of the user drive the playback; paused, they also reach the interface
		ImVector<ImGuiInputEvent> kept;
		for (const ImGuiInputEvent& in : g.InputEventsQueue)
		{
			if (std::find(_recording_manager->playback.ids.begin(), _recording_manager->playback.ids.end(), in.EventId) != _recording_manager->playback.ids.end())
			{
				kept.push_back(in);
				continue;
			}
			if (_export_manager->movie)											// only one thing to ask, and nothing of the user in the video
			{
				if (in.Type == ImGuiInputEventType_Key && in.Key.Down && in.Key.Key == ImGuiKey_Escape)
					cancel_movie();
				else if (in.Type == ImGuiInputEventType_Focus)
					kept.push_back(in);
				continue;
			}
			bool keep = _recording_manager->playback.paused;
			if (in.Type == ImGuiInputEventType_MousePos)
			{
				if (in.MousePos.PosX != _recording_manager->mouse_at.x || in.MousePos.PosY != _recording_manager->mouse_at.y)
				{
					if (_recording_manager->mouse_known)
						_recording_manager->playback.moved = now;
					_recording_manager->mouse_at = ImVec2(in.MousePos.PosX, in.MousePos.PosY);
					_recording_manager->mouse_known = true;
				}
			}
			else if (in.Type == ImGuiInputEventType_MouseButton)
			{
				if (in.MouseButton.Down && !_recording_manager->playback.paused)
					_recording_manager->playback.order = PlayOrder::Toggle;
				keep |= !in.MouseButton.Down;
			}
			else if (in.Type == ImGuiInputEventType_Key)
			{
				if (in.Key.Down && !(_recording_manager->playback.paused && io.WantTextInput))
				{
					switch (in.Key.Key)
					{
					case ImGuiKey_Escape:
					case ImGuiKey_F5: _recording_manager->playback.order = PlayOrder::Stop; keep = false; break;
					case ImGuiKey_Space: _recording_manager->playback.order = PlayOrder::Toggle; keep = false; break;
					case ImGuiKey_RightArrow:
					case ImGuiKey_PageDown: _recording_manager->playback.order = PlayOrder::Next; keep = false; break;
					case ImGuiKey_LeftArrow:
					case ImGuiKey_PageUp: _recording_manager->playback.order = PlayOrder::Previous; keep = false; break;
					default: break;
					}
				}
				keep |= !in.Key.Down;
			}
			else if (in.Type != ImGuiInputEventType_MouseWheel && in.Type != ImGuiInputEventType_Text)
				keep = true;
			if (keep)
				kept.push_back(in);
		}
		g.InputEventsQueue.swap(kept);
		// what the playback adds from here is its own
		const ImU32 first_id = g.InputEventsNextEventId;
		_recording_manager->playback.ids.erase(std::remove_if(_recording_manager->playback.ids.begin(), _recording_manager->playback.ids.end(), [&](ImU32 id) {
			return std::none_of(g.InputEventsQueue.begin(), g.InputEventsQueue.end(), [&](const ImGuiInputEvent& in) { return in.EventId == id; });
		}), _recording_manager->playback.ids.end());
		if (_recording_manager->playback.paused)
		{
			io.AddMousePosEvent(_recording_manager->mouse_at.x, _recording_manager->mouse_at.y);			// the pointer of the user again
			return;
		}

		_recording_manager->playback.time = _export_manager->movie ? now : _recording_manager->playback.time + elapsed;
		const auto& events = _recording_manager->recording.events;
		// a press, the last move and the release take a frame each: in a single one, a control would miss the end of a drag
		for (bool more = true; more && _recording_manager->playback.next < events.size() && events[_recording_manager->playback.next].time <= _recording_manager->playback.time; _recording_manager->playback.next++)
		{
			const Event& e = events[_recording_manager->playback.next];
			more = e.kind != Event::Button && !(e.kind == Event::Mouse && !_recording_manager->playback.held_buttons.empty());
			switch (e.kind)
			{
			case Event::Mouse:
			{
				const ImVec2 p = _camera.to_screen(ImVec2(e.x, e.y));
				io.AddMousePosEvent(p.x, p.y);
				break;
			}
			case Event::Button:
				if (e.a < 0 || e.a >= ImGuiMouseButton_COUNT)
					break;
				io.AddMouseButtonEvent(e.a, e.b != 0);
				_recording_manager->playback.held_buttons.erase(std::remove(_recording_manager->playback.held_buttons.begin(), _recording_manager->playback.held_buttons.end(), e.a), _recording_manager->playback.held_buttons.end());
				if (e.b)
					_recording_manager->playback.held_buttons.push_back(e.a);
				break;
			case Event::Wheel:
				io.AddMouseWheelEvent(e.x, e.y);
				break;
			case Event::Key:
				if (const ImGuiKey key = key_named(e.key); key != ImGuiKey_None)
				{
					io.AddKeyEvent(key, e.b != 0);
					_recording_manager->playback.held_keys.erase(std::remove(_recording_manager->playback.held_keys.begin(), _recording_manager->playback.held_keys.end(), (int)key), _recording_manager->playback.held_keys.end());
					if (e.b)
						_recording_manager->playback.held_keys.push_back(key);
				}
				break;
			case Event::Text:
				io.AddInputCharacter((unsigned int)e.a);
				break;
			default:
				_recording_manager->playback.moves.push_back(_recording_manager->playback.next);				// in the frame: the view and the media
				break;
			}
		}
		for (ImU32 id = first_id; id < g.InputEventsNextEventId; id++)
			_recording_manager->playback.ids.push_back(id);
	}

	void App::play_event(const Event& e, bool at_once)
	{
		const int slide = recorded_slide(e.a);
		_recording_manager->playback.call = true;
		if (e.kind == Event::Overview)
		{
			overview(!at_once);
			if (&e == &_recording_manager->recording.events.front())
				begin_opening();							// played as it was while recording
		}
		else if (e.kind == Event::Step)
			go_to(slide, e.b, 0, e.whole);
		else if (e.kind == Event::View)
		{
			const ImVec2 size = _camera.viewport_size();
			const view::View v{ ImVec2(e.x, e.y), std::clamp(std::min(size.x, size.y) / e.size, view::Camera::min_scale, view::Camera::max_scale), e.angle };
			_camera.move_to(v, at_once ? 0.0 : view_glide);
		}
		else if (e.kind == Event::Ink)
			_annotations->play(e);
		else if (e.kind == Event::Media && slide >= 0 && slide < (int)_presentation.slides.size()
			&& e.b >= 0 && e.b < (int)_presentation.slides[slide].widgets.size())
			media_toggle(*_presentation.slides[slide].widgets[e.b]);
		_recording_manager->playback.call = false;
	}

	// At the start of a frame: the orders of the user, then the steps that are due
	void App::playback()
	{
		if (!_recording_manager->playback.playing)
			return;
		if (movie_ended())
			return;
		const PlayOrder order = _recording_manager->playback.order;
		_recording_manager->playback.order = PlayOrder::None;
		switch (order)
		{
		case PlayOrder::Stop: stop_presenting(); return;
		case PlayOrder::Toggle:
			if (_recording_manager->playback.paused && _recording_manager->playback.time >= _recording_manager->recording.duration)
				rewind_playback();
			else
				pause_playback(!_recording_manager->playback.paused);
			break;
		case PlayOrder::Next:
		case PlayOrder::Previous:
			if (!_recording_manager->dubbing)
				play_step(order == PlayOrder::Next ? 1 : -1);
			break;
		case PlayOrder::None: break;
		}
		for (size_t i : _recording_manager->playback.moves)
			if (i < _recording_manager->recording.events.size())
				play_event(_recording_manager->recording.events[i], false);
		_recording_manager->playback.moves.clear();
		if (!_recording_manager->playback.paused && !_export_manager->movie && _recording_manager->playback.time >= _recording_manager->recording.duration)
		{
			if (_recording_manager->dubbing)
				return stop_presenting();
			if (_prefs.playback_loop)
				rewind_playback();
			else
			{
				_recording_manager->playback.time = _recording_manager->recording.duration;
				pause_playback(true);
			}
		}
		play_voice();
		ImGui::GetIO().MouseDrawCursor = !_recording_manager->playback.paused && _prefs.playback_pointer && !_pointer_hidden;
		if (!_recording_manager->playback.paused && !_prefs.playback_pointer)
			ImGui::SetMouseCursor(ImGuiMouseCursor_None);
	}

	void App::seek_playback(double time)
	{
		const auto& events = _recording_manager->recording.events;
		time = std::clamp(time, 0.0, _recording_manager->recording.duration);
		release_inputs();
		_recording_manager->playback.moves.clear();
		_recording_manager->playback.time = time;
		_recording_manager->playback.clock = play_now();
		_recording_manager->playback.next = 0;
		// the annotations as they were at that time
		_annotations->reset();
		while (_recording_manager->playback.next < events.size() && events[_recording_manager->playback.next].time <= time)
		{
			if (events[_recording_manager->playback.next].kind == Event::Ink)
				_annotations->play(events[_recording_manager->playback.next]);
			_recording_manager->playback.next++;
		}
		// the step at that time, then the last move of the view since
		size_t step = _recording_manager->playback.next;
		while (step > 0 && !events[step - 1].is_step())
			step--;
		if (step == 0)
			return;
		play_event(events[step - 1], false);
		for (size_t i = _recording_manager->playback.next; i > step; i--)
			if (events[i - 1].kind == Event::View)
			{
				play_event(events[i - 1], false);
				break;
			}
	}

	void App::play_step(int dir)
	{
		const auto& events = _recording_manager->recording.events;
		double before = 0.0, current = 0.0, next = _recording_manager->recording.duration;
		for (const Event& e : events)
		{
			if (!e.is_step())
				continue;
			if (e.time > _recording_manager->playback.time)
			{
				next = e.time;
				break;
			}
			before = current, current = e.time;
		}
		seek_playback(dir > 0 ? next : _recording_manager->playback.time - current > restart_after ? current : before);
	}

	// ---- Interface ----

	// Time of the recording, or the bar of the playback
	void App::recorder_overlay()
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float em = ImGui::GetFontSize();
		if (_recording_manager->recording_now || (_recording_manager->dubbing && !_recording_manager->playback.paused))
		{
			const std::string text = time_text(_recording_manager->dubbing ? _recording_manager->playback.time : glfwGetTime() - _recording_manager->record_start);
			const ImVec2 size = ImGui::CalcTextSize(text.c_str());
			// level of the voice, or why it is not recorded
			const bool voice = _recording_manager->microphone.running();
			const std::string error = _recording_manager->microphone.error();
			const float meter = !voice ? 0.0f : em * 0.6f + (error.empty() ? em * 4.0f : ImGui::CalcTextSize(TR(error.c_str())).x);
			const ImVec2 b(vp->Pos.x + vp->Size.x - em, vp->Pos.y + em + size.y + em * 0.6f), a(b.x - size.x - em * 2.2f - meter, vp->Pos.y + em);
			ImDrawList* dl = ImGui::GetForegroundDrawList();
			dl->AddRectFilled(a, b, IM_COL32(20, 22, 28, 200), em * 0.5f);
			dl->AddCircleFilled(ImVec2(a.x + em * 0.9f, (a.y + b.y) * 0.5f), em * 0.35f, IM_COL32(235, 70, 60, 255));
			dl->AddText(ImVec2(a.x + em * 1.6f, a.y + em * 0.3f), IM_COL32(240, 240, 245, 255), text.c_str());
			const ImVec2 m(b.x - meter, a.y + em * 0.3f);
			if (voice && !error.empty())
				dl->AddText(m, IM_COL32(255, 170, 60, 255), TR(error.c_str()));
			else if (voice)
				draw_level(dl, ImVec2(m.x, m.y + size.y * 0.3f), ImVec2(m.x + em * 4.0f, m.y + size.y * 0.7f), _recording_manager->microphone.level());
			return;
		}
		if (!_recording_manager->playback.playing || _export_manager->movie || (!_recording_manager->playback.paused && play_now() - _recording_manager->playback.moved > bar_delay))
			return;
		ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y - em), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
		ImGui::SetNextWindowBgAlpha(0.92f);
		// during the playback the mouse is the recorded one: it must not use the bar
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize
			| ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | (_recording_manager->playback.paused ? 0 : ImGuiWindowFlags_NoInputs);
		if (ImGui::Begin("##playback", nullptr, flags))
		{
			ImGui::BeginDisabled(_recording_manager->dubbing);
			if (ImGui::ArrowButton("##previous", ImGuiDir_Left))
				_recording_manager->playback.order = PlayOrder::Previous;
			ImGui::EndDisabled();
			ImGui::SameLine();
			const bool ended = _recording_manager->playback.time >= _recording_manager->recording.duration;
			if (ImGui::Button(TR(!_recording_manager->playback.paused ? "PLAY_PAUSE" : ended ? "PLAY_AGAIN" : "PLAY_RESUME"), ImVec2(em * 8.0f, 0.0f)))
				_recording_manager->playback.order = PlayOrder::Toggle;
			ImGui::SameLine();
			ImGui::BeginDisabled(_recording_manager->dubbing);
			if (ImGui::ArrowButton("##next", ImGuiDir_Right))
				_recording_manager->playback.order = PlayOrder::Next;
			ImGui::SameLine();
			float at = (float)_recording_manager->playback.time;
			ImGui::SetNextItemWidth(std::min(em * 22.0f, vp->Size.x * 0.35f));
			if (ImGui::SliderFloat("##time", &at, 0.0f, (float)_recording_manager->recording.duration, (time_text(_recording_manager->playback.time) + " / " + time_text(_recording_manager->recording.duration)).c_str(), ImGuiSliderFlags_NoInput))
				seek_playback(at);
			ImGui::SameLine();
			if (ImGui::Checkbox(TR("PLAY_LOOP"), &_prefs.playback_loop))
				save_preferences();
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button(TR("PLAY_STOP")))
				_recording_manager->playback.order = PlayOrder::Stop;
			if (!_recording_manager->dubbing)
				ImGui::TextDisabled("%s", TR(_recording_manager->playback.paused ? "PLAY_HINT_PAUSED" : "PLAY_HINT"));
		}
		ImGui::End();
	}

	void App::recorder_window()
	{
		// the level is only listened to while it can be seen
		if (!_presenting && _recording_manager->microphone.running() && !(_recording_manager->show_recorder && _prefs.record_voice && _recording_manager->recorder_seen))
			_recording_manager->microphone.stop();
		_recording_manager->recorder_seen = false;
		if (!_recording_manager->show_recorder || _presenting)
			return;
		const float em = ImGui::GetFontSize();
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(em * 30.0f, em * 32.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("DLG_RECORDER")) + "###recorder").c_str(), &_recording_manager->show_recorder))
		{
			ImGui::End();
			return;
		}
		_recording_manager->recorder_seen = true;
		bool record = false, dub = false;
		const bool ready = !_presentation.slides.empty() && !_export_manager->job;
		ImGui::BeginDisabled(!ready);
		if (ImGui::Button(TR("REC_START")))
		{
			if (_recording_manager->recording.empty())
				record = true;
			else
				ImGui::OpenPopup("###replace_recording");
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(!ready || _recording_manager->recording.empty());
		if (ImGui::Button(TR("REC_PLAY")))
			start_playback();
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DELETE")))
			ImGui::OpenPopup("###delete_recording");
		if (media::Encoder::available())
		{
			ImGui::SameLine();
			if (ImGui::Button(TR("REC_MOVIE")))
				_export_manager->open_movie = true;
		}
		ImGui::EndDisabled();

		// what would be lost is asked first: the recording is not part of the undo history
		auto confirm = [&](const char* id, const char* text, const char* button) {
			bool yes = false;
			ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
			if (ImGui::BeginPopupModal((std::string(TR("DLG_RECORDER")) + id).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			{
				ImGui::TextUnformatted(TR(text));
				yes = ImGui::Button(TR(button));
				ImGui::SameLine();
				if (yes || ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
					ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
			}
			return yes;
		};
		record |= confirm("###replace_recording", "REC_REPLACE", "REC_START");
		if (confirm("###delete_recording", "REC_DELETE", "BTN_DELETE"))
			_recording_manager->recording = model::Recording(), _recording_manager->before_cut = model::Recording(), _modified = true;

		if (ImGui::Checkbox(TR("PLAY_LOOP"), &_prefs.playback_loop))
			save_preferences();
		ImGui::SameLine();
		if (ImGui::Checkbox(TR("REC_POINTER"), &_prefs.playback_pointer))
			save_preferences();
		if (media::Microphone::available())
		{
			if (ImGui::Checkbox(TR("REC_VOICE"), &_prefs.record_voice))
				save_preferences();
			ImGui::SetItemTooltip("%s", TR("REC_VOICE_TIP"));
			if (_prefs.record_voice)
				microphone_choice();
			if (!_recording_manager->recording.empty())
			{
				ImGui::AlignTextToFramePadding();
				if (_recording_manager->recording.voice_duration > 0.0)
					ImGui::TextUnformatted(i18n::fmt(TR("REC_VOICE_INFO"), time_text(_recording_manager->recording.voice_duration).c_str()).c_str());
				else
					ImGui::TextDisabled("%s", TR("REC_VOICE_NONE"));
				ImGui::SameLine();
				ImGui::BeginDisabled(!ready);
				if (ImGui::Button(TR("REC_VOICE_ADD")))
				{
					if (_recording_manager->recording.voice_duration > 0.0)
						ImGui::OpenPopup("###replace_voice");
					else
						dub = true;
				}
				ImGui::SetItemTooltip("%s", TR("REC_VOICE_ADD_TIP"));
				ImGui::EndDisabled();
				if (_recording_manager->recording.voice_duration > 0.0)
				{
					ImGui::SameLine();
					if (ImGui::Button(TR("REC_VOICE_REMOVE")))
						ImGui::OpenPopup("###delete_voice");
				}
				dub |= confirm("###replace_voice", "REC_VOICE_REPLACE", "REC_VOICE_ADD");
				if (confirm("###delete_voice", "REC_VOICE_DELETE", "BTN_DELETE"))
					_recording_manager->recording.remove_voice(), _modified = true;
			}
		}
		ImGui::Separator();
		if (_recording_manager->recording.empty())
			ImGui::TextWrapped("%s", TR("REC_HELP"));
		else
		{
			const size_t steps = (size_t)std::count_if(_recording_manager->recording.events.begin(), _recording_manager->recording.events.end(), [](const Event& e) { return e.is_step(); });
			ImGui::TextDisabled("%s", i18n::fmt(TR("REC_INFO"), _recording_manager->recording.date.c_str(), time_text(_recording_manager->recording.duration).c_str(), (int)steps).c_str());
			// a cut is taken back here: the recording is not part of the undo history
			if (!_recording_manager->before_cut.empty() && ImGui::Button(TR("REC_CUT_UNDO")))
			{
				_recording_manager->recording = std::move(_recording_manager->before_cut);
				_recording_manager->before_cut = model::Recording();
				_modified = true;
			}
			size_t cut_first = 0, cut_last = 0;							// events to take out
			if (ImGui::BeginTable("##steps", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
			{
				ImGui::TableSetupScrollFreeze(0, 1);
				ImGui::TableSetupColumn(TR("REC_TIME"), ImGuiTableColumnFlags_WidthFixed, em * 4.0f);
				ImGui::TableSetupColumn(TR("REC_STEP"), ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableSetupColumn(TR("REC_DURATION"), ImGuiTableColumnFlags_WidthFixed, em * 6.0f);
				ImGui::TableSetupColumn("##cut", ImGuiTableColumnFlags_WidthFixed, em * 2.0f);
				ImGui::TableHeadersRow();
				for (size_t i = 0; i < _recording_manager->recording.events.size(); i++)
				{
					const Event& e = _recording_manager->recording.events[i];
					if (!e.is_step())
						continue;
					ImGui::TableNextRow();
					ImGui::PushID((int)i);
					ImGui::TableNextColumn();
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted(time_text(e.time).c_str());
					ImGui::TableNextColumn();
					std::string name = TR("PRESENTER_OVERVIEW");
					const int slide = e.kind == Event::Step ? recorded_slide(e.a) : -1;
					if (slide >= 0)
					{
						name = std::to_string(slide + 1);
						if (slide < (int)_presentation.slides.size())
							name += "  " + (e.b < 0 || e.b >= (int)_presentation.slides[slide].widgets.size() ? _presentation.slides[slide].title
								: widget_label(*_presentation.slides[slide].widgets[e.b]));
					}
					ImGui::TextUnformatted(name.c_str());
					ImGui::TableNextColumn();
					double seconds = _recording_manager->recording.step_end(i) - e.time;
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::InputDouble("##duration", &seconds, 0.0, 0.0, "%.1f s", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
						_recording_manager->step_edited = i, _recording_manager->step_seconds = seconds;
					ImGui::TableNextColumn();
					if (ImGui::Button("..."))
						ImGui::OpenPopup("##montage");
					if (ImGui::BeginPopup("##montage"))
					{
						const size_t next = _recording_manager->recording.next_step(i), count = _recording_manager->recording.events.size();
						if (ImGui::MenuItem(TR("REC_CUT"), nullptr, false, i > 0 || next < count))
							cut_first = i, cut_last = next;
						if (ImGui::MenuItem(TR("REC_CUT_BEFORE"), nullptr, false, i > 0))
							cut_first = 0, cut_last = i;
						if (ImGui::MenuItem(TR("REC_CUT_AFTER"), nullptr, false, next < count))
							cut_first = next, cut_last = count;
						ImGui::EndPopup();
					}
					ImGui::PopID();
				}
				ImGui::EndTable();
				if (cut_last > cut_first)
				{
					_recording_manager->before_cut = _recording_manager->recording;
					_recording_manager->recording.cut(cut_first, cut_last);
					_modified = true;
				}
				if (_recording_manager->step_seconds >= 0.0)							// after the table: the events move
				{
					_recording_manager->recording.set_step_duration(_recording_manager->step_edited, _recording_manager->step_seconds);
					_recording_manager->step_seconds = -1.0;
					_modified = true;
				}
			}
		}
		ImGui::End();
		if (record)
			start_recording();
		else if (dub)
			start_dubbing();
	}

	// The device, and its level to check that it hears
	void App::microphone_choice()
	{
		const float em = ImGui::GetFontSize();
		std::string name = TR("MIC_DEFAULT");
		if (!_recording_manager->microphones_known)
			_recording_manager->microphones = media::Microphone::list(), _recording_manager->microphones_known = true;
		for (const media::MicrophoneInfo& m : _recording_manager->microphones)
			if (m.id == _prefs.microphone)
				name = m.name;
		ImGui::SetNextItemWidth(em * 18.0f);
		if (ImGui::BeginCombo("##microphone", name.c_str()))
		{
			if (ImGui::IsWindowAppearing())
				_recording_manager->microphones = media::Microphone::list();
			auto choice = [&](const std::string& id, const std::string& label) {
				ImGui::PushID(id.c_str());
				if (ImGui::Selectable(label.c_str(), _prefs.microphone == id) && _prefs.microphone != id)
				{
					_prefs.microphone = id;
					save_preferences();
					_recording_manager->microphone.stop();						// starts again below with the new one
				}
				ImGui::PopID();
			};
			choice("", TR("MIC_DEFAULT"));
			for (const media::MicrophoneInfo& m : _recording_manager->microphones)
				choice(m.id, m.name);
			ImGui::EndCombo();
		}
		if (!_recording_manager->microphone.running())
			_recording_manager->microphone.start(_prefs.microphone, "");
		ImGui::SameLine();
		const std::string error = _recording_manager->microphone.error();
		if (!error.empty())
		{
			ImGui::TextWrapped("%s", TR(error.c_str()));
			return;
		}
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const float width = std::max(ImGui::GetContentRegionAvail().x, em), h = ImGui::GetFrameHeight();
		draw_level(ImGui::GetWindowDrawList(), ImVec2(p.x, p.y + h * 0.35f), ImVec2(p.x + width, p.y + h * 0.65f), _recording_manager->microphone.level());
		ImGui::Dummy(ImVec2(width, h));
	}
}
