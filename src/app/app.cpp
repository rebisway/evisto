// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/module_install.h"
#include "app/passphrase_window.h"
#include "common/secret.h"
#include "gpu/camera.h"
#include "gpu/solid.h"
#include "app/app.h"
#include "app/channel_recorder.h"
#include "app/annotations.h"
#include "app/command_palette.h"
#include "app/comments.h"
#include "app/history_window.h"
#include "app/modules_window.h"
#include "app/object_library.h"
#include "app/rehearsal.h"
#include "app/slide_model.h"
#include "app/widget_export.h"
#include "app/widget_files.h"
#include "editor/widgets_window.h"
#include "editor/canvas_editor.h"
#include "editor/inline_editor.h"
#include "editor/wires.h"
#include "app/find_window.h"
#include "app/log_view.h"
#include "app/new_window.h"
#include "app/recovery.h"
#include "app/timeline_window.h"
#include "analysis/checker.h"
#include "common/update_check.h"
#include "core/sequence.h"
#include "devices/media/camera.h"
#include "devices/media/sound.h"
#include "devices/net/vote_server.h"
#include "editor/editor_panels.h"
#include "imgui_app_render.h"
#include "model/recording.h"
#include "remote/channel.h"
#include "script/pyscript.h"
#include "script/popups.h"
#include "script/saves.h"
#include "settings/preferences.h"
#include "view/polygon.h"
#include "view/physics_view.h"
#include "view/renderer.h"
#include "app/offscreen.h"
#include "devices/media/audio_io.h"
#include "common/portable.h"
#include "app/preferences_editor.h"
#include "app/link_manager.h"
#include "app/camera_controller.h"
#include "app/export_manager.h"
#include "app/recording_manager.h"
#include "app/script_manager.h"
#include "app/data_manager.h"
#include "app/presentation_player.h"
#include "editor/editor.h"
#include "app/history_manager.h"
#include "app/document_manager.h"
#include "devices/connection_manager.h"
#include "app/runtime/channel_manager.h"
#include "app/runtime/core_simulation.h"
#include "app/runtime/slide_bodies.h"
#include "devices/core_services.h"
#include "app/fields.h"
#include "editor/curve_edit.h"
#include "devices/media/encoder.h"
#include "view/connector.h"
#include "model/theme.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_internal.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "imgui_md.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <utility>
#include "common/json.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/media.h"
#include "model/widgets/generative.h"
#include "model/widgets/clock.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
#include "model/widgets/connection.h"
#include "model/widgets/data.h"
#include <cfloat>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cctype>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	using Ink = Annotations::Ink;
	using Tool = CanvasEditor::Tool;

	static std::string upper(std::string s)
	{
		for (char& c : s)
			c = (char)std::toupper((unsigned char)c);
		return s;
	}

	static constexpr float pi = 3.14159265358979f;

	static constexpr const char* app_name = "Evisto";
	static constexpr double status_duration = 6.0;		// seconds a message stays in the status bar

	static ImU32 to_imgui(uint32_t rgba)
	{
		return IM_COL32(rgba >> 24 & 0xFF, rgba >> 16 & 0xFF, rgba >> 8 & 0xFF, rgba & 0xFF);
	}

	// Whole file as text; false when it cannot be read
	static bool read_text(const std::string& path, std::string& out)
	{
		std::ifstream f(portable::utf8_path(path), std::ios::binary);
		if (!f)
			return false;
		out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
		return true;
	}

	App::App(imgui_app::Window& window, Preferences& prefs, const std::string& prefs_path, const std::string& folder)
		: _window(window), _prefs(prefs), _prefs_path(prefs_path),
		  _document_manager(std::make_unique<DocumentManager>()), _history(std::make_unique<HistoryManager>()), _player(std::make_unique<PresentationPlayer>()), _presentation(_document_manager->presentation()),
		  _data_manager(std::make_unique<DataManager>()), _script_manager(std::make_unique<ScriptManager>()), _recording_manager(std::make_unique<RecordingManager>()), _export_manager(std::make_unique<ExportManager>()),
		  _camera_controller(std::make_unique<CameraController>()), _link_manager(std::make_unique<LinkManager>()), _preferences_editor(std::make_unique<PreferencesEditor>()),
		  _channels(std::make_unique<ChannelManager>()), _devices(std::make_unique<CoreDevices>(*_channels)), _simulation(std::make_unique<CoreSimulation>(*_channels, *_devices)), _slide_bodies(std::make_unique<SlideBodies>()), _connection_manager(std::make_unique<ConnectionManager>()), _camera(_camera_controller->camera), _layout(_camera_controller->layout), _renderer(std::make_unique<view::Renderer>(view::Fonts{ window.font("text"), window.font("mono"), &_font_cache })), _editor(std::make_unique<Editor>(_presentation, _slide, _widget)),
		  _placement(std::make_unique<WindowPlacement>()), _checker(std::make_unique<analysis::Checker>()), _vote_server(std::make_unique<net::VoteServer>()), _remote(std::make_unique<remote::Server>()),
		  _update(std::make_unique<update::Check>()), _channel_infos(std::make_unique<core::ChannelInfos>()),
		  _log_view(std::make_unique<LogView>()), _recorder(std::make_unique<ChannelRecorder>()), _recovery(std::make_unique<Recovery>(imgui_app::platform::parent_path(prefs_path))), _palette(std::make_unique<CommandPalette>()),
		  _find_window(std::make_unique<FindWindow>()), _timeline(std::make_unique<TimelineWindow>()), _new_window(std::make_unique<NewWindow>()),
		  _panels(std::make_unique<EditorPanels>(*this, *this, *_connection_manager, *_vote_server, _prefs, *_checker, _markdown_field, _code_field, _camera_names, _camera_preview))
	{
		make_windows();
		set_icon(_window.handle());
		i18n::set_texts(&_presentation.translations);
		accept_drops();
		hook_inputs();
		_renderer->fill_text = [this](const std::string& text, std::string& out) { return _channels->fields().fill(text, out); };
		_renderer->control_entry = [this](const model::ControlWidget& c) { const auto it = _keypad_entry.find(&c); return it == _keypad_entry.end() ? std::string() : it->second; };
		_renderer->connection_state = [this](const model::ConnectionWidget& c) { return _connection_manager->status(c); };
		_renderer->gear_angle = [this](const model::GearWidget& g) { return _simulation->gear_angle(g); };
		_renderer->body_places = [this](const std::string& world, const std::string& body) { return _simulation->bodies(world, body); };
		_renderer->physics_error = [this](const model::PhysicsWidget& w) { return _simulation->physics_error(w); };
		_renderer->block_value = [this](const model::BlockWidget& b) { return _simulation->block_output(b); };
		_renderer->channel_value = [this](const std::string& name, double& out) { return _channels->number(name, out); };
		_renderer->channel_vector = [this](const std::string& name, std::vector<double>& out) {
			return core::numbers_of(_channels->store().snapshot()->get(name), out);
		};
		_renderer->file_text = [this](const model::ConnectionWidget& w) {
			const auto found = _files.find(&w);
			return found == _files.end() ? std::string() : found->second.text;
		};
		_renderer->audio_samples = [](const std::string& bus, std::vector<float>& out) { return media::audio_io::samples(bus, out); };
		_renderer->vote_address = [this] { return _vote_server->running() ? _vote_server->address() : std::string(); };
		pyscript::set_files([this](const std::string& file) { return _presentation.path_of(file); });
		pyscript::set_images([this](const std::string& file, uint64_t& texture, int& width, int& height) {
			view::Texture t;
			if (!generated_picture(file, t))
			{
				// "saved:name": a picture kept by ui.save_picture
				const std::string path = file.rfind("saved:", 0) == 0 ? saves::picture(saves::folder(), file.substr(6)) : _presentation.path_of(file);
				t = _textures.get(path);
				if (!t.valid())
					_textures.retry(path);					// the script stops; it runs again once the file or the code is right
			}
			texture = t.id, width = t.width, height = t.height;
			return t.valid();
		});
		_renderer->blur = [this](const ImVec2& size, float radius, const view::Renderer::Scene& scene, view::BlurredPicture& out) {
			return blurred(size, radius, scene, out);
		};
		_offscreen = std::make_unique<Offscreen>([this](imgui_app::render::Target& target, int width, int height, const Offscreen::Fill& fill) { draw_offscreen(target, width, height, fill); });
		_renderer->generated = [this](const std::string& file, view::Texture& out) { return generated_picture(file, out); };
		_renderer->camera_view = [this](const model::CameraWidget& c) { return camera_view(c); };
		_script_manager->scripts_allowed.mode = &_prefs.script_mode;
		_renderer->shaders_allowed = [this] { return _script_manager->scripts_allowed; };
		_renderer->media_view = [this](const model::MediaWidget& m) { return media_view(m); };
		set_theme(_prefs.theme);						// also brings a default background of an earlier version up to date
		remove_work_folders(false);						// left by a crash
		_recovery->find();
		// the document given, else the last presentation when the preferences ask for it
		std::string start = folder;
		if (start.empty() && _prefs.reopen_last && !_prefs.last_document.empty()
			&& can_open(_prefs.last_document))
			start = _prefs.last_document;
		// "file.evo#3" opens it at its slide 3
		int first = 0;
		if (const size_t mark = start.rfind('#'); mark != std::string::npos && mark + 1 < start.size() && !can_open(start)
			&& start.find_first_not_of("0123456789", mark + 1) == std::string::npos)
			first = std::atoi(start.c_str() + mark + 1), start.resize(mark);
		if (!start.empty() && open(start) && first > 0 && !_presentation.slides.empty())
			_link_manager->arrive_slide = std::min(first, (int)_presentation.slides.size()) - 1;
		_editing = _presentation.folder().empty();	// a new document opens in creation mode
		if (_presentation.folder().empty())
			default_styles();
		reset_history();
		update_title();
	}

	App::~App()
	{
		unhook_inputs();
		media_clear();									// the players hold their files open
		camera_clear();
		media::Camera::finish();
		finish_movie(true);
		_recording_manager->voice.reset();
		_recording_manager->microphone.stop();
		media::sound::close();
		remove_work_folders(true);
		_recovery->forget();								// this session ended: saved or given up
		save_window();
	}

	float App::zoom_boost() const { return ImGui::GetIO().KeyShift ? (float)_prefs.zoom_boost : 1.0f; }

	// One frame: keyboard, background work, drawing of the slides, then the windows of the interface
	void App::frame()
	{
		pyscript::begin_mouse_frame(_window.handle());
		if (glfwWindowShouldClose(_window.handle()))
			finish_movie(true);								// the questions below are for the user, not for the video
		// closing the window with unsaved changes: ask first
		if (glfwWindowShouldClose(_window.handle()))
			keep_script_data(true);
		if (glfwWindowShouldClose(_window.handle()) && _modified && !_quit_confirmed)
		{
			glfwSetWindowShouldClose(_window.handle(), GLFW_FALSE);
			request(Pending::Quit);
		}
		else if (glfwWindowShouldClose(_window.handle()))
			leave_talk_state();

		// not while the pictures are kept: a video or an export
		_textures.new_frame(!_export_manager->movie && !_export_manager->job);
		// not while the pictures are kept: a video or an export
		_textures.new_frame(!_export_manager->movie && !_export_manager->job);
		follow_window();
		link_order();
		benchmark_frame();
		remote_frame();
		playback();
		pyscript::lock_captured_keys();
		shortcuts();
		version_tick();
		_recovery->tick(_modified, document(), _presentation);
		if (_export_manager->job)
			_slide_bodies->clear(_presentation);
		export_step();
		plugin_capture_step();
		_channels->set_time(ImGui::GetTime());
		// no longer allowed while some were running: they are stopped
		const bool may_run = _script_manager->scripts_allowed;
		if (!may_run && _script_manager->scripts_ran)
			pyscript::forget_all();
		_script_manager->scripts_ran = may_run;
		if (_script_manager->scripts_allowed.refused())
			_script_manager->open_scripts_dialog = false;
		update_fields();
		step_simulation();
		_devices->connect(_presentation, *_connection_manager, _prefs);
		talk_buttons();
		apps_frame();
		update_hidden(!_editing && !_app_slide);	// an application has all its widgets at once
		step_slide_bodies();
		media_frame();
		camera_frame();
		_renderer->show_blocks = _editing;
		canvas();
		camera_buttons();
		rest_layout();									// the thumbnails and the presenter screen do not follow the opening
		autostart();									// once the slides have their places and the view its size: not so at the first frame
		script_requests();
		if (!_presenting)
		{
			menu_bar();
			apps_tabs();
			if (!_app_slide)
				toolbar();
			apps_window();
		}
		if (_editing)
		{
			_checker->configure(_presentation.language, _prefs.spell_check, _prefs.grammar_check, _prefs.grammar_ignored, i18n::current());
			editor_panel();
			widget_window();
			if (_presenting)
				_inline_editor->close();
			_inline_editor->draw(_window.font("text"), _window.font("mono"), _font_cache, *_checker);
			context_menu();
			// a grammar rule ignored from a menu of a field
			if (_checker->ignored_rules() != _prefs.grammar_ignored)
			{
				_prefs.grammar_ignored = _checker->ignored_rules();
				save_preferences();
			}
		}
		status_bar();
		if (!_presenting)
			properties_window();
		const int theme = _prefs.theme;
		if (!_presenting && _preferences_editor->draw(_prefs))
		{
			if (_prefs.theme != theme)
			{
				const int chosen = _prefs.theme;
				_prefs.theme = theme;
				set_theme(chosen);
			}
			save_preferences();
		}
		unsaved_popup();
		if (const std::string file = _recovery->draw(); !file.empty())
			restore_recovery(file);
		bottom_panel();
		profile_window();
		connections_window();
		command_palette();
		links_ui();
		document_window();
		scripts_dialog();
		welcome_window();
		update_tick();
		new_version_window();
		if (!_presenting)
			history_window();
			find_window();
		script_editor();
		recorder_window();
		movie_window();
		recorder_overlay();
		handle_drops();
		if (_data_manager->edit_data)
			_data_manager->edit_data = false, edit_data();
		import_window();
		library_window();
		media_library_window();
		new_window();
		about_window();
		_modules->draw(_script_manager->open_scripts_dialog);
		passphrase_window(_presentation);
		_rehearsal->tick(_slide, _presenting);
		vote_update();
		presenter();
		rehearsal_window();
		timeline_window();
		_comments->draw_open(_editing && !_presenting);
		_comments->draw_list(_slide, _editing);
		information_window();
		objects_window();
		widgets_window();
		plugin_export_window();
		splash_screen();
		if (_editing)
			_wires->forget_talk_mode();
		if (_editing && !_was_editing && !_back_from_talk)
			_show_widget = true;
		_back_from_talk = false;
		if (_was_editing && !_editing)
		{
			keep_script_data(true);							// tried in creation mode: still work to save
			_script_manager->used_in_creation = _script_manager->scripts_used = false;
		}
		_was_editing = _editing;
		_annotations->draw_bar(_piano_keyboard != nullptr);
		hide_pointer();
		// a change is recorded once it is finished: no field being edited, no widget being dragged
		if (_history->changed() && !ImGui::IsAnyItemActive() && !text_editing() && !_canvas->grabbing())
		{
			route_connectors();
			commit();
		}
		update_title();
		movie_overlay();
		if (_copy_picture)
			_copy_picture = false, copy_picture();
		remote_capture();
		pyscript::end_mouse_frame();
	}


	// ---- Interface ----

	// Shortcuts of the interface; a presentation only keeps Escape and the presenter screen
	void App::shortcuts()
	{
		if (_recording_manager->playback.playing && !_stop_presenting)
			return;													// its keys are read by the playback
		// in an application the keys of the design do nothing
		if (_app_slide)
		{
			if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
				save();
			else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
				ask_open();
			else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_L))
				toggle_panel(Panel::Log);
			return;
		}
		if (!ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_W))
			_wires->toggle();
		if (ImGui::IsKeyChordPressed(ImGuiKey_F11))
			toggle_full_widget();
		if (_presenting)
		{
			// Escape first closes a dialog or leaves a field of a script; the shortcuts of the interface hidden here do nothing
			const bool taken = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || ImGui::GetIO().WantTextInput;
			// Escape puts the pen away, and is otherwise left to the widgets; F5 ends the talk
			if (!taken && _annotations->ink() != Ink::Off && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
				_annotations->put_away();
			else if (_stop_presenting || ImGui::IsKeyPressed(ImGuiKey_F5, false))
				stop_presenting();
			else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_P))
				toggle_presenter();
			else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_K))
				_palette->open();
			else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_L))
				toggle_panel(Panel::Log);
			else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_I))
				toggle_panel(Panel::Channels);
			else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_C))
				_copy_picture = true;
			else if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C) && selected_widget())
				copy_content(*selected_widget());
			_stop_presenting = false;
			return;
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_K))
			_palette->open();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_F))
			_find_window->show = !_find_window->show;
		if (ImGui::IsKeyChordPressed(ImGuiKey_F4) && !_presenting)
			toggle_properties();
		if (_editing && !ImGui::GetIO().WantTextInput && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiKey_M))
			_comments->add(_slide);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_F5))
			start_rehearsal();
		if (ImGui::IsKeyChordPressed(ImGuiKey_F5))
			start_presenting(true);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Shift | ImGuiKey_F5))
			start_presenting(false);
		if (ImGui::IsKeyChordPressed(ImGuiKey_F6))
		{
			if (_recording_manager->recording.empty())
				_recording_manager->show_recorder = true;
			else
				start_playback();
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Shift | ImGuiKey_F6))
			_recording_manager->show_recorder = !_recording_manager->show_recorder;
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_N))
			request(Pending::Choose);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
			ask_open();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
			save();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S))
			save_as();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Comma))
			_preferences_editor->open = !_preferences_editor->open;
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_E))
			_editing = !_editing;
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_P))
			toggle_presenter();
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_L))
			toggle_panel(Panel::Log);
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_I))
			toggle_panel(Panel::Channels);
		// a text field being edited has its own undo
		if (!text_editing())
		{
			if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z))
				undo();
			if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z))
				redo();
			if (_editing && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C))
				copy_selection(false);
			else if (!_editing && !ImGui::GetIO().WantCaptureKeyboard && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C) && selected_widget())
				copy_content(*selected_widget());
			if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_C))
				_copy_picture = true;
			if (_editing && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_X))
				copy_selection(true);
			if (_editing && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_V))
				paste();
			if (_editing)
			{
				if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_A))
					select_all();
				if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_D))
					duplicate_with_channels();
				if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D))
					duplicate_selection();
				if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_G))
					group_selection(true);
				if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_G))
					group_selection(false);
				if (!ImGui::GetIO().WantCaptureKeyboard && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
					edit_inline();
			}
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_H))
			_history_window->toggle();
	}

	std::vector<std::string> folders_in(const std::string& root)
	{
		std::vector<std::string> found;
		std::error_code error;
		const std::u8string root8(root.begin(), root.end());
		for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(root8), error))
			if (entry.is_directory(error) && std::filesystem::exists(entry.path() / "presentation.json", error))
			{
				const std::u8string folder = entry.path().generic_u8string();
				found.push_back(std::string(folder.begin(), folder.end()));
			}
		std::sort(found.begin(), found.end());
		return found;
	}

	std::vector<std::string> delivered_folders(const std::string& name)
	{
		const std::string exe = platform::executable_folder();
		for (const char* up : { "", "../", "../../", "../../../" })
		{
			const std::string root = platform::combine(exe, up + name);
			if (platform::exists(root))
				return folders_in(root);
		}
		return {};
	}

	static const std::vector<std::string>& example_folders()
	{
		// those delivered, then those of the installed modules
		static std::vector<std::string> found;
		static int read = -1;
		if (read != modules::installed())
		{
			read = modules::installed();
			found = delivered_folders("samples");
			for (const std::string& folder : modules::examples())
				found.push_back(folder);
		}
		return found;
	}

	// The examples by theme, one submenu each, from the "sample_type" of their presentation.json; without a known one, an
	// example goes under the last submenu
	void App::example_menu(const std::vector<std::string>& folders)
	{
		static const std::pair<const char*, const char*> themes[] = {
			{ "start", "EXAMPLES_START" }, { "control", "EXAMPLES_CONTROL" }, { "data", "EXAMPLES_DATA" },
			{ "audio", "EXAMPLES_AUDIO" }, { "scripts", "EXAMPLES_SCRIPTS" }, { "games", "EXAMPLES_GAMES" },
			{ "work", "EXAMPLES_WORK" }, { "culture", "EXAMPLES_CULTURE" }, { "gpu", "EXAMPLES_GPU" }, { "", "EXAMPLES_OTHER" } };
		static std::map<std::string, size_t> found;			// the theme of each folder, read once
		for (const std::string& folder : folders)
		{
			if (found.count(folder))
				continue;
			std::ifstream in(portable::utf8_path(platform::combine(folder, "presentation.json")), std::ios::binary);
			const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			json::Value root;
			const std::string type = json::parse(text, root) ? root.str("sample_type") : std::string();
			size_t theme = 0;
			while (theme + 1 < std::size(themes) && type != themes[theme].first)
				theme++;
			found[folder] = theme;
		}
		for (size_t i = 0; i < std::size(themes); i++)
		{
			if (std::none_of(folders.begin(), folders.end(), [&](const std::string& f) { return found[f] == i; }) || !ImGui::BeginMenu(TR(themes[i].second)))
				continue;
			for (const std::string& folder : folders)
				if (found[folder] == i && ImGui::MenuItem(folder.substr(folder.find_last_of('/') + 1).c_str()))
					request(Pending::Open, folder);
			ImGui::EndMenu();
		}
	}

	const std::vector<std::string>& template_folders()
	{
		static const std::vector<std::string> found = delivered_folders("templates");
		return found;
	}

	// Name shown for a template: the key TEMPLATE_<FOLDER>, else the folder itself
	std::string template_label(const std::string& folder)
	{
		const std::string name = folder.substr(folder.find_last_of('/') + 1);
		std::string key = "TEMPLATE_" + name;
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		const std::string label = i18n::tr(key);
		return label == key ? name : label;
	}

	void App::menu_bar()
	{
		if (!ImGui::BeginMainMenuBar())
			return;
		if (ImGui::BeginMenu(TR("MENU_FILE")))
		{
			if (ImGui::MenuItem(TR("MENU_NEW"), "Ctrl+N"))
				request(Pending::Choose);
			if (ImGui::MenuItem(TR("MENU_OPEN"), "Ctrl+O"))
				ask_open();
			if (ImGui::MenuItem(TR("MENU_OPEN_FOLDER")))
				ask_open_folder();
			if (ImGui::MenuItem(TR("MENU_IMPORT_OFFICE")))
				ask_import();
			if (ImGui::BeginMenu(TR("MENU_RECENT"), !_prefs.recent.empty()))
			{
				const std::vector<std::string> recent = _prefs.recent;	// opening reorders the list
				for (const std::string& folder : recent)
					if (ImGui::MenuItem(folder.c_str()))
						request(Pending::Open, folder);
				ImGui::EndMenu();
			}
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_SAVE"), "Ctrl+S"))
				save();
			if (ImGui::MenuItem(TR("MENU_SAVE_AS"), "Ctrl+Shift+S"))
				save_as();
			if (ImGui::MenuItem(TR("MENU_SAVE_FOLDER")))
				save_as_folder();
			if (ImGui::MenuItem(TR("MENU_INFORMATION"), nullptr, _show_information))
				_show_information = !_show_information;
			ImGui::Separator();
			if (ImGui::BeginMenu(TR("MENU_EXPORT_PDF"), !_export_manager->job))
			{
				if (ImGui::MenuItem(TR("MENU_EXPORT_STEPS")))
					export_pdf("", false);
				if (ImGui::MenuItem(TR("MENU_EXPORT_SLIDES")))
					export_pdf("", true);
				ImGui::EndMenu();
			}
			if (media::Encoder::available() && ImGui::MenuItem(TR("MENU_EXPORT_MOVIE"), nullptr, false, !_export_manager->job && !_presentation.slides.empty()))
				_export_manager->open_movie = true;
			if (ImGui::BeginMenu(TR("MENU_EXPORT_PNG"), !_export_manager->job))
			{
				if (ImGui::MenuItem(TR("MENU_EXPORT_STEPS_PNG")))
					export_png("", false);
				if (ImGui::MenuItem(TR("MENU_EXPORT_SLIDES_PNG")))
					export_png("", true);
				ImGui::EndMenu();
			}
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_QUIT")))
				glfwSetWindowShouldClose(_window.handle(), GLFW_TRUE);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(TR("MENU_EDIT"), !_app_slide))
		{
			const std::string undo_text = _history->undo_count() == 0 ? std::string(TR("MENU_UNDO")) : std::string(TR("MENU_UNDO")) + " : " + _history->undo_label();
			const std::string redo_text = _history->redo_count() == 0 ? std::string(TR("MENU_REDO")) : std::string(TR("MENU_REDO")) + " : " + _history->redo_label();
			if (ImGui::MenuItem((undo_text + "###undo").c_str(), "Ctrl+Z", false, _history->undo_count() != 0))
				undo();
			if (ImGui::MenuItem((redo_text + "###redo").c_str(), "Ctrl+Y", false, _history->redo_count() != 0))
				redo();
			if (ImGui::MenuItem(TR("MENU_PALETTE"), "Ctrl+K"))
				_palette->open();
			if (ImGui::MenuItem(TR("MENU_FIND"), "Ctrl+F", _find_window->show))
				_find_window->show = !_find_window->show;
			if (ImGui::MenuItem(TR("MENU_HISTORY"), "Ctrl+H", _history_window->show))
				_history_window->toggle();
			ImGui::Separator();
			const bool selection = _editing && _slide >= 0;
			if (ImGui::MenuItem(TR("MENU_CUT"), "Ctrl+X", false, selection))
				copy_selection(true);
			if (ImGui::MenuItem(TR("MENU_COPY"), "Ctrl+C", false, selection))
				copy_selection(false);
			copy_items();
			if (ImGui::MenuItem(TR("MENU_PASTE"), "Ctrl+V", false, _editing && clipboard_has_content()))
				paste();
			if (ImGui::MenuItem(TR("MENU_SELECT_ALL"), "Ctrl+A", false, selection))
				select_all();
			if (ImGui::MenuItem(TR("MENU_PLUGIN_EXPORT"), nullptr, false, _editing && !this->selection().empty()))
				open_plugin_export();
			if (ImGui::MenuItem(TR("MENU_UPDATE_THUMBNAILS"), nullptr, false, _editing))
			{
				const int count = update_thumbnails();
				_modified |= count > 0;
				status(i18n::fmt(TR("MSG_THUMBNAILS_UPDATED"), count));
			}
			if (ImGui::MenuItem(TR("MENU_PLUGIN_IMPORT"), nullptr, false, _editing))
				import_plugin();
			if (selection)
				arrange_items();
			const model::Widget* widget = selected_widget();
			if (ImGui::MenuItem(TR("MENU_MARKDOWN_EDITOR"), nullptr, false, _editing && widget && widget->type() == model::WidgetType::Text && this->selection().size() == 1))
				open_markdown_editor();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_CREATION_MODE"), "Ctrl+E", _editing))
				_editing = !_editing;
			if (ImGui::MenuItem(TR("MENU_PROPERTIES"), nullptr, _show_properties))
				_show_properties = !_show_properties;
			if (ImGui::MenuItem(TR("MENU_SCRIPTS"), nullptr, false, script_count() > 0))
				_script_manager->open_scripts_dialog = true;
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_PREFERENCES"), "Ctrl+,", _preferences_editor->open))
				_preferences_editor->open = !_preferences_editor->open;
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(TR("MENU_VIEW"), !_app_slide))
		{
			if (ImGui::MenuItem(TR("MENU_OVERVIEW"), TR("KEY_HOME")))
				overview(true);
			if (const std::vector<std::string> routes = route_names(); !routes.empty() && ImGui::BeginMenu(TR("MENU_ROUTE")))
			{
				if (ImGui::MenuItem(TR("ROUTE_ALL"), nullptr, _talk_route.empty()))
					_talk_route.clear();
				for (const std::string& name : routes)
					if (ImGui::MenuItem(name.c_str(), nullptr, _talk_route == name))
						_talk_route = name;
				ImGui::EndMenu();
			}
			if (ImGui::MenuItem(TR("MENU_PRESENT"), "F5"))
				start_presenting(true);
			if (ImGui::MenuItem(TR("MENU_PRESENT_HERE"), "Shift+F5", false, _slide >= 0))
				start_presenting(false);
			if (ImGui::MenuItem(TR("MENU_REHEARSE"), "Ctrl+F5"))
				start_rehearsal();
			if (ImGui::MenuItem(TR("MENU_REHEARSAL_TIMES"), nullptr, _rehearsal->show))
				_rehearsal->show = !_rehearsal->show;
			if (ImGui::MenuItem(TR("MENU_TIMELINE"), nullptr, _timeline->show))
				_timeline->show = !_timeline->show;
			ImGui::Separator();
			if (ImGui::MenuItem(TR("DLG_COMMENTS"), nullptr, _comments->show_list))
				_comments->show_list = !_comments->show_list;
			if (ImGui::MenuItem(TR("MENU_ADD_COMMENT"), "Ctrl+Alt+M", false, _editing && _slide >= 0))
				_comments->add(_slide);
			if (ImGui::MenuItem(TR("MENU_PRESENTER"), "Ctrl+P", _presenter.is_open()))
				toggle_presenter();
			if (!_link_manager->callers.empty() && ImGui::MenuItem((std::string(TR("MENU_COME_BACK")) + " : " + platform::file_name(_link_manager->callers.back().path) + "###come_back").c_str(), "Alt+Left"))
				come_back();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_RECORDER"), "Shift+F6", _recording_manager->show_recorder))
				_recording_manager->show_recorder = !_recording_manager->show_recorder;
			if (ImGui::MenuItem(TR("MENU_PLAY"), "F6", false, !_recording_manager->recording.empty()))
				start_playback();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MEDIA_LIBRARY"), nullptr, _show_media_library))
			{
				if (_show_media_library) _show_media_library = false;
				else open_media_library(_media_library_images);
			}
			if (ImGui::MenuItem(TR("PANEL_PROPERTIES"), "F4", _editing && _show_widget))
				toggle_properties();
			if (ImGui::BeginMenu((std::string(TR("MENU_CHANNEL_WIRES")) + " (Ctrl+W)").c_str()))
			{
				for (int i = 0; i < 3; i++)
				{
					const auto mode = (model::WireMode)i;
					if (ImGui::MenuItem(Wires::mode_label(mode), nullptr, _wires->mode() == mode))
						_wires->set_mode(mode);
				}
				ImGui::EndMenu();
			}
			if (ImGui::MenuItem(TR("MENU_TOOLBAR"), nullptr, _prefs.show_toolbar))
			{
				_prefs.show_toolbar = !_prefs.show_toolbar;
				save_preferences();
			}
			if (ImGui::MenuItem(TR("MENU_LOG"), "Ctrl+L", _show_log))
				toggle_panel(Panel::Log);
			if (ImGui::MenuItem(TR("MENU_CHANNELS"), "Ctrl+I", _show_channels))
				toggle_panel(Panel::Channels);
			ImGui::MenuItem(TR("MENU_PROFILE"), nullptr, &_show_profile);
			ImGui::MenuItem(TR("MENU_CONNECTIONS"), nullptr, &_show_connections);
			if (ImGui::BeginMenu(TR("MENU_THEME")))
			{
				static const char* keys[] = { "THEME_DARK", "THEME_MEDIUM", "THEME_LIGHT" };
				for (int t = 0; t < 3; t++)
					if (ImGui::MenuItem(TR(keys[t]), nullptr, _prefs.theme == t))
					{
						set_theme(t);
						save_preferences();
					}
				ImGui::EndMenu();
			}
			ImGui::EndMenu();
		}
		apps_menu();
		if (ImGui::BeginMenu(TR("MENU_HELP")))
		{
			const std::vector<std::string>& examples = example_folders();
			if (ImGui::BeginMenu(TR("MENU_EXAMPLES"), !examples.empty()))
			{
				example_menu(examples);
				ImGui::EndMenu();
			}
			if (ImGui::MenuItem(TR("MENU_MODULES")))
				_modules->open();
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_DOCUMENTATION")))
				platform::open_with_system("https://github.com/rebisway/evisto/tree/main/docs");
			if (ImGui::MenuItem(TR("MENU_WEBSITE")))
				platform::open_with_system("https://evisto.rebisway.com");
			ImGui::Separator();
			if (ImGui::MenuItem(TR("MENU_ABOUT")))
				_open_about = true;
			ImGui::EndMenu();
		}
		script_light();
		ImGui::EndMainMenuBar();
	}

	// Red, orange or green: the mode of the scripts, which a click changes
	void App::script_light()
	{
		static const char* modes[] = { "SCRIPT_MODE_NONE", "SCRIPT_MODE_ASK", "SCRIPT_MODE_ALL" };
		static const ImU32 colors[] = { IM_COL32(224, 80, 70, 255), IM_COL32(240, 160, 40, 255), IM_COL32(80, 190, 100, 255) };
		const float size = ImGui::GetFrameHeight();
		ImGui::SetCursorPosX(ImGui::GetWindowWidth() - size - ImGui::GetStyle().ItemSpacing.x);
		const ImVec2 at = ImGui::GetCursorScreenPos();
		if (ImGui::InvisibleButton("##script_mode", ImVec2(size, size)))
			ImGui::OpenPopup("##script_modes");
		ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(at.x + size * 0.5f, at.y + size * 0.5f), size * 0.28f, colors[_prefs.script_mode]);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR(modes[_prefs.script_mode]));
		if (ImGui::BeginPopup("##script_modes"))
		{
			for (int m = 0; m < 3; m++)
				if (ImGui::MenuItem(TR(modes[m]), nullptr, _prefs.script_mode == m))
					_prefs.script_mode = m, save_preferences();
			ImGui::EndPopup();
		}
	}

	// The wheel of slides, under every window
	void App::canvas()
	{
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImDrawList* dl = ImGui::GetBackgroundDrawList();
		dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), to_imgui(_prefs.background));

		// below the menu bar, right of the panel of the creation mode
		const float panel = _editing ? std::min(_panel_width, vp->WorkSize.x * 0.5f) : 0.0f;
		const float height = vp->WorkSize.y - log_dock_height();
		const ImVec2 previous_size = _camera.viewport_size();
		const float dock = widget_dock_width();
		float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
		if (_export_manager->movie)
			movie_margins(left, top, right, bottom);
		_camera_controller->set_viewport(vp->WorkPos, vp->WorkSize.x, height, panel, dock, left, top, right, bottom);
		_layout = view::Layout::compute(_presentation);
		if (_camera_controller->fit_pending)
		{
			overview(false);
			_camera_controller->fit_pending = false;
			if (_link_manager->arrive_slide >= 0 && _presenting && _link_manager->following_talk)
			{
				// the opening first, then the flight to the slide asked
				_link_manager->then_slide = _link_manager->arrive_slide, _link_manager->then_widget = _link_manager->arrive_widget;
				_link_manager->arrive_slide = -1;
				begin_opening();
				if (_player->opening().kind == model::Opening::None)
					fly_then();
			}
			else if (_link_manager->arrive_slide >= 0)
			{
				const int count = (int)_presentation.slides[_link_manager->arrive_slide].widgets.size();
				_slide = _link_manager->arrive_slide, _widget = _link_manager->arrive_widget < count ? _link_manager->arrive_widget : -1, _whole = false;
				_overview_shown = false;
				_camera.set(framing(_slide, _widget));
				_link_manager->arrive_slide = -1;
			}
			else if (_presenting && _link_manager->following_talk)
				begin_opening();
			_link_manager->following_talk = false;
		}
		_renderer->bare = _app_slide != 0;
		if (_app_slide)
		{
			app_view();
			solid_input();
		}
		else
		{
			refit(previous_size);
			opening_layout();
			canvas_input();
			opening_view();
			record_view();
		}
		route_connectors();
		_camera.update(ImGui::GetTime());

		dl->PushClipRect(vp->WorkPos, ImVec2(vp->WorkPos.x + vp->WorkSize.x, vp->WorkPos.y + height));
		_renderer->draw_background(dl, _presentation, _textures, _camera.viewport_pos(),
			ImVec2(_camera.viewport_pos().x + _camera.viewport_size().x, _camera.viewport_pos().y + _camera.viewport_size().y));
		_renderer->set_light(_prefs.light());
		_renderer->set_focus(_app_slide ? -1 : _slide, _app_slide ? -1 : _widget, !_editing && !_overview_shown && !_whole && !full_widget());
		// Run the visible producers before drawing the channel consumers of this frame.
		script_windows();
		audio_frame();
		if (_app_slide)
		{
			// a widget which fills the tab has nothing to draw under it
			if (app_filling_widget() < 0)
				_renderer->draw(dl, _camera, _layout, _presentation, _textures, _prefs.background, false);
		}
		else
		{
			if (!draw_transition(dl))
			{
				_renderer->draw(dl, _camera, _layout, _presentation, _textures, _prefs.background);
				_annotations->draw(dl, _camera);							// a transition draws them in each of its views
			}
			if (_editing || _canvas->grabbing())
				_canvas->draw(dl);
			else
				_wires->draw(dl, false);
			_comments->draw(dl, _editing && !_presenting);
		}
		dl->PopClipRect();
		app_restore_frames();
		if (_full_widget >= 0)
			draw_full_mask();
		pyscript::draw_toast();
	}

	void App::route_connectors()
	{
		for (model::Slide& slide : _presentation.slides)
			view::route_connectors(slide);
	}

	ImVec2 App::view_center() const { return _camera_controller->view_center(); }

	ImVec2 App::zoom_point() const { return _camera_controller->zoom_point(_script_manager->script_hover, _pointer_hidden); }

	void App::hide_pointer()
	{
		const ImGuiIO& io = ImGui::GetIO();
		const double now = ImGui::GetTime();
		// a dialog or a field of a script needs the pointer
		const bool used = io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f || io.MouseWheel != 0.0f || ImGui::IsAnyMouseDown()
			|| ImGui::IsAnyItemActive() || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
		if (!_presenting || used)
			_pointer_time = now;
		_pointer_hidden = _presenting && !(_recording_manager->playback.playing && _recording_manager->playback.paused) && _prefs.pointer_delay > 0.0 && now - _pointer_time > _prefs.pointer_delay;
		if (_pointer_hidden)
			ImGui::SetMouseCursor(ImGuiMouseCursor_None);
	}

	struct App::Solid
	{
		gpu::SolidCamera camera;
		gpu::SolidView view;						// its settings
		CameraState* state;
		float height;								// slide units
	};

	std::optional<App::Solid> App::clicked_solid() const
	{
		if (_editing || _solid_slide < 0 || _solid_slide >= (int)_presentation.slides.size())
			return {};
		const auto& widgets = _presentation.slides[_solid_slide].widgets;
		if (_solid_widget < 0 || _solid_widget >= (int)widgets.size())
			return {};
		const model::Widget& widget = *widgets[_solid_widget];
		if (widget.type() == model::WidgetType::Physics)
		{
			const auto& p = static_cast<const model::PhysicsWidget&>(widget);
			return Solid{ (gpu::SolidCamera)p.camera, view::physics_camera(p), &p.view_state, (float)p.frame.h };
		}
		if (widget.type() != model::WidgetType::Generative)
			return {};
		const auto& g = static_cast<const model::GenerativeWidget&>(widget);
		if (g.kind != model::GenerativeWidget::Kind::Solid)
			return {};
		gpu::SolidView seen;
		seen.turn = (float)g.a, seen.tilt = (float)g.b, seen.distance = (float)g.distance;
		return Solid{ (gpu::SolidCamera)g.camera, seen, &g.view_state, (float)g.frame.h };
	}

	// The mouse and the keys drive the camera of the clicked solid; true while the mouse is on it
	bool App::solid_input()
	{
		std::optional<Solid> solid = clicked_solid();
		if (!solid)
			return false;
		int slide, widget;
		const bool over = widget_under(ImGui::GetIO().MousePos, &slide, &widget) && slide == _solid_slide && widget == _solid_widget;
		const bool held = _camera_controller->pressed || (over && ImGui::IsMouseDown(ImGuiMouseButton_Right));
		CameraState state = *solid->state;
		gpu::place_camera(solid->camera, state, solid->view);
		gpu::drive_camera(solid->camera, *solid->state, solid->view, solid->height * _camera.scale(), held, over);
		return over;
	}

	// Over a widget with controls, the wheel zooms the view unless something there takes it; Ctrl always zooms
	bool App::wheel_zooms() const
	{
		const ImGuiIO& io = ImGui::GetIO();
		ImGuiWindow* hovered = ImGui::GetCurrentContext()->HoveredWindow;
		const bool widget = hovered && std::any_of(_live_controls.begin(), _live_controls.end(),
			[&](const auto& c) { return c.window == hovered->RootWindow; });
		if (!widget)
			return !io.WantCaptureMouse || _script_manager->script_hover;
		if (io.KeyCtrl)
			return true;								// ImGui does not scroll with Ctrl
		if (ImGui::GetKeyOwner(ImGuiKey_MouseWheelY) != ImGuiKeyOwner_NoOwner)
			return false;								// a plot or a solid of a script
		// a list which scrolls keeps the wheel, also at its end; Shift scrolls sideways
		for (ImGuiWindow* w = hovered; w; w = w == w->RootWindow ? nullptr : w->ParentWindow)
			if ((io.KeyShift ? w->ScrollMax.x : w->ScrollMax.y) > 0.0f && !(w->Flags & ImGuiWindowFlags_NoScrollWithMouse))
				return false;
		return true;
	}

	// Mouse and keys on the wheel, when no window of the interface takes them
	void App::canvas_input()
	{
		if (pyscript::mouse_captured())
		{
			_camera_controller->pressed = _camera_controller->panning = false;
			return;
		}
		const ImGuiIO& io = ImGui::GetIO();
		const bool inking = _annotations->input();
		if (_recording_manager->playback.playing)
		{
			// the view follows the recording; a click beside the controls takes it up again after a pause
			if (_recording_manager->playback.paused && !inking && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.WantCaptureMouse)
				_recording_manager->playback.order = PlayOrder::Toggle;
			_camera_controller->pressed = _camera_controller->panning = false;
			return;
		}
		const bool grabbing = _canvas->input();
		const bool over_solid = solid_input();			// its wheel and right button are not those of the view
		if (io.MouseWheel != 0.0f && !over_solid && !pyscript::key_claimed(ImGuiKey_MouseWheelY) && wheel_zooms())
			_camera_controller->zoom(io.MousePos, std::pow((float)_prefs.zoom_step, io.MouseWheel * zoom_boost()));
		if (!io.WantCaptureMouse || _script_manager->script_hover)
		{
			if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !grabbing && !inking)
			{
				_camera_controller->pressed = true, _camera_controller->dragged = false;
				// a click on a 3D solid gives it the mouse and the keys of its camera
				_solid_slide = _solid_widget = -1;
				int slide, widget;
				if (!_editing && widget_under(io.MousePos, &slide, &widget))
					_solid_slide = slide, _solid_widget = widget;
			}
			if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !grabbing && !over_solid)
				_camera_controller->panning = true;
		}
		// the right button moves the view
		if (_camera_controller->panning)
		{
			// the delta of the frame of the press belongs to the move before it
			if (!ImGui::IsMouseClicked(ImGuiMouseButton_Right) && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f))
				_camera.pan(io.MouseDelta);
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
			if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
			{
				_camera_controller->panning = false;
				// a right click without a move: the menu of what is under the mouse
				const float still = io.MouseDragThreshold;
				if (_editing && _canvas->tool() == Tool::None && io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < still * still)
					context_click(io.MousePos);
			}
		}
		if (_camera_controller->pressed)
		{
			if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			{
				_camera_controller->dragged = true;
			}
			if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
			{
				if (!_camera_controller->dragged)
					click(io.MousePos);
				_camera_controller->pressed = _camera_controller->dragged = false;
			}
		}
		// Text fields handle their own navigation keys, including the prose and Python editors.
		if (io.WantCaptureKeyboard || text_editing())
			return;
		if (io.KeyAlt && !io.KeyCtrl)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false))
				come_back();
			if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_PageDown))
				step(1, true);
		}
		else if (!io.KeyCtrl)
		{
			// not the keys a script of the slide uses
			auto pressed = [solid = clicked_solid()](ImGuiKey key, bool repeat = true) { return !pyscript::key_claimed(key) && !(solid && gpu::camera_key(solid->camera, key)) && ImGui::IsKeyPressed(key, repeat); };
			float factor = 1.0f;
			if (pressed(ImGuiKey_Equal) || pressed(ImGuiKey_KeypadAdd))
				factor = std::pow((float)_prefs.zoom_step, zoom_boost());
			if (pressed(ImGuiKey_Minus) || pressed(ImGuiKey_KeypadSubtract))
				factor = 1.0f / std::pow((float)_prefs.zoom_step, zoom_boost());
			if (factor != 1.0f)
				_camera_controller->zoom(zoom_point(), factor);
			if (pressed(ImGuiKey_Home, false) || pressed(ImGuiKey_C, false))
				overview(true);
			if (pressed(ImGuiKey_UpArrow, false))
				change_level(1);
			if (pressed(ImGuiKey_DownArrow, false))
				change_level(-1);
			// remote controls send Page Down / Page Up
			if (pressed(ImGuiKey_RightArrow) || pressed(ImGuiKey_PageDown))
				step(1);
			// In creation mode, frame the selected slide even when a widget is selected.
			if (pressed(ImGuiKey_Space, !_editing))
			{
				if (_editing && _slide >= 0)
					go_to(_slide, -1);
				else
					jump_slide(1);
			}
			// the link of the current step, or the one of its slide
			if (!_editing && !_overview_shown && (pressed(ImGuiKey_Enter, false) || pressed(ImGuiKey_KeypadEnter, false)) && !activate(_slide, _widget))
				activate(_slide, -1);
			if (pressed(ImGuiKey_LeftArrow) || pressed(ImGuiKey_PageUp))
				step(-1);
		}
		if (io.KeyCtrl && !io.KeyAlt && !io.KeyShift && !pyscript::key_claimed(ImGuiKey_Space) && ImGui::IsKeyPressed(ImGuiKey_Space))
			jump_slide(-1);
	}

	void App::click(const ImVec2& screen)
	{
		if (view_click(screen))
			return;
		const ImVec2 world = _camera.to_world(screen);
		const int slide = _layout.slide_at(world);
		// in creation mode a click only selects, the view stays in place; a double click frames
		const bool select_only = _editing && ImGui::GetIO().MouseClickedLastCount[ImGuiMouseButton_Left] < 2;
		if (slide < 0)
		{
			if (select_only && _canvas->select_join(screen))
				return;
			// outside the slides: no more focus, back to the whole view
			select(-1, {});
			if (!select_only)
				overview(true);
			return;
		}
		// Alt+click (AltGr too) on a linked widget follows its link instead of framing it
		int link_slide, link_widget;
		if (ImGui::GetIO().KeyAlt && widget_under(screen, &link_slide, &link_widget) && activate(link_slide, link_widget))
			return;
		if (ImGui::GetIO().KeyAlt && activate(slide, -1))
			return;
		// during the talk a plain click is enough to go to another presentation: a button, an image, or the slide once it is framed
		if (!_editing && widget_under(screen, &link_slide, &link_widget))
		{
			const model::Widget& w = *_presentation.slides[link_slide].widgets[link_widget];
			if ((w.link == model::LinkKind::Presentation || w.link == model::LinkKind::Action || (w.link == model::LinkKind::File && w.target.size() > 3 && (w.target.compare(w.target.size() - 3, 3, ".md") == 0 || w.target.compare(w.target.size() - 3, 3, ".MD") == 0))) && activate(link_slide, link_widget))
				return;
		}
		else if (!_editing && slide == _slide && _widget < 0 && !_overview_shown && activate(slide, -1))
			return;
		const bool large = _layout.diameter * slide_camera(slide).scale() >= (float)_prefs.slide_click_threshold;
		int widget = large ? _layout.widget_at(_presentation, slide, world) : -1;
		if (widget >= 0 && !_editing && !_presentation.slides[slide].widgets[widget]->focusable)
			widget = -1;										// a title or a decoration frames its slide
		if (widget >= 0 && camera_click(slide, widget))
			return;
		// a click on the media widget already in focus plays or pauses it
		if (!_editing && widget >= 0 && slide == _slide && widget == _widget && media_toggle(*_presentation.slides[slide].widgets[widget]))
		{
			if (_recording_manager->recording_now)
			{
				model::RecordedEvent e;
				e.kind = model::RecordedEvent::Media;
				e.a = slide, e.b = widget;
				add_event(e);
			}
			return;
		}
		const ImGuiIO& io = ImGui::GetIO();
		if (select_only && (io.KeyCtrl || io.KeyShift))
		{
			if (widget >= 0)
				toggle_selected(slide, widget);
		}
		else if (select_only)
			select(slide, widget >= 0 ? std::vector<int>{ widget } : std::vector<int>());
		else if (_editing && widget >= 0 && (select(slide, { widget }), edit_inline()))
			return;
		else
			go_to(slide, widget);
	}

	bool App::draw_transition(ImDrawList* dl)
	{
		using model::Transition;
		if (_player->transition().kind == Transition::Fly)
			return false;
		const double now = ImGui::GetTime();
		if (_player->transition().start < 0.0)
			_player->transition().start = now;
		const float t = (float)std::clamp((now - _player->transition().start) / std::max(_player->transition().duration, 1e-3), 0.0, 1.0);
		if (t >= 1.0f)
		{
			_player->transition().kind = Transition::Fly;
			_player->transition().picture.reset();
			return false;
		}
		// `e` may overshoot; `c` does not, for what cannot (a page beyond the screen, an opacity)
		const Curve& curve = _presentation.transition_curve;
		const float e = curve.set ? curve.at(t) : t * t * (3.0f - 2.0f * t), c = std::clamp(e, 0.0f, 1.0f);
		view::Camera old = _camera;
		old.set(_player->transition().from);
		const ImVec2 vp = _camera.viewport_pos(), vs = _camera.viewport_size();

		// one view, on its own background, shifted by dx pixels, faded to `alpha`
		auto layer = [&](view::Camera cam, float dx, float alpha, bool highlight) {
			cam.set_viewport(ImVec2(vp.x + dx, vp.y), vs);
			const int vtx0 = dl->VtxBuffer.Size;
			dl->AddRectFilled(ImVec2(vp.x + dx, vp.y), ImVec2(vp.x + dx + vs.x, vp.y + vs.y), to_imgui(_prefs.background));
			_renderer->draw_background(dl, _presentation, _textures, ImVec2(vp.x + dx, vp.y), ImVec2(vp.x + dx + vs.x, vp.y + vs.y));
			_renderer->draw(dl, cam, _layout, _presentation, _textures, _prefs.background, highlight);
			_annotations->draw(dl, cam);							// the strokes belong to the world: each view shows them its own way
			if (alpha < 1.0f)
				for (int i = vtx0; i < dl->VtxBuffer.Size; i++)
				{
					ImU32& c = dl->VtxBuffer[i].col;
					c = (c & ~IM_COL32_A_MASK) | ((ImU32)((c >> IM_COL32_A_SHIFT & 0xFF) * alpha) << IM_COL32_A_SHIFT);
				}
		};
		// the shadow the page on top casts at its right edge
		auto page_edge = [&](float dx) {
			const float x = vp.x + dx + vs.x, w = std::max(vs.x * 0.03f, 12.0f);
			dl->AddRectFilledMultiColor(ImVec2(x, vp.y), ImVec2(x + w, vp.y + vs.y), IM_COL32(0, 0, 0, 110), IM_COL32(0, 0, 0, 0),
				IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 110));
		};
		// a whole view as one picture, to be bent or faded as such; false when the card cannot draw off screen
		auto picture = [&](view::Camera cam, bool highlight) {
			const int width = std::max((int)std::lround(vs.x), 1), height = std::max((int)std::lround(vs.y), 1);
			if (!_player->transition().picture || width != _player->transition().width || height != _player->transition().height)
			{
				_player->transition().picture = imgui_app::render::create_target(width, height);
				_player->transition().width = width, _player->transition().height = height;
			}
			if (!_player->transition().picture || !_player->transition().picture->valid())
				return false;
			cam.set_viewport(ImVec2(0.0f, 0.0f), vs);
			draw_offscreen(*_player->transition().picture, width, height, [&](ImDrawList* list) {
				list->AddRectFilled(ImVec2(0.0f, 0.0f), vs, to_imgui(_prefs.background));
				_renderer->draw_background(list, _presentation, _textures, ImVec2(0.0f, 0.0f), vs);
				_renderer->draw(list, cam, _layout, _presentation, _textures, _prefs.background, highlight);
				_annotations->draw(list, cam);
			});
			return true;
		};
		auto zoomed = [](view::Camera cam, float factor) {
			view::View v = cam.view();
			v.scale *= factor;
			cam.set(v);
			return cam;
		};
		if (_player->transition().kind == Transition::Flip && picture(e < 0.5f ? old : _camera, e >= 0.5f))
		{
			// the old view turns around the vertical axis until it is seen edge on, then the new one is on the other side
			const float angle = pi * (e < 0.5f ? e : e - 1.0f) * (_player->transition().forward ? 1.0f : -1.0f);
			const float cs = std::cos(angle), sn = std::sin(angle), edge = std::fabs(sn);
			const ImVec2 mid(vp.x + vs.x * 0.5f, vp.y + vs.y * 0.5f);
			const float eye = vs.x * 1.6f, size = 1.0f - 0.22f * edge;	// further away while it turns: its near side stays on screen
			const ImVec4 bg = ImGui::ColorConvertU32ToFloat4(to_imgui(_prefs.background));
			dl->AddRectFilled(vp, ImVec2(vp.x + vs.x, vp.y + vs.y), ImGui::ColorConvertFloat4ToU32(ImVec4(bg.x * 0.4f, bg.y * 0.4f, bg.z * 0.4f, 1.0f)));
			const int shade = (int)(255.0f * (1.0f - 0.5f * edge));
			const ImU32 tint = IM_COL32(shade, shade, shade, 255);
			const ImVec2 uv0 = _player->transition().picture->uv0(), uv1 = _player->transition().picture->uv1();
			// in narrow columns, each with its own size: a texture is stretched evenly, without perspective
			static constexpr int columns = 96;
			ImVec2 top, bottom;
			for (int i = 0; i <= columns; i++)
			{
				const float u = (float)i / columns, x = (u - 0.5f) * vs.x * size;
				const float near_by = eye / (eye + x * sn), h = vs.y * 0.5f * size * near_by;
				const ImVec2 p(mid.x + x * cs * near_by, mid.y - h), q(p.x, mid.y + h);
				if (i > 0)
				{
					const float ua = uv0.x + (uv1.x - uv0.x) * (i - 1) / columns, ub = uv0.x + (uv1.x - uv0.x) * u;
					dl->AddImageQuad(_player->transition().picture->texture(), top, p, q, bottom, ImVec2(ua, uv0.y), ImVec2(ub, uv0.y), ImVec2(ub, uv1.y), ImVec2(ua, uv1.y), tint);
				}
				top = p, bottom = q;
			}
		}
		else if (_player->transition().kind == Transition::Zoom)
		{
			// forward, the old view grows and fades while the new one comes from behind it; back, the same the other way
			static constexpr float far_scale = 0.6f, near_scale = 4.0f;
			const bool fwd = _player->transition().forward;
			const view::Camera behind = zoomed(fwd ? _camera : old, std::pow(far_scale, fwd ? 1.0f - e : e));
			const view::Camera front = zoomed(fwd ? old : _camera, std::pow(near_scale, fwd ? e : 1.0f - e));
			const float gone = std::clamp((fwd ? c : 1.0f - c) / 0.7f, 0.0f, 1.0f);
			const float alpha = 1.0f - gone * gone * (3.0f - 2.0f * gone);
			layer(behind, 0.0f, 1.0f, fwd);
			if (alpha > 0.0f && picture(front, !fwd))
				dl->AddImage(_player->transition().picture->texture(), vp, ImVec2(vp.x + vs.x, vp.y + vs.y), _player->transition().picture->uv0(), _player->transition().picture->uv1(),
					IM_COL32(255, 255, 255, (int)(alpha * 255.0f + 0.5f)));
			else if (alpha > 0.0f)
				layer(front, 0.0f, alpha, !fwd);
		}
		else if (_player->transition().kind != Transition::Page)
		{
			layer(old, 0.0f, 1.0f, false);
			layer(_camera, 0.0f, c, true);
		}
		else if (_player->transition().forward)
		{
			// the old page goes away to the left and uncovers the new one
			layer(_camera, 0.0f, 1.0f, true);
			layer(old, -c * vs.x, 1.0f, false);
			page_edge(-c * vs.x);
		}
		else
		{
			// going back: the previous page comes back from the left over the current one
			layer(old, 0.0f, 1.0f, false);
			layer(_camera, -(1.0f - c) * vs.x, 1.0f, true);
			page_edge(-(1.0f - c) * vs.x);
		}
		return true;
	}

	view::Camera App::slide_camera(int slide) const { return _camera_controller->slide_camera(slide); }

	view::View App::framing(int slide, int widget) const
	{
		if (full_widget() && slide == _slide && _full_widget < (int)_presentation.slides[slide].widgets.size())
			return _camera_controller->full_framing(_presentation, slide, _full_widget);
		// a widget which falls would leave the view: the whole slide until it rests, see step_slide_bodies()
		if (!_editing && widget >= 0 && widget < (int)_presentation.slides[slide].widgets.size())
			if (const model::Widget& w = *_presentation.slides[slide].widgets[widget]; w.body == model::Body::Free && w.can_be_body() && !(w.moved && w.moved->resting))
				widget = -1;
		return _camera_controller->framing(_presentation, slide, widget, (float)_prefs.frame_margin, _editing);
	}

	void App::toggle_full_widget()
	{
		if (full_widget())
		{
			_full_widget = -1;
			if (_full_from_slide)
				return go_to(_slide, -1);
		}
		else
		{
			// no slide is current in the overview of a talk just opened or started: the first one shown
			const auto& slides = _presentation.slides;
			int slide = _slide;
			if (slide < 0)
				slide = (int)(std::find_if(slides.begin(), slides.end(), [](const auto& s) { return !s.hidden; }) - slides.begin());
			if (slide >= (int)slides.size())
				return;
			// the current widget, else the largest one shown
			const auto& widgets = slides[slide].widgets;
			int target = _widget < (int)widgets.size() ? _widget : -1;
			const bool from_slide = target < 0;
			float area = 0.0f;
			for (int i = 0; from_slide && i < (int)widgets.size(); i++)
				if (!widgets[i]->hidden && widgets[i]->frame.w * widgets[i]->frame.h > area)
					area = widgets[i]->frame.w * widgets[i]->frame.h, target = i;
			if (target < 0)
				return;
			_full_from_slide = from_slide;
			_full_slide = _slide = slide, _widget = _full_widget = target;
			_overview_shown = false;			// from the whole talk as well
		}
		_step_view = framing(_slide, _whole ? -1 : _widget);
		_camera.move_to(_step_view, _prefs.animation_duration, talk_curve());
	}

	void App::draw_full_mask()
	{
		if (!full_widget() || _widget >= (int)_presentation.slides[_slide].widgets.size())
		{
			_full_widget = -1;						// left by another step or selection
			return;
		}
		if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) && !pyscript::message_box_open())
			return;
		const model::Rect& r = _presentation.slides[_slide].widgets[_widget]->frame;
		const ImVec2 pos = _camera.viewport_pos(), size = _camera.viewport_size(), end(pos.x + size.x, pos.y + size.y);
		const ImVec2 center(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f);
		const float w = r.w * _camera.scale() * 0.5f, h = r.h * _camera.scale() * 0.5f;
		const float left = std::max(pos.x, center.x - w), right = std::min(end.x, center.x + w);
		const float top = std::max(pos.y, center.y - h), bottom = std::min(end.y, center.y + h);
		// above the windows of the scripts of the other widgets
		ImDrawList* dl = ImGui::GetForegroundDrawList();
		dl->AddRectFilled(pos, ImVec2(end.x, top), IM_COL32_BLACK);
		dl->AddRectFilled(ImVec2(pos.x, bottom), end, IM_COL32_BLACK);
		dl->AddRectFilled(ImVec2(pos.x, top), ImVec2(left, bottom), IM_COL32_BLACK);
		dl->AddRectFilled(ImVec2(right, top), ImVec2(end.x, bottom), IM_COL32_BLACK);
	}

	void App::go_to(int slide, int widget, int dir, bool whole)
	{
		if (slide < 0 || slide >= (int)_presentation.slides.size() || (_recording_manager->playback.playing && !_recording_manager->playback.call))
			return;
		rest_layout();
		record_step(slide, widget, whole);
		_overview_shown = false;
		const auto& widgets = _presentation.slides[slide].widgets;
		if (widget >= (int)widgets.size())
			widget = -1;
		const model::Transition kind = PresentationPlayer::transition_for(_presentation, slide, widget);
		const bool forward = dir ? dir > 0 : slide > _slide || (slide == _slide && _presentation.slides[slide].step_rank(widget) > _presentation.slides[slide].step_rank(_widget));
		// a step that keeps the slide in view turns no page
		const bool same = slide == _slide && (widget == _widget || whole);
		_whole = whole && widget >= 0;
		if (slide != _full_slide || widget != _full_widget)
			_full_widget = -1;
		_slide = slide;
		_widget = widget;
		_editor->slide_list_reveal = _editor->widget_list_reveal = true;
		_editor->clear_secondary();
		const view::View target = _step_view = framing(slide, _whole ? -1 : widget);
		if (kind == model::Transition::Fly || _editing || same)
		{
			_camera.move_to(target, _prefs.animation_duration, talk_curve());
			return;
		}
		_player->transition().kind = kind;
		_player->transition().from = _camera.view();
		_player->transition().start = -1.0;
		_player->transition().duration = _presentation.transition_duration;
		_player->transition().forward = forward;
		_camera.set(target);
	}

	std::vector<std::string> App::route_names() const
	{
		std::vector<std::string> all;
		for (const model::Slide& slide : _presentation.slides)
			for (std::string& name : slide.route_names())
				if (std::find(all.begin(), all.end(), name) == all.end())
					all.push_back(std::move(name));
		return all;
	}

	bool App::neighbour(int dir, int& slide, int& widget) const
	{
		return _player->neighbour(_presentation, _slide, _widget, dir, slide, widget);
	}

	void App::step(int dir, bool whole)
	{
		if (_recording_manager->playback.playing)
		{
			_recording_manager->playback.order = dir > 0 ? PlayOrder::Next : PlayOrder::Previous;	// the presenter screen
			return;
		}
		int slide, widget;
		if (neighbour(dir, slide, widget))
			go_to(slide, widget, dir, whole || _presentation.slides[slide].still || (dir < 0 && _whole && slide == _slide));	// going back undoes such steps the same way
		else if (!chain_on(dir) && dir > 0 && !_editing)
			come_back();										// the end of a presentation opened from another one
	}

	void App::jump_slide(int dir)
	{
		if (_recording_manager->playback.playing)
			return step(dir);
		bool at_end;
		const int slide = _player->next_slide(_presentation, _slide, dir, at_end);
		if (slide >= 0)
			go_to(slide, -1, dir);
		else if (at_end && !chain_on(dir) && dir > 0 && !_editing)
			come_back();
	}

	void App::change_level(int dir)
	{
		const int count = (int)_presentation.slides.size();
		if (count == 0)
			return;
		const bool on_slide = _slide >= 0 && _slide < count;
		if (dir < 0)
		{
			if (_overview_shown || !on_slide || _widget < 0)
				return overview(true);
			_level_slide = _slide, _level_widget = _widget;		// to come back to it
			return go_to(_slide, -1);
		}
		if (_overview_shown || !on_slide)
		{
			if (on_slide && _widget >= 0)
				_level_slide = _slide, _level_widget = _widget;
			if (on_slide)
				return go_to(_slide, -1);
			return step(1);									// the first slide of the talk
		}
		if (_widget >= 0)
			return go_to(_slide, _widget);						// framed again after a move of the view
		const auto& widgets = _presentation.slides[_slide].widgets;
		auto is_step = [&](int i) { return i >= 0 && i < (int)widgets.size() && widgets[i]->focusable && !widgets[i]->hidden; };
		int widget = _level_slide == _slide && is_step(_level_widget) ? _level_widget : -1;
		if (widget < 0)
			for (int i : _presentation.slides[_slide].step_order())
				if (is_step(i))
				{
					widget = i;
					break;
				}
		go_to(_slide, widget);
	}

	void App::set_theme(int theme)
	{
		PreferencesEditor::set_theme(_prefs, theme);
		apply_theme();
	}

	bool App::import_look(const std::string& folder)
	{
		model::Presentation from;
		std::string error;
		if (!from.load(folder, error))
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_OPEN_FAILED"), folder.c_str()), true);
			return false;
		}
		// the theme first: it recolours the content, whose styles are then replaced
		model::apply_theme(_presentation, model::theme_named(from.theme));
		_presentation.slide_color = from.slide_color;
		_presentation.slide_border_color = from.slide_border_color;
		_presentation.ring_color = from.ring_color;
		_presentation.title_color = from.title_color;
		_presentation.highlight = from.highlight;
		// a style of the same name is replaced, the others are added
		for (model::TextStyle s : from.styles)
		{
			// a font of its own comes along; a presentation never saved has no place for it
			if (s.font.starts_with(model::Presentation::assets_folder))
			{
				std::string copied;
				if (!_presentation.folder().empty())
					copied = _presentation.import_asset(from.path_of(s.font), error);
				if (copied.empty() && !error.empty())
					Logger::warning(error);
				s.font = copied;
			}
			if (model::TextStyle* own = _presentation.style(s.name))
				*own = s;
			else
				_presentation.styles.push_back(s);
		}
		for (const model::WidgetStyle& s : from.widget_styles)
		{
			std::erase_if(_presentation.widget_styles, [&](const model::WidgetStyle& own) { return own.name == s.name; });
			_presentation.widget_styles.push_back(s);
		}
		_presentation.apply_styles();
		touch();
		status(i18n::fmt(TR("MSG_LOOK_IMPORTED"), from.title.c_str()), false);
		return true;
	}

	void App::apply_theme()
	{
		imgui_app::apply_theme(PreferencesEditor::theme_of(_prefs.theme));
		_presenter.set_style(ImGui::GetStyle());
	}

	void App::overview(bool animated)
	{
		if (animated)
		{
			if (_recording_manager->playback.playing && !_recording_manager->playback.call)
				return;
			record_step(-1, -1);
		}
		rest_layout();
		_camera_controller->overview((float)_prefs.frame_margin, animated ? _prefs.animation_duration : 0.0, talk_curve());
		_overview_shown = true;
	}

	void App::set_layout(model::LayoutKind kind)
	{
		if (kind == _presentation.layout)
			return;
		// the free layout starts from the places of the current one
		if (kind == model::LayoutKind::Free)
			for (size_t i = 0; i < _presentation.slides.size() && i < _layout.centers.size(); i++)
			{
				model::Slide& s = _presentation.slides[i];
				s.x = _layout.centers[i].x, s.y = _layout.centers[i].y, s.placed = true;
			}
		_presentation.layout = kind;
		_layout = view::Layout::compute(_presentation);
		touch();
		overview(true);
	}

	void App::status_bar()
	{
		// during a presentation the audience only sees the errors
		if (_status.empty() || ImGui::GetTime() - _status_time > status_duration || (_presenting && !_status_error))
			return;
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float panel = _editing ? std::min(_panel_width, vp->WorkSize.x * 0.5f) : 0.0f;		// right of the panel of the creation mode
		const ImVec2 pos(vp->Pos.x + panel + 12.0f, vp->Pos.y + vp->Size.y - log_dock_height() - ImGui::GetTextLineHeight() - 10.0f);
		ImGui::GetForegroundDrawList()->AddText(pos, _status_error ? (_prefs.light() ? IM_COL32(190, 40, 30, 255) : IM_COL32(240, 110, 100, 255)) : ImGui::GetColorU32(ImGuiCol_Text, 0.8f), _status.c_str());
	}

	// Title, size of the slides and list of the slides (the creation mode will replace it)
	void App::properties_window()
	{
		if (!_show_properties)
			return;
		ImGui::SetNextWindowPos(ImVec2(20, 40), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(520, 420), ImGuiCond_FirstUseEver);
		if (ImGui::Begin((std::string(TR("DLG_PROPERTIES")) + "###properties").c_str(), &_show_properties))
			presentation_properties();
		ImGui::End();
	}

	void App::presentation_properties()
	{
		const float width = std::min(ImGui::GetContentRegionAvail().x * 0.5f, 200.0f * ImGui::GetFontSize() / 16.0f);
		if (property_section(TR("PROP_SECTION_PLACEMENT###presentation_placement"), _prefs.presentation_sections.placement) && w::begin_form("##presentation_placement", width))
		{
			label_row("PROP_LAYOUT");
			const char* layouts[] = { TR("LAYOUT_WHEEL"), TR("LAYOUT_SNAKE"), TR("LAYOUT_LINE"), TR("LAYOUT_GRID"), TR("LAYOUT_FREE"), TR("LAYOUT_STAR"), TR("LAYOUT_SPIRAL"), TR("LAYOUT_TREE"), TR("LAYOUT_NESTED"), TR("LAYOUT_RECTANGLE") };
			int layout = (int)_presentation.layout;
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::Combo("##layout", &layout, layouts, IM_ARRAYSIZE(layouts)))
				set_layout((model::LayoutKind)layout);
			const model::LayoutKind kind = _presentation.layout;
			if (kind == model::LayoutKind::Snake || kind == model::LayoutKind::Grid)
			{
				double columns = _presentation.layout_columns;
				label_row("PROP_COLUMNS");
				if (w::number("##columns", columns, 0.1f, 0.0, 100.0, columns > 0.0 ? "%.0f" : TR("PROP_AUTOMATIC")))
					_presentation.layout_columns = (int)columns, touch();
			}
			if (kind == model::LayoutKind::Tree)
			{
				label_row("PROP_TREE_ACROSS");
				if (ImGui::Checkbox("##tree_across", &_presentation.tree_across))
					touch();
			}
			if (kind != model::LayoutKind::Free)
			{
				double spacing = _presentation.layout_spacing;
				label_row("PROP_SPACING");
				if (w::number("##spacing", spacing, 0.01f, 0.5, 10.0, "%.2f"))
					_presentation.layout_spacing = (float)spacing, touch();
			}
			label_row("PROP_SLIDE_SHAPE");
			const char* shapes[] = { TR("SHAPE_DISC"), TR("SHAPE_SQUARE"), TR("SHAPE_NONE") };
			int shape = (int)_presentation.slide_shape;
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::Combo("##shape", &shape, shapes, IM_ARRAYSIZE(shapes)))
				_presentation.slide_shape = (model::SlideShape)shape, touch();
			double diameter = _presentation.slide_diameter;
			label_row("PROP_SLIDE_DIAMETER");
			if (w::number("##diameter", diameter, 1.0f, 100.0, 10000.0, "%.0f"))
				_presentation.slide_diameter = (float)diameter, touch();
			if (kind == model::LayoutKind::Wheel || kind == model::LayoutKind::Star)
			{
				double radius = _presentation.wheel_radius;
				label_row("PROP_WHEEL_RADIUS");
				if (w::number("##radius", radius, 10.0f, 0.0, 1e6, radius > 0.0 ? "%.0f" : TR("PROP_AUTOMATIC")))
					_presentation.wheel_radius = (float)radius, touch();
			}
			if (_presentation.layout == model::LayoutKind::Free)
			{
				label_row("PROP_FREE_LINKS");
				if (ImGui::Checkbox("##free_links", &_presentation.free_links))
					touch();
			}
			if (_presentation.layout != model::LayoutKind::Free || _presentation.free_links)
			{
				double ring = _presentation.ring;
				label_row("PROP_RING");
				if (w::number("##ring", ring, 0.2f, 0.0, 1000.0, ring > 0.0 ? "%.0f" : TR("PROP_NONE")))
					_presentation.ring = (float)ring, touch();
				label_row("PROP_RING_COLOR");
				if (color_edit("##ring_color", _presentation.ring_color))
					touch();
			}
			w::end_form();
		}

		if (property_section(TR("PROP_SECTION_BEHAVIOR###presentation_behavior"), _prefs.presentation_sections.behavior) && w::begin_form("##presentation_behavior", width))
		{
			label_row("PROP_TALK_WIRES");
			const char* wire_modes[] = { Wires::mode_label(model::WireMode::Hidden), Wires::mode_label(model::WireMode::Permanent), Wires::mode_label(model::WireMode::Activity) };
			int wire_mode = (int)_presentation.talk_wires;
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::Combo("##talk_wires", &wire_mode, wire_modes, IM_ARRAYSIZE(wire_modes)))
				_presentation.talk_wires = (model::WireMode)wire_mode, touch();
			ImGui::SetItemTooltip("%s", TR("PROP_TALK_WIRES_TIP"));
			// steps
			label_row("PROP_TRANSITION");
			const char* transitions[] = { TR("TRANSITION_FLY"), TR("TRANSITION_FADE"), TR("TRANSITION_PAGE"), TR("TRANSITION_FLIP"), TR("TRANSITION_ZOOM") };
			int transition = std::max((int)_presentation.transition - 1, 0);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::Combo("##transition", &transition, transitions, IM_ARRAYSIZE(transitions)))
				_presentation.transition = (model::Transition)(transition + 1), touch();
			double duration = _presentation.transition_duration;
			label_row("PROP_TRANSITION_DURATION");
			if (w::number("##transition_duration", duration, 0.01f, 0.05, 5.0, "%.2f s"))
				_presentation.transition_duration = (float)duration, touch();
			label_row("PROP_TRANSITION_CURVE");
			if (curve_edit("transition_curve", _presentation.transition_curve))
				touch();
			label_row("PROP_LOOP_TALK");
			if (ImGui::Checkbox("##loop", &_presentation.loop))
				touch();
			ImGui::SetItemTooltip("%s", TR("PROP_LOOP_TALK_TIP"));
			label_row("PROP_AUTOSTART");
			if (ImGui::Checkbox("##autostart", &_presentation.autostart))
				touch();
			ImGui::SetItemTooltip("%s", TR("PROP_AUTOSTART_TIP"));
			label_row("PROP_FULL_SCRIPT");
			if (ImGui::Checkbox("##full_script", &_presentation.full_script))
				touch();
			ImGui::SetItemTooltip("%s", TR("PROP_FULL_SCRIPT_TIP"));
			double minutes = _presentation.duration;
			label_row("PROP_DURATION_TALK");
			if (w::number("##talk_duration", minutes, 0.2f, 0.0, 600.0, minutes > 0.0 ? TR("PROP_MINUTES") : TR("PROP_NONE")))
				_presentation.duration = (float)minutes, touch();
			ImGui::SetItemTooltip("%s", TR("PROP_DURATION_TALK_TIP"));
			label_row("PROP_AFTER");
			ImGui::PushID("after");
			if (opens_row(_presentation.after))
				touch();
			ImGui::PopID();
			ImGui::SetItemTooltip("%s", TR("PROP_AFTER_TIP"));
			label_row("PROP_BEFORE");
			ImGui::PushID("before");
			if (opens_row(_presentation.before))
				touch();
			ImGui::PopID();
			ImGui::SetItemTooltip("%s", TR("PROP_BEFORE_TIP"));
			// opening of the presentation, played here when it changes
			label_row("PROP_OPENING");
			const char* openings[] = { TR("OPENING_NONE"), TR("OPENING_AUTO"), TR("OPENING_ZOOM_OUT"), TR("OPENING_GROW"), TR("OPENING_SPIN"),
				TR("OPENING_ENTER"), TR("OPENING_APPEAR"), TR("OPENING_DEAL"), TR("OPENING_FOLLOW"), TR("OPENING_UNFOLD"),
				TR("OPENING_DROP"), TR("OPENING_GATHER"), TR("OPENING_TOUR") };
			int opening = (int)_presentation.opening;
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::Combo("##opening", &opening, openings, IM_ARRAYSIZE(openings), IM_ARRAYSIZE(openings)))
			{
				_presentation.opening = (model::Opening)opening, touch();
				begin_opening();
			}
			if (_presentation.opening != model::Opening::None)
			{
				double seconds = _presentation.opening_duration;
				label_row("PROP_OPENING_DURATION");
				if (w::number("##opening_duration", seconds, 0.05f, 0.5, 20.0, "%.1f s"))
					_presentation.opening_duration = (float)seconds, touch();
				w::row("");
				if (ImGui::Button(TR("BTN_OPENING_PLAY")))
					begin_opening();
			}
			// highlight of the focused widget
			label_row("PROP_HIGHLIGHT");
			ImGui::TextDisabled("%s", TR("PROP_HIGHLIGHT_OF"));
			if (highlight_rows(_presentation.highlight))
				touch();
			w::end_form();
		}

		if (property_section(TR("PROP_SECTION_PARAMETERS###presentation_parameters"), _prefs.presentation_sections.parameters))
		{
			if (w::begin_form("##presentation_parameters", width))
			{
				label_row("PROP_TITLE");
				if (w::input("##title", _presentation.title))
					touch();
				label_row("PROP_LANGUAGE_TEXT");
				static std::vector<std::string> languages;
				if (ImGui::IsWindowAppearing() || languages.empty())
					languages = Spell::languages();
				if (w::combo("##language", languages, _presentation.language))
					touch();
				language_rows();
				label_row("PROP_INFORMATION");
				if (ImGui::Button(TR("BTN_INFORMATION")))
					_show_information = true;
				// a whole palette at once; each theme shows its slide colour and its accents
				label_row("PROP_THEME");
				ImGui::SetNextItemWidth(-FLT_MIN);
				const model::Theme& current = model::theme_named(_presentation.theme);
				if (ImGui::BeginCombo("##theme", TR(("THEME_" + upper(current.name)).c_str())))
				{
					for (const model::Theme& t : model::themes())
					{
						ImGui::PushID(t.name);
						const ImVec2 at = ImGui::GetCursorScreenPos();
						const float h = ImGui::GetTextLineHeight();
						if (ImGui::Selectable("##pick", &t == &current, 0, ImVec2(0.0f, h)))
						{
							model::apply_theme(_presentation, t);
							touch();
						}
						ImDrawList* dl = ImGui::GetWindowDrawList();
						auto swatch = [&](float x, uint32_t rgb) {
							dl->AddRectFilled(ImVec2(at.x + x, at.y + 1.0f), ImVec2(at.x + x + h * 0.9f, at.y + h - 1.0f), IM_COL32(rgb >> 16 & 0xFF, rgb >> 8 & 0xFF, rgb & 0xFF, 255), 2.0f);
						};
						swatch(0.0f, t.slide);
						for (int k = 0; k < 5; k++)
							swatch(h * (1.1f + k * 0.95f), t.accents[k]);
						dl->AddText(ImVec2(at.x + h * 6.2f, at.y), ImGui::GetColorU32(ImGuiCol_Text), TR(("THEME_" + upper(t.name)).c_str()));
						ImGui::PopID();
					}
					ImGui::EndCombo();
				}
				ImGui::SetItemTooltip("%s", TR("PROP_THEME_TIP"));
				w::row("");
				if (ImGui::Button(TR("BTN_IMPORT_LOOK")))
					if (const std::string folder = platform::open_folder_dialog(); !folder.empty())
						import_look(folder);
				ImGui::SetItemTooltip("%s", TR("BTN_IMPORT_LOOK_TIP"));
				label_row("PROP_SLIDE_COLOR");
				if (color_edit("##slide_color", _presentation.slide_color))
					touch();
				label_row("PROP_TITLE_COLOR");
				if (color_edit("##title_color", _presentation.title_color))
					touch();
				double title_scale = _presentation.title_scale * 100.0;
				label_row("PROP_TITLE_SIZE");
				if (w::number("##title_size", title_scale, 1.0f, 20.0, 1000.0, "%.0f%%"))
					_presentation.title_scale = (float)title_scale / 100.0f, touch();
				double border = _presentation.slide_border;
				label_row("PROP_SLIDE_BORDER");
				if (w::number("##border", border, 0.2f, 0.0, 500.0, border > 0.0 ? "%.0f" : TR("PROP_NONE")))
					_presentation.slide_border = (float)border, touch();
				label_row("PROP_SLIDE_BORDER_COLOR");
				if (color_edit("##border_color", _presentation.slide_border_color))
					touch();
				label_row("PROP_SLIDE_NUMBERS");
				if (ImGui::Checkbox("##slide_numbers", &_presentation.slide_numbers))
					touch();
				// image behind the talk, fixed on the screen
				label_row("PROP_BACKGROUND_IMAGE");
				if (path_button("background", _presentation.background_image))
				{
					const std::string file = import_image();
					if (!file.empty())
						_presentation.background_image = file, touch();
				}
				if (!_presentation.background_image.empty())
				{
					w::row("");
					if (ImGui::Button(TR("BTN_BACKGROUND_REMOVE")))
						_presentation.background_image.clear(), touch();
					label_row("PROP_BACKGROUND_MODE");
					const char* modes[] = { TR("BACKGROUND_STRETCH"), TR("BACKGROUND_FILL"), TR("BACKGROUND_TILE"), TR("BACKGROUND_CENTER") };
					int mode = (int)_presentation.background_mode;
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::Combo("##background_mode", &mode, modes, IM_ARRAYSIZE(modes)))
						_presentation.background_mode = (model::BackgroundMode)mode, touch();
					label_row("PROP_BACKGROUND_OPACITY");
					float opacity = _presentation.background_opacity * 100.0f;
					ImGui::SetNextItemWidth(-FLT_MIN);
					if (ImGui::SliderFloat("##background_opacity", &opacity, 0.0f, 100.0f, "%.0f %%"))
						_presentation.background_opacity = opacity / 100.0f, touch();
				}
				w::end_form();
			}
			ImGui::SeparatorText(TR("PROP_SLIDES"));
			auto& slides = _presentation.slides;
			for (int i = 0; i < (int)slides.size(); i++)
			{
				ImGui::PushID(i);
				ImGui::Text("%d", i + 1);
				ImGui::SameLine(40.0f);
				ImGui::SetNextItemWidth(-110.0f);
				if (w::input("##slide_title", slides[i].title, TR("PROP_SLIDE_TITLE_HINT")))
					touch();
				ImGui::SameLine();
				const w::RowAction action = w::row_actions(i, (int)slides.size());
				ImGui::PopID();
				if (w::apply(slides, i, action))
				{
					touch();
					break;										// the rows moved: draw again next frame
				}
			}
			if (ImGui::Button(TR("BTN_ADD_SLIDE")))
			{
				slides.emplace_back();
				touch();
			}
		}
	}

	// Asks what to do with the changes before an action that would lose them
	void App::unsaved_popup()
	{
		const char* id = "###unsaved";
		if (_show_unsaved)
		{
			ImGui::OpenPopup(id);
			_show_unsaved = false;
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal((std::string(TR("DLG_UNSAVED")) + id).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			return;
		ImGui::TextUnformatted(TR("MSG_UNSAVED"));
		ImGui::Spacing();
		if (ImGui::Button(TR("BTN_SAVE")))
		{
			ImGui::CloseCurrentPopup();
			if (save())
				run_pending();
			else
				_pending = Pending::None;
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_DISCARD")))
		{
			ImGui::CloseCurrentPopup();
			run_pending();
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
		{
			ImGui::CloseCurrentPopup();
			_pending = Pending::None;
		}
		ImGui::EndPopup();
	}

	// ---- Files ----

	void App::request(Pending action, const std::string& folder)
	{
		keep_script_data(true);
		_pending = action;
		_pending_folder = folder;
		if (_modified)
			_show_unsaved = true;
		else
			leave_talk_state(), run_pending();
	}

	// Runs the action that was waiting for the answer about the unsaved changes
	void App::run_pending()
	{
		const Pending action = _pending;
		_pending = Pending::None;
		switch (action)
		{
		case Pending::New: new_presentation(); break;
		case Pending::Choose: _new_window->open(); break;
		case Pending::Template: new_from_template(_pending_folder); break;
		case Pending::Open: open(_pending_folder); break;
		case Pending::Import: import_office(_pending_folder); break;
		case Pending::Follow: follow_now(_pending_folder); break;
		case Pending::Back: come_back_now(); break;
		case Pending::Quit:
			_quit_confirmed = true;
			glfwSetWindowShouldClose(_window.handle(), GLFW_TRUE);
			break;
		case Pending::None: break;
		}
	}

	// Replaces the presentation by an empty one and resets everything attached to the former one
	void App::new_presentation()
	{
		media_clear();
		camera_clear();
		_document_manager->reset();
		_wires->forget_talk_mode();
		_link_manager->callers.clear();
		_script_manager->talk_states.clear();
		_link_manager->arrive_slide = _link_manager->arrive_widget = -1;
		_link_manager->then_slide = _link_manager->then_widget = -1;
		_editing = true;
		_textures.clear();
		_renderer->clear_drawings();
		_camera_controller->fit_pending = true;
		_slide = _widget = -1;
		_link_manager->links_trusted = _link_manager->trust_choice = false;
		_script_manager->scripts_allowed = _script_manager->scripts_trusted = true;	// its scripts are the user's
		close_module();
		pyscript::forget_all();
		pyscript::set_data("");
		reset_channels();
		_script_manager->unreviewed.clear();
		_script_manager->scripts_used = _script_manager->used_in_creation = _script_manager->talk_changed = false;
		_script_manager->step_key = nullptr;
		_recording_manager->recording = model::Recording();
		_recording_manager->before_cut = model::Recording();
		default_styles();
		_presentation.meta.created = model::Meta::today();
		reset_history();
		_modified = false;
		_prefs.last_document.clear();
		save_preferences();
		status(TR("MSG_NEW"));
	}

	// The new presentation owns its channels and the runtime state of its blocks and connections.
	void App::step_simulation()
	{
		if (std::exchange(_restart_simulation, false))
			restart_simulation();
		media::sound::set_buffer(_prefs.audio_buffer);
		follow_data_files();
		run_file_widgets();
		if (const auto picture = std::move(_picture_pending))
			export_data_image(static_cast<const model::DataWidget&>(*picture));
		_channels->store().set_rules(_presentation.channel_rules);
		_channels->store().set_limits(_presentation.channel_limits);
		if (std::exchange(_initial_pending, false))
			for (const auto& [name, value] : _presentation.initial_values)
				write_initial(name, value);
		const int steps = _steps = _clock.advance(ImGui::GetIO().DeltaTime, _export_manager->movie ? 0.0 : _simulation->cost());	// a movie misses no step
		// paused, what is typed or received still reaches the channels
		if (_clock.paused())
			_channels->exchange();
		// the drawing scripts follow the simulation; at speed 1 they keep the time of the frames
		if (_clock.paused() || _clock.speed() != 1.0 || _clock.late())
			pyscript::hold_time(ImGui::GetIO().DeltaTime - steps * core::Clock::step);
		// the packages installed with the presentation are code as its scripts are: only once these are allowed
		const std::string packages = _script_manager->scripts_allowed && !_presentation.folder().empty() ? _presentation.path_of("packages") : std::string();
		std::error_code missing;
		pyscript::set_packages(!packages.empty() && std::filesystem::is_directory(portable::utf8_path(packages), missing) ? packages : std::string());
		saves::open(_document_manager->path());
		_simulation->run(_presentation, steps, core::Clock::step, _clock.time(), _script_manager->scripts_allowed);
		_simulation->run_programs(_presentation, _clock.time());
		if (!_editing)
			start_controls();						// their first values, during the talk
		// paused, the curves stand still
		if (!_clock.paused() || steps > 0)
			_renderer->sample_instruments(_presentation, [this](const model::Widget& w) { return _channels->active(w); });
		// the measure of each generative picture, taken when it was last drawn
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Generative)
				{
					const auto& g = static_cast<const model::GenerativeWidget&>(*widget);
					double value = 0.0;
					if (g.measure < 0.0 || !_channels->active(g))
						continue;
					if (!g.channel_data.empty() && g.data != g.sent && !model::Fields::constant(g.channel_data))
					{
						json::Value array = json::Value::array();
						for (const double v : g.data)
							array.add(json::Value::of(v));
						_channels->write(json::Value::object().set(g.channel_data, std::move(array)), false);
						g.sent = g.data;
					}
					if (!g.channel_out.empty() && (!_channels->number(g.channel_out, value) || std::abs(value - g.measure) > 0.001))
						_channels->set_live(g.channel_out, g.measure);
				}
		// the frames per second, for the widgets which publish them
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Clock)
				{
					const auto& c = static_cast<const model::ClockWidget&>(*widget);
					const double rate = std::round(ImGui::GetIO().Framerate);
					double value = 0.0;
					if (c.kind == model::ClockWidget::Kind::FrameRate && !c.channel.empty() && _channels->active(c)
						&& (!_channels->number(c.channel, value) || value != rate))
						_channels->set_live(c.channel, rate);
				}
		// the row of each truth table which is drawn as selected
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::TruthTable)
				{
					auto& table = static_cast<model::TruthTableWidget&>(*widget);
					int row = 0;
					for (const auto& name : table.inputs)
					{
						double value = 0.0;
						_channels->number(name, value);
						row = (row << 1) | (value != 0.0);
					}
					table.active_row = _channels->active(*widget) ? row : -1;
				}
	}

	// Pages and pictures show the frames as they were placed; a movie, the bodies
	void App::step_slide_bodies()
	{
		auto far = [](const view::View& a, const view::View& b) {
			return std::hypot(a.center.x - b.center.x, a.center.y - b.center.y) > 1.0f || std::fabs(std::remainder(a.angle - b.angle, 2.0f * pi)) > 0.005f
				|| std::fabs(a.scale / b.scale - 1.0f) > 0.005f;
		};
		const bool framed = _slide >= 0 && _slide < (int)_presentation.slides.size() && _widget >= 0 && _widget < (int)_presentation.slides[_slide].widgets.size()
			&& !_whole && !_overview_shown;
		const bool away = framed && _presentation.slides[_slide].widgets[_widget]->moved;
		if (_editing || _export_manager->job)
		{
			_slide_bodies->clear(_presentation);
			if (_editing && away && !far(_camera.target(), _step_view))		// back at its frame, with the view
				_step_view = framing(_slide, _widget), _camera.move_to(_step_view, _prefs.animation_duration, talk_curve());
			return;
		}
		const bool shown = !_app_slide && _slide >= 0 && _slide < (int)_presentation.slides.size() && _slide < (int)_layout.centers.size();
		const ImVec2 size = shown ? _layout.size(_slide) : ImVec2();
		const bool settled = !_camera.animating() && _player->transition().kind == model::Transition::Fly;
		_slide_bodies->run(_presentation, shown ? _slide : -1, size.x, size.y, shown && _layout.shape_of(_slide) == model::SlideShape::Disc,
			settled, _steps, core::Clock::step);

		// the view joins the widget of the step where it has come to rest, unless it was moved by hand
		if (!shown || !settled || !framed)
			return;
		const auto& moved = _presentation.slides[_slide].widgets[_widget]->moved;
		if (!moved || !moved->resting || far(_camera.view(), _step_view))
			return;
		if (const view::View target = framing(_slide, _widget); far(target, _step_view))
			_step_view = target, _camera.move_to(target, _prefs.animation_duration, talk_curve());
	}

	// The buttons of a device move the talk: each time one of these channels rises above 0
	void App::talk_buttons()
	{
		const std::pair<const char*, int> buttons[] = { { "talk.next", 1 }, { "talk.previous", -1 } };
		for (int i = 0; i < 2; i++)
		{
			double value = 0.0;
			const bool held = _channels->ChannelStore::number(buttons[i].first, value) && value > 0.0;
			if (held && !_talk_held[i] && !_editing)
				step(buttons[i].second);
			_talk_held[i] = held;
		}
	}

	void App::reset_channels()
	{
		_connection_manager->reset();
		_files.clear();
		_simulation->reset();
		_slide_bodies->clear(_presentation);
		_channels->reset();
		_devices->reset();
		_pianos.clear();
		_piano_keyboard = nullptr;
		_clock = core::Clock();
		_initial_pending = true;
	}

	// As at the opening, but the pause and the speed stay
	void App::restart_simulation()
	{
		const bool paused = _clock.paused();
		const double speed = _clock.speed();
		pyscript::forget_all();
		pyscript::set_data(_presentation.script_data);
		reset_channels();
		refresh_fields();
		_script_manager->step_key = nullptr;
		_clock.pause(paused);
		_clock.set_speed(speed);
	}

	void App::default_styles()
	{
		using Align = model::TextWidget::Align;
		_presentation.styles = {
			{ TR("STYLE_TITLE"), "", 88.0f, 0xFFFFFFFF, Align::Center },
			{ TR("STYLE_BODY"), "", 48.0f, 0xFFFFFFFF, Align::Left },
			{ TR("STYLE_NOTE"), "", 34.0f, 0xAAB0BCFF, Align::Center },
		};
	}

	// Replaces each {{KEY}} of a JSON text by the translation of the key, escaped for a JSON string. A name that is not
	// in capitals is a field filled by a script: it stays.
	std::string translated(const std::string& text)
	{
		std::string out;
		size_t done = 0;
		for (size_t open; (open = text.find("{{", done)) != std::string::npos;)
		{
			const size_t close = text.find("}}", open + 2);
			if (close == std::string::npos)
				break;
			const std::string key = text.substr(open + 2, close - open - 2);
			if (key.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string::npos)
			{
				out.append(text, done, open + 2 - done);
				done = open + 2;
				continue;
			}
			const std::string quoted = json::quote(i18n::tr(key));
			out.append(text, done, open - done);
			out.append(quoted, 1, quoted.size() - 2);
			done = close + 2;
		}
		return out.append(text, done);
	}

	void App::new_from_template(const std::string& folder)
	{
		const std::string path = platform::combine(folder, model::Presentation::file_name);
		std::string text;
		json::Value root;
		if (!read_text(path, text) || !json::parse(translated(text), root) || root.type != json::Value::Object)
		{
			Logger::error("invalid template " + path);
			status(i18n::fmt(TR("MSG_OPEN_FAILED"), folder.c_str()), true);
			return;
		}
		// a new document, without a folder: the template is never written
		new_presentation();
		_presentation.read(root);
		_presentation.meta.created = model::Meta::today(), _presentation.meta.modified.clear();
		pyscript::set_data(_presentation.script_data);
		reset_history();
	}

	// ---- State ----

	void App::touch()
	{
		_modified = true;
		_app_data |= _app_slide != 0;
		_history->set_changed(true);
	}

	void App::status(const std::string& text, bool error)
	{
		_status = text;
		_status_error = error;
		_status_time = ImGui::GetTime();
	}

	// Title of the window: name of the presentation, with a star while it has unsaved changes
	void App::update_title()
	{
		std::string title = app_name;
		if (!_presentation.title.empty())
			title += " - " + _presentation.title;
		else if (!_presentation.folder().empty())
			title += " - " + platform::file_name(document());
		if (_modified)
			title += " *";
		if (title != _shown_title)
		{
			glfwSetWindowTitle(_window.handle(), title.c_str());
			_shown_title = title;
		}
	}

	void App::save_preferences()
	{
		if (!_prefs.save(_prefs_path))
			Logger::error("cannot write " + _prefs_path);
	}

	// ---- Script ----

	bool App::command(const std::vector<std::string>& args)
	{
		const std::string& name = args[0];
		const std::string arg = args.size() > 1 ? args[1] : std::string();
		if (name == "new")
			new_presentation();
		else if (name == "template" && !arg.empty())
		{
			for (const std::string& folder : template_folders())
				if (folder.substr(folder.find_last_of('/') + 1) == arg)
					new_from_template(folder);
		}
		else if (name == "style" && args.size() >= 4)
		{
			const int s = std::atoi(args[2].c_str()) - 1, k = std::atoi(args[3].c_str()) - 1;
			if (s < 0 || s >= (int)_presentation.slides.size() || k < 0 || k >= (int)_presentation.slides[s].widgets.size()
				|| (_presentation.slides[s].widgets[k]->type() != model::WidgetType::Text && !model::has_look(*_presentation.slides[s].widgets[k])))
				return std::printf("no widget with a style %s %s\n", args[2].c_str(), args[3].c_str()), true;
			if (model::Widget& w = *_presentation.slides[s].widgets[k]; model::has_look(w))
			{
				const std::string name_of = args.size() > 4 ? args[4] : std::string();
				if (arg == "new")
					_presentation.add_widget_style(w, name_of.empty() ? std::string(TR("STYLE_DEFAULT_NAME")) : name_of);
				else if (arg == "apply")
					w.widget_style = name_of, _presentation.apply_styles();
				else if (arg == "delete")
					_presentation.remove_widget_style(w.widget_style);
				touch();
				return true;
			}
			auto& t = static_cast<model::TextWidget&>(*_presentation.slides[s].widgets[k]);
			const std::string value = args.size() > 4 ? args[4] : std::string();
			if (arg == "new")
				_presentation.add_style(t, value.empty() ? std::string(TR("STYLE_DEFAULT_NAME")) : value);
			else if (arg == "apply")
				t.style = value, _presentation.apply_styles();
			else if (arg == "size")
				t.size = (float)std::atof(value.c_str()), _presentation.update_style(t);
			else if (arg == "rename")
				_presentation.rename_style(t.style, value);
			else if (arg == "delete")
				_presentation.remove_style(t.style);
			touch();
		}
		else if (name == "importlook" && !arg.empty())
			import_look(arg);
		else if (name == "open" && !arg.empty())
			open(arg);
		else if (name == "save")
		{
			const std::string path = arg.empty() ? document() : arg;
			if (path.empty() || !save_to(path))
				std::printf("save failed\n");
		}
		else if (name == "renamechannels" && args.size() > 2)
			rename_selected_channels(arg, args[2]);
		else if (name == "duplicatechannels")
			duplicate_with_channels();
		else if (name == "find")
		{
			_find_window->show = true, _find_window->text = arg;
			_find_window->replacement = args.size() > 2 ? args[2] : std::string();
		}
		else if (name == "palette")
			_palette->open(arg);
		else if (name == "rename" && args.size() > 2)
		{
			if (!rename_channel(arg, args[2]))
				std::printf("rename refused\n");
		}
		else if (name == "title")
			_presentation.title = arg, touch();
		else if (name == "title_scale" && !arg.empty())
			_presentation.title_scale = std::clamp((float)std::atof(arg.c_str()), 0.2f, 10.0f), touch();
		else if (name == "library")
			library_command(args);
		else if (name == "newwindow")
		{
			// newwindow [MODEL LAYOUT SHAPE THEME]: opens the window of a new presentation with these choices
			std::array<int, 4> choice;
			for (int i = 0; i < 4; i++)
				choice[i] = i + 1 < (int)args.size() ? std::atoi(args[i + 1].c_str()) : -1;
			_new_window->open(choice);
		}
		else if (name == "removemodule" && !arg.empty())
		{
			std::string error;
			const bool done = modules::remove(arg, error);
			Logger::log("Module: " + (done ? "removed " + arg : error));
		}
		else if (name == "passphrase" && !arg.empty())
			secret::set_passphrase(arg);
		else if (name == "modules")
			_modules->open();
		else if (name == "installmodule" && !arg.empty())
		{
			std::string error;
			const bool done = modules::install(arg, error);
			Logger::log("Module: " + (done ? "installed " + arg : error));
		}
		else if (name == "add_slide")
		{
			_presentation.slides.emplace_back();
			_presentation.slides.back().title = arg;
			touch();
		}
		else if (name == "add_widget" && args.size() > 2)
		{
			const int slide = std::atoi(arg.c_str()) - 1;			// slides are numbered from 1 as on screen
			if (slide < 0 || slide >= (int)_presentation.slides.size())
				return std::printf("no slide %s\n", arg.c_str()), true;
			for (int t = 0; t <= (int)model::WidgetType::Kanban; t++)
				if (args[2] == model::type_name((model::WidgetType)t))
				{
					_presentation.slides[slide].widgets.push_back(model::Widget::create((model::WidgetType)t));
					touch();
				}
		}
		else if (name == "camera")
		{
			if (arg == "test")										// before any use of a camera
				media::Camera::use_test_picture();
			else if (arg == "list")
				for (const std::string& c : media::Camera::list())
					std::printf("camera: %s\n", c.c_str());
			else if (arg == "on" || arg == "off")
				_camera_on = _camera_preview = arg == "on";
			std::printf("camera open: %d\n", (int)_cameras.size());
			for (const auto& [key, e] : _cameras)
				std::printf("camera \"%s\": %d x %d %s\n", key.c_str(), e.width, e.height, e.error.c_str());
			std::fflush(stdout);
		}
		else if (name == "import" && !arg.empty())
			add_widget(model::WidgetType::Drawing, model::ShapeWidget::Kind::Rectangle, arg);
		else if (name == "clipboard" && !arg.empty())			// a text file instead of the clipboard, which belongs to the user
		{
			static std::string content, file;
			file = arg;
			_test_picture = arg + ".png";
			platform::read_text(arg, content);
			ImGuiPlatformIO& io = ImGui::GetPlatformIO();
			io.Platform_GetClipboardTextFn = [](ImGuiContext*) { return content.c_str(); };
			io.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) { content = text, platform::write_text(file, content); };
		}
		else if (name == "copy_picture")
			_copy_picture = true;
		else if (name == "copy_content" && selected_widget())
			copy_content(*selected_widget());
		else if (name == "back")
			come_back();
		else if (name == "new_table")
			new_table();
		else if (name == "pdf" && !arg.empty())					// FILE [PAGE] adds a page; "pdf page N" changes the one selected
		{
			if (args[1] == "page" && args.size() > 2 && selected_widget() && selected_widget()->type() == model::WidgetType::Image)
				std::printf("pdf page: %d\n", (int)set_pdf_page(static_cast<model::ImageWidget&>(*selected_widget()), std::atoi(args[2].c_str())));
			else
				std::printf("pdf: %d\n", (int)add_pdf(args[1], args.size() > 2 ? std::atoi(args[2].c_str()) : 1));
		}
		else if (name == "widgetfile" && args.size() > 2)		// export FILE | import FILE
			std::printf("widget file: %d\n", (int)(args[1] == "export" ? export_plugin(args[2]) : import_plugin(args[2])));
		else if (name == "widgetexport")						// opens the window of the export for the selection
			open_plugin_export();
		else if (name == "widgetsave" && !arg.empty())			// FILE: writes the selection with the texts and the picture of that window
		{
			const model::PluginInfo info = _widget_export->info();
			std::printf("widget file: %d\n", (int)export_plugin(arg, &info, _widget_export->picture())), _widget_export->close();
		}
		else if (name == "importdoc" && !arg.empty())			// a PowerPoint or Impress file
			import_office(arg);
		else if (name == "thumbnail" && !arg.empty())			// FILE: adds the thumbnail of a presentation
			add_presentation_thumbnail(arg);
		else if (name == "thumbnails")
			std::printf("thumbnails: %d\n", update_thumbnails());
		else if (name == "drop" && !arg.empty())
			drop_file(arg);
		else if (name == "record" && !arg.empty())
		{
			if (arg == "movie" && args.size() > 2)				// FILE [HEIGHT] [FPS] [vertical] [nomargins] [auto] [music=FILE]
			{
				_prefs.movie_vertical = _prefs.movie_auto = false;
				_prefs.movie_margins = true;
				_prefs.movie_music.clear();
				for (size_t i = 5; i < args.size(); i++)
				{
					if (args[i] == "vertical")
						_prefs.movie_vertical = true;
					else if (args[i] == "nomargins")
						_prefs.movie_margins = false;
					else if (args[i] == "auto")
						_prefs.movie_auto = true;
					else if (args[i].rfind("music=", 0) == 0)
						_prefs.movie_music = args[i].substr(6);
				}
				if (args.size() > 3)
					_prefs.movie_height = std::atoi(args[3].c_str());
				if (args.size() > 4)
					_prefs.movie_fps = std::atoi(args[4].c_str());
				export_movie(args[2]);
			}
			else if (arg == "test")									// before any use of the microphone
				media::Microphone::use_test_signal();
			else if (arg == "voice" && args.size() > 2)
				_prefs.record_voice = args[2] == "on";
			else if (arg == "dub")
				start_dubbing();
			else if (arg == "pause")
				_recording_manager->playback.order = PlayOrder::Toggle;
			else if (arg == "seek" && args.size() > 2)
				seek_playback(std::atof(args[2].c_str()));
			else if (arg == "step" && args.size() > 3)
				_recording_manager->recording.set_step_duration((size_t)std::atoi(args[2].c_str()), std::atof(args[3].c_str()));
			else if (arg == "start")
				start_recording();
			else if (arg == "play")
				start_playback();
			else if (arg == "cut" && args.size() > 3)				// events [FIRST, LAST)
				_recording_manager->recording.cut((size_t)std::atoi(args[2].c_str()), (size_t)std::atoi(args[3].c_str())), _modified = true;
			else if (arg == "window")
				_recording_manager->show_recorder = !_recording_manager->show_recorder;
			else if (arg == "end")
				stop_presenting();
			std::printf("record: %zu events, %.2f s, playing %d paused %d at %.2f, slide %d widget %d\n", _recording_manager->recording.events.size(), _recording_manager->recording.duration,
				_recording_manager->playback.playing, _recording_manager->playback.paused, _recording_manager->playback.time, _slide + 1, _widget + 1);
			std::printf("voice: %.2f s, wanted %.2f, player %.2f playing %d, level %.2f, file %s\n", _recording_manager->recording.voice_duration, _recording_manager->recording.voice_at(_recording_manager->playback.time),
				_recording_manager->voice ? _recording_manager->voice->time() : -1.0, _recording_manager->voice && _recording_manager->voice->playing(), _recording_manager->microphone.level(), _recording_manager->recording.voice_file.c_str());
		}
		else if (name == "split")
			split_drawing();
		else if (name == "prefs")
			_preferences_editor->open = !_preferences_editor->open;
		else if (name == "information")
			_show_information = !_show_information;
		else if (name == "properties")
			_show_properties = !_show_properties;
		else if (name == "lang")
			i18n::load(arg);
		else if (name == "overview")
			overview(true);
		else if (name == "view" && args.size() > 3)
			_camera.set(view::View{ ImVec2((float)std::atof(args[1].c_str()), (float)std::atof(args[2].c_str())), (float)std::atof(args[3].c_str()) });
		else if (name == "zoom" && !arg.empty())
			_camera.move_to(_camera.zoomed_at(view_center(), (float)std::atof(arg.c_str())), _prefs.animation_duration);
		else if (name == "level" && !arg.empty())
			change_level(std::atoi(arg.c_str()));
		else if (name == "next")
			step(1, arg == "whole");
		else if (name == "prev")
			step(-1);
		else if (name == "goto" && !arg.empty())
			go_to(std::atoi(arg.c_str()) - 1, args.size() > 2 ? std::atoi(args[2].c_str()) - 1 : -1);	// numbered from 1
		else if (name == "edit")
			_editing = !_editing;
		else if (name == "activate" && args.size() > 2)
			activate(std::atoi(args[1].c_str()) - 1, std::atoi(args[2].c_str()) - 1);
		else if (name == "logwindow")
			toggle_panel(Panel::Log);
		else if (name == "renamechannel" && args.size() >= 3)
			std::printf("rename: %d\n", (int)rename_channel(args[1], args[2]));
		else if (name == "timeline")
			_timeline->show = true;
		else if (name == "talkroute")
			_talk_route = args.size() > 1 ? args[1] : std::string();
		else if (name == "channelspanel")
			toggle_panel(Panel::Channels);
		else if (name == "theme" && !arg.empty())
			set_theme(arg == "light" ? 2 : arg == "medium" ? 1 : 0);
		else if (name == "about")
			_open_about = true;
		else if (name == "layout" && !arg.empty())
		{
			for (int k = 0; k < model::layout_kinds; k++)
				if (arg == model::Presentation::layout_name((model::LayoutKind)k))
					set_layout((model::LayoutKind)k);
		}
		else if (name == "shape" && !arg.empty())
		{
			for (int k = 0; k <= (int)model::SlideShape::None; k++)
				if (arg == model::Presentation::shape_name((model::SlideShape)k))
					_presentation.slide_shape = (model::SlideShape)k, touch();
		}
		else if (name == "angle" && args.size() >= 4)
		{
			const int s = std::atoi(args[1].c_str()), k = std::atoi(args[2].c_str()) - 1;
			if (s >= 1 && s <= (int)_presentation.slides.size() && k >= 0 && k < (int)_presentation.slides[s - 1].widgets.size())
				_presentation.slides[s - 1].widgets[k]->angle = (float)std::atof(args[3].c_str()), touch();
		}
		else if (name == "highlight" && args.size() >= 4)
		{
			_presentation.highlight.dim = (float)std::atof(args[1].c_str());
			_presentation.highlight.shadow = (float)std::atof(args[2].c_str());
			_presentation.highlight.frame = (float)std::atof(args[3].c_str());
			if (args.size() > 4)
				_presentation.highlight.glow = (float)std::atof(args[4].c_str());
			if (args.size() > 6)
				_presentation.highlight.zoom = (float)std::atof(args[5].c_str()), _presentation.highlight.blur = (float)std::atof(args[6].c_str());
			touch();
		}
		else if (name == "transition" && !arg.empty())
		{
			const model::Transition t = model::transition_from_name(arg, _presentation.transition);
			if (t != model::Transition::Default)
				_presentation.transition = t;
			if (args.size() > 2)
				_presentation.transition_duration = (float)std::atof(args[2].c_str());
			if (_presentation.transition_curve.set = args.size() > 6; _presentation.transition_curve.set)
				_presentation.transition_curve = { true, (float)std::atof(args[3].c_str()), (float)std::atof(args[4].c_str()), (float)std::atof(args[5].c_str()),
					(float)std::atof(args[6].c_str()) };
			touch();
		}
		else if (name == "opening" && !arg.empty())
		{
			// opening play | KIND [SECONDS]
			if (arg == "play")
				begin_opening();
			else
			{
				_presentation.opening = model::opening_from_name(arg, _presentation.opening);
				if (args.size() > 2)
					_presentation.opening_duration = (float)std::atof(args[2].c_str());
				touch();
			}
		}
		else if (name == "exportpdf" && !arg.empty())
			export_pdf(arg, args.size() > 2 && args[2] == "slides");
		else if (name == "exportpng" && !arg.empty())
			export_png(arg, args.size() > 2 && args[2] == "slides", args.size() > 3 ? std::atoi(args[3].c_str()) : 0);
		else if (name == "addshape" && args.size() >= 7)
		{
			// addshape SLIDE KIND X Y W H [ANGLE]
			const int s = std::atoi(arg.c_str()) - 1;
			if (s >= 0 && s < (int)_presentation.slides.size())
			{
				auto shape = std::make_unique<model::ShapeWidget>();
				for (int k = 0; k <= (int)model::ShapeWidget::Kind::Freehand; k++)
					if (args[2] == model::ShapeWidget::kind_name((model::ShapeWidget::Kind)k))
						shape->set_kind((model::ShapeWidget::Kind)k);
				shape->frame = { (float)std::atof(args[3].c_str()), (float)std::atof(args[4].c_str()), (float)std::atof(args[5].c_str()), (float)std::atof(args[6].c_str()) };
				if (args.size() > 7)
					shape->angle = (float)std::atof(args[7].c_str());
				_presentation.slides[s].widgets.push_back(std::move(shape));
				touch();
			}
		}
		else if (name == "scriptcode" && args.size() >= 4)
		{
			const int s = std::atoi(arg.c_str()) - 1, k = std::atoi(args[2].c_str()) - 1;
			std::string code;
			if (s >= 0 && s < (int)_presentation.slides.size() && k >= 0 && k < (int)_presentation.slides[s].widgets.size()
				&& _presentation.slides[s].widgets[k]->type() == model::WidgetType::Script && read_text(args[3], code))
				static_cast<model::ScriptWidget&>(*_presentation.slides[s].widgets[k]).code = code, touch();
		}
		else if (name == "connections" && (arg == "allow" || arg == "deny"))
			_connection_manager->set_allowed(arg == "allow");
		else if (name == "scripts")
		{
			if (arg == "allow" || arg == "deny" || arg == "trust")
			{
				_script_manager->scripts_allowed = arg != "deny", _script_manager->open_scripts_dialog = false, _script_manager->close_scripts_dialog = true;
				if (arg == "trust")
					_script_manager->scripts_trusted = true, trust_scripts(), save_preferences();
			}
			else
				_script_manager->open_scripts_dialog = true;
		}
		else if (name == "scriptrecord" && args.size() >= 3)
		{
			const int s = std::atoi(arg.c_str()) - 1, k = std::atoi(args[2].c_str()) - 1;
			if (s >= 0 && s < (int)_presentation.slides.size() && k >= 0 && k < (int)_presentation.slides[s].widgets.size())
			{
				_script_manager->step_key = _presentation.slides[s].widgets[k].get();
				_script_manager->step = 0;
				pyscript::record(_script_manager->step_key);
			}
		}
		else if (name == "scripteditor")
			_script_manager->show_script_editor ? (void)(_script_manager->show_script_editor = false) : open_script_editor();
		else if (name == "scriptmodule")
			arg == "save" ? save_module() : open_module(arg);
		else if (name == "scriptfile" && !arg.empty())
			insert_script_file(arg);
		else if (name == "connectionswindow")
			_show_connections = !_show_connections;
		else if (name == "profilewindow")
			_show_profile = !_show_profile;
		else if (name == "historywindow")
			_history_window->toggle();
		else if (name == "copy" || name == "cut")
			copy_selection(name == "cut");
		else if (name == "paste")
			paste();
		else if (name == "splash")
			show_splash(), _splash_held = arg != "play", _splash = _splash_held ? (float)std::atof(arg.c_str()) : 0.0f;
		else if (name == "welcome")
		{
			_prefs.welcome_done = arg == "done";
			save_preferences();
		}
		else if (name == "scriptstep" && !arg.empty())
			_script_manager->step = std::atoi(arg.c_str()) - 1;
		else if (name == "points")
			_canvas->toggle_points();
		else if (name == "pen")
			_canvas->set_tool(arg == "polygon" ? Tool::Polygon : arg == "curve" ? Tool::Curve : _canvas->tool() == Tool::Pen ? Tool::None : Tool::Pen);
		else if (name == "columns" && !arg.empty())
			_presentation.layout_columns = std::atoi(arg.c_str()), touch();
		else if (name == "benchmark")
			start_benchmark(arg.empty() ? 600 : std::atoi(arg.c_str()));
		else if (name == "presenter")
			toggle_presenter();
		else if (name == "present")
			start_presenting(false);
		else if (name == "comment")
		{
			_comments->add(_slide);
			if (!arg.empty())
			{
				std::string text = arg;
				for (size_t i = 2; i < args.size(); i++)
					text += " " + args[i];
				if (_comments->reply({ "Test", "2026-12-17 10:00", text }))
					touch();
			}
		}
		else if (name == "widgets")								// [FILE | CATEGORY [ID]]: shows the library, with that widget file or that category picked
		{
			_widgets_window->show = arg.empty() ? !_widgets_window->show : true;
			if (args.size() > 1 && platform::exists(args[1]))
				_widgets_window->pick(8, "f" + args[1]);	// among the examples
			else if (args.size() > 1 && std::isdigit((unsigned char)args[1][0]))
				_widgets_window->pick(std::atoi(args[1].c_str()), args.size() > 2 ? "b" + args[2] : std::string());
			if (args.size() > 2 && args[2] == "guide")
				show_plugin_guide(_widget_files->meta(args[1]).info);
		}
		else if (name == "objects")
		{
			if (arg.empty())
				_object_library->show = !_object_library->show;
			else
				_object_library->show = true, _object_library->current = std::atoi(arg.c_str()) - 1;
		}
		else if (name == "objectlib" && args.size() > 2)		// import FOLDER | rename PATH NAME | delete PATH | add FILE CATEGORY
		{
			if (args[1] == "import")
				std::printf("objects taken: %d\n", _object_library->import_folder(args[2]));
			else if (args[1] == "rename" && args.size() > 3)
				std::printf("renamed: %d\n", (int)_object_library->rename(args[2], args[3]));
			else if (args[1] == "delete")
				std::printf("deleted: %d\n", (int)_object_library->remove(args[2]));
			else if (args[1] == "add" && args.size() > 3)
				std::printf("added: %d\n", (int)_object_library->add_files({ args[2] }, args[3]));
			_object_library->load();
			for (const auto& c : _object_library->categories())
				std::printf("%s%s (%d)\n", c.own ? "* " : "", c.label.c_str(), (int)c.objects.size());
		}
		else if (name == "object" && !arg.empty())
		{
			_object_library->load();
			for (const auto& c : _object_library->categories())
				for (const auto& o : c.objects)
					if (platform::file_name(o.path) == arg + ".svg")
						add_object(o.path);
		}
		else if (name == "comments")
			_comments->show_list = !_comments->show_list;
		else if (name == "rehearse")
			start_rehearsal();
		else if (name == "duration" && !arg.empty())
			_presentation.duration = (float)std::atof(arg.c_str()), touch();
		else if (name == "presentershot" && !arg.empty())
			_presenter.screenshot(arg);
		else if (name == "select" && !arg.empty())
		{
			_slide = std::atoi(arg.c_str()) - 1;
			_widget = args.size() > 2 ? std::atoi(args[2].c_str()) - 1 : -1;
		}
		else if (name == "selectmany" && args.size() > 2)
		{
			std::vector<int> list;
			for (size_t i = 2; i < args.size(); i++)
				list.push_back(std::atoi(args[i].c_str()) - 1);
			select(std::atoi(arg.c_str()) - 1, list);
		}
		else if (name == "holdkeys")
		{
			// Test several simultaneous computer keyboard notes without a physical MIDI device.
			for (int i = 0; i < 26; i++)
				ImGui::GetIO().AddKeyEvent((ImGuiKey)(ImGuiKey_A + i), std::find(args.begin() + 1, args.end(), std::string(1, char('a' + i))) != args.end());
		}
		else if (name == "hold")
		{
			ImGuiIO& io = ImGui::GetIO();
			io.AddKeyEvent(ImGuiMod_Ctrl, arg == "ctrl");
			io.AddKeyEvent(ImGuiMod_Shift, arg == "shift");
			io.AddMouseButtonEvent(ImGuiMouseButton_Left, arg == "left");
			io.AddMouseButtonEvent(ImGuiMouseButton_Right, arg == "right");
		}
		else if (name == "combine")
			_canvas->combine_selection((view::Boolean)std::clamp(std::atoi(arg.c_str()), 0, 3));
		else if (name == "grow" && _canvas->selected_shapes().size() == 1)
			_canvas->grow_shape(static_cast<model::ShapeWidget&>(*selected_widget()), (float)std::atof(arg.c_str()));
		else if (name == "connect" && !selection().empty())
			_canvas->connect_selection();
		else if ((name == "route" || name == "heads") && selected_widget() && selected_widget()->type() == model::WidgetType::Shape)
		{
			for (int i : selection())
				if (auto& w = *_presentation.slides[_slide].widgets[i]; w.type() == model::WidgetType::Shape)
				{
					auto& s = static_cast<model::ShapeWidget&>(w);
					if (name == "route")
						s.route = (model::ShapeWidget::Route)std::clamp(std::atoi(arg.c_str()), 0, 2);
					else if (args.size() > 2)
						s.heads[0] = (model::ShapeWidget::Head)std::clamp(std::atoi(arg.c_str()), 0, 6), s.heads[1] = (model::ShapeWidget::Head)std::clamp(std::atoi(args[2].c_str()), 0, 6);
				}
			touch();
		}
		else if (name == "connector")
			_canvas->set_tool(Tool::Connector);
		else if (name == "join")
			args.size() > 2 ? _canvas->join_slides(std::atoi(arg.c_str()) - 1, std::atoi(args[2].c_str()) - 1) : _canvas->start_join();
		else if (name == "align")
			align_selection((Align)std::clamp(std::atoi(arg.c_str()), 0, 7));
		else if (name == "order")
			order_selection((Order)std::clamp(std::atoi(arg.c_str()), 0, 3));
		else if (name == "edittext")
			edit_inline();
		else if (name == "widget")
			toggle_properties();
		else if (name == "undo")
			undo();
		else if (name == "redo")
			redo();
		else if (name == "mouse" && args.size() > 2)
			ImGui::GetIO().AddMousePosEvent((float)std::atof(arg.c_str()), (float)std::atof(args[2].c_str()));
		else if (name == "ink")
			_annotations->set(arg == "pen" ? Ink::Pen : arg == "highlighter" ? Ink::Highlighter : arg == "eraser" ? Ink::Eraser : Ink::Off);
		else if (name == "editgrab")
			_canvas->toggle_script_grab();
		else if (name == "set" && args.size() > 2)
		{
			// Temporary write, as a control does: a number or a boolean when the whole word is one, else a text
			char* end = nullptr;
			const double number = std::strtod(args[2].c_str(), &end);
			json::Value value = json::Value::of(args[2]);
			if (args[2] == "true" || args[2] == "false")
				value = json::Value::of(args[2] == "true");
			else if (end != args[2].c_str() && *end == '\0')
				value = json::Value::of(number);
			_channels->write(json::Value::object().set(arg, std::move(value)), false);
		}
		else if ((name == "expect" || name == "waitfor") && args.size() > 2)
		{
			const std::string& wanted = args[2];
			const json::Value* v = _channels->fields().value(arg);
			// Numbers and booleans compare by value, anything else by its text
			const std::string found = !v ? "missing" : v->type == json::Value::String ? v->string : json::dump(*v, false);
			bool ok = v && found == wanted;
			if (v && (v->type == json::Value::Number || v->type == json::Value::Bool))
			{
				char* end = nullptr;
				double number = std::strtod(wanted.c_str(), &end);
				bool parsed = end != wanted.c_str() && *end == '\0';
				if (wanted == "true" || wanted == "false")
					number = wanted == "true", parsed = true;
				const double current = v->type == json::Value::Bool ? v->boolean : v->number;
				ok = parsed && std::abs(current - number) <= 1e-9 * std::max(1.0, std::abs(number));
			}
			if (!ok && name == "waitfor")
			{
				if (_wait_frames == 0)								// first try: arm the time limit
					_wait_frames = std::max(1, args.size() > 3 ? std::atoi(args[3].c_str()) : 600);
				else
					_wait_frames--;
				if (_wait_frames > 0)
					return true;
			}
			_wait_frames = 0;
			if (!ok)
				_command_error = "check failed: " + arg + " is " + found + ", expected " + wanted;
		}
		else if (name == "channels" && !arg.empty())
		{
			// Appends the value of every channel to the file, sorted by name; the constants are left out
			std::ofstream out(arg, std::ios::binary | std::ios::app);
			out << "[" << (args.size() > 2 ? args[2] : std::string()) << "]\n";
			for (const std::string& channel : _channels->fields().names())
				if (const json::Value* v = _channels->fields().value(channel); v && !model::Fields::constant(channel))
					out << channel << "=" << json::dump(*v, false) << "\n";
			if (!out)
				std::printf("cannot write %s\n", arg.c_str());
		}
		else if (name == "algorithm" && args.size() > 3)
		{
			const int s = std::atoi(arg.c_str()) - 1, k = std::atoi(args[2].c_str()) - 1;
			if (s < 0 || s >= (int)_presentation.slides.size() || k < 0 || k >= (int)_presentation.slides[s].widgets.size())
				return std::printf("no widget %s %s\n", arg.c_str(), args[2].c_str()), true;
			model::Widget& w = *_presentation.slides[s].widgets[k];
			if (w.type() == model::WidgetType::Algorithm && (args[3] == "reset" || args[3] == "step" || args[3] == "run"))
				_simulation->command(_presentation, s, static_cast<model::AlgorithmWidget&>(w), args[3].c_str());
		}
		else if (name == "dump")
		{
			std::printf("%s\n", json::dump(_presentation.to_json()).c_str());
			std::fflush(stdout);
		}
		else
			return false;
		return true;
	}
}
