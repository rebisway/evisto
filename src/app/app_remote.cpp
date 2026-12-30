// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Remote control: what an assistant or another program of the user asks through the local channel (remote/), described in
// remote/tools.cpp. Every change of the slides goes through the JSON of the presentation and is one step of the history.

#include "app/app.h"
#include "editor/canvas_editor.h"
#include "editor/inline_editor.h"
#include "app/slide_model.h"
#include "model/recording.h"
#include "remote/channel.h"
#include "script/pyscript.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "app/link_manager.h"
#include "app/camera_controller.h"
#include "app/export_manager.h"
#include "app/recording_manager.h"
#include "app/script_manager.h"
#include "app/presentation_player.h"
#include "editor/editor.h"
#include "app/history_manager.h"
#include "app/runtime/channel_manager.h"
#include "model/theme.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iterator>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"
#include <cctype>

namespace platform = imgui_app::platform;

namespace ui
{
	using json::Value;

	const std::vector<std::string>& template_folders();	// app.cpp
	// Picture of the window being drawn, rows from the top (app_export.cpp)
	bool read_window(std::vector<uint8_t>& rgba, int& width, int& height);

	static constexpr double retry_period = 2.0;			// seconds before listening is tried again (another window does)
	static constexpr double settle_time = 6.0;			// seconds a screenshot waits at most for the view to stop
	static constexpr int shot_width = 1280;				// pixels, at most
	static constexpr int page_size = 1000;				// pixels, side of the picture of a slide

	// ---- JSON ----

	static void put(Value& object, const std::string& key, const Value& value)
	{
		for (auto& m : object.members)
			if (m.first == key)
			{
				m.second = value;
				return;
			}
		object.set(key, value);
	}

	static void remove(Value& object, const std::string& key)
	{
		object.members.erase(std::remove_if(object.members.begin(), object.members.end(), [&](const auto& m) { return m.first == key; }), object.members.end());
	}

	// The members given replace those of `object`; null removes one, an object inside is merged in its turn
	static void merge(Value& object, const Value& changes)
	{
		for (const auto& [key, value] : changes.members)
		{
			const Value& old = object.get(key.c_str());
			if (value.type == Value::Null)
				remove(object, key);
			else if (value.type == Value::Object && old.type == Value::Object)
			{
				Value inner = old;
				merge(inner, value);
				put(object, key, inner);
			}
			else
				put(object, key, value);
		}
	}

	static Value* member(Value& object, const char* key)
	{
		for (auto& m : object.members)
			if (m.first == key)
				return &m.second;
		return nullptr;
	}

	static std::string base64(const std::vector<uint8_t>& data)
	{
		static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string out;
		out.reserve((data.size() + 2) / 3 * 4);
		for (size_t i = 0; i < data.size(); i += 3)
		{
			const size_t left = data.size() - i;
			const uint32_t v = data[i] << 16 | (left > 1 ? data[i + 1] << 8 : 0) | (left > 2 ? data[i + 2] : 0);
			out += digits[v >> 18 & 63];
			out += digits[v >> 12 & 63];
			out += left > 1 ? digits[v >> 6 & 63] : '=';
			out += left > 2 ? digits[v & 63] : '=';
		}
		return out;
	}

	// PNG of an image in RGBA, halved until it is not wider than `shot_width`
	static std::string encoded(std::vector<uint8_t> rgba, int width, int height)
	{
		while (width > shot_width)
		{
			const int w = width / 2, h = height / 2;
			std::vector<uint8_t> half((size_t)w * h * 4);
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
					for (int c = 0; c < 4; c++)
					{
						const uint8_t* p = rgba.data() + ((size_t)y * 2 * width + x * 2) * 4 + c;
						half[((size_t)y * w + x) * 4 + c] = (uint8_t)((p[0] + p[4] + p[(size_t)width * 4] + p[(size_t)width * 4 + 4] + 2) / 4);
					}
			rgba.swap(half);
			width = w, height = h;
		}
		for (size_t i = 3; i < rgba.size(); i += 4)
			rgba[i] = 255;
		std::vector<uint8_t> png;
		stbi_write_png_to_func([](void* context, void* data, int size) {
			auto& out = *(std::vector<uint8_t>*)context;
			out.insert(out.end(), (uint8_t*)data, (uint8_t*)data + size);
		}, &png, width, height, 4, rgba.data(), width * 4);
		return base64(png);
	}

	// ---- What is asked ----

	// A request that cannot be done, with the reason for the one who asks
	struct Refusal
	{
		std::string text;
	};

	static std::string number(int n)
	{
		return std::to_string(n);
	}

	static bool is_color(const std::string& text)
	{
		return model::color_from_text(text, 1) == model::color_from_text(text, 2);
	}

	// Compares what was given with what was understood: what Evisto ignores would otherwise pass for done
	static void compare(const Value& given, const Value& kept, const std::string& where, std::string& notes)
	{
		// written only when they differ from their default
		static const char* const optional[] = { "angle", "transition", "highlight", "link", "target", "tooltip", "focus", "visible_if", "visible", "enabled", "enabled_if", "shown", "locked", "layer", "hidden_layers", "locked_layers", "join", "computed", "filter", "anchors", "apps", "app_mode", "languages", "translations", "icon", "file_mode", "trigger", "flowchart", "chrome", "commands", "center", "loop", "autostart", "full_script", "level", "scale", "opens", "tree_across",
			"id", "group", "style", "text", "text_size", "text_color", "background", "tint", "points", "breaks", "closed", "smooth", "head_start",
			"head_end", "head_size", "route", "from", "to", "x", "y", "separator", "decimal", "title", "x_title", "y_title", "range", "widgets", "script_data", "device", "meta", "still", "gravity", "closed" };
		for (const auto& [key, value] : given.members)
		{
			const Value& k = kept.get(key.c_str());
			if (value.type == Value::String && value.string.size() > 0 && value.string[0] == '#' && key != "markdown" && key != "text" && key != "code"
				&& key != "title" && key != "notes" && key != "tooltip" && !is_color(value.string))
				notes += "\n- " + where + ": " + key + " is not a colour such as \"#FFC84A\"";
			else if (k.type == Value::Null)
			{
				if (std::none_of(std::begin(optional), std::end(optional), [&](const char* o) { return key == o; }))
					notes += "\n- " + where + ": unknown member \"" + key + "\", ignored";
			}
			else if (value.type != k.type && value.type != Value::Null)
				notes += "\n- " + where + ": " + key + " has the wrong type, ignored";
			else if (value.type == Value::String && value.string != k.string && value.string[0] != '#')
				notes += "\n- " + where + ": " + key + " cannot be \"" + value.string + "\", \"" + k.string + "\" is used";
		}
	}

	// Checks the widgets of a slide given from outside, before they enter the presentation
	static void check_slide(const Value& slide, const std::string& where, float side, std::string& notes)
	{
		if (slide.type != Value::Object)
			throw Refusal{ where + " must be an object" };
		compare(slide, model::Slide::from_json(slide).to_json(), where, notes);
		int n = 0;
		for (const Value& w : slide.get("widgets").items)
		{
			const std::string name = where + ", widget " + number(++n);
			if (w.type != Value::Object)
				throw Refusal{ name + " must be an object" };
			const auto widget = model::Widget::from_json(w);
			if (!widget)
				throw Refusal{ name + ": unknown type \"" + w.str("type") + "\" (text, shape, code, image, drawing, media, data, form, qr, camera or script)" };
			const Value kept = widget->to_json();
			compare(w, kept, name, notes);
			// the files of the presentation only
			const std::string file = w.str("file");
			if (!file.empty() && (file.rfind("assets/", 0) != 0 || file.find("..") != std::string::npos))
				throw Refusal{ name + ": the file must come from add_file and look like \"assets/photo.png\"" };
			const model::Rect& f = widget->frame;
			if (!(f.w > 0.0f) || !(f.h > 0.0f))
				throw Refusal{ name + ": the frame needs a width and a height" };
			if (f.x < -1.0f || f.y < -1.0f || f.x + f.w > side + 1.0f || f.y + f.h > side + 1.0f)
				notes += "\n- " + name + ": its frame goes out of the slide (0 to " + number((int)side) + ")";
		}
	}

	static std::string absolute(const std::string& path)
	{
		const std::filesystem::path p(std::u8string(path.begin(), path.end()));
		if (!p.is_absolute())
			throw Refusal{ "the path must be absolute" };
		return path;
	}

	static std::string lower_extension(const std::string& path)
	{
		const std::string name = platform::file_name(path);
		const size_t dot = name.rfind('.');
		std::string ext = dot == std::string::npos ? "" : name.substr(dot + 1);
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return ext;
	}

	// ---- The requests ----

	void App::remote_frame()
	{
		const double now = ImGui::GetTime();
		if (_prefs.remote_control != _remote->running() && now >= _remote_retry)
		{
			_remote_retry = now + retry_period;
			if (!_prefs.remote_control)
				_remote->stop();
			else if (_remote->start())
				Logger::log("Remote control: listening");
		}
		if (remote_shot())
			return;
		std::string text;
		if (!_remote->take(text))
			return;
		Value request;
		if (!json::parse_all(text, request) || request.type != Value::Object)
		{
			remote_answer("invalid request", true);
			return;
		}
		const std::string tool = request.str("tool");
		if (tool != "set_data" && tool != "get_data")
			Logger::log("Remote control: " + tool);
		try
		{
			const std::string answer = remote_tool(tool, request.get("arguments"));
			if (!_shot.wanted)
				remote_answer(answer, false);
		}
		catch (const Refusal& refusal)
		{
			remote_answer(refusal.text, true);
		}
	}

	void App::remote_answer(const std::string& text, bool error, const std::string& image)
	{
		Value answer = Value::object().set("text", text).set("error", error);
		if (!image.empty())
			answer.set("image", image);
		_remote->answer(json::dump(answer, false));
	}

	// The picture asked: taken when the view has stopped, at the end of the drawing of a frame, sent at the next one.
	// True while it is under way.
	bool App::remote_shot()
	{
		if (!_shot.wanted)
			return false;
		if (!_shot.pixels.empty())
		{
			remote_answer("", false, encoded(std::move(_shot.pixels), _shot.width, _shot.height));
			_shot = RemoteShot();
			return true;
		}
		if (_shot.page)
		{
			const int slide = _shot.slide, widget = _shot.widget;
			const bool there = slide < (int)_presentation.slides.size() && slide < (int)_layout.centers.size()
				&& (widget < 0 || widget < (int)_presentation.slides[slide].widgets.size());
			if (there && _shot.settle < page_settle && page_windows(slide, widget, _shot.width, _shot.height))
				_shot.settle++;
			else if (!there || !render_page(slide, widget, _shot.width, _shot.height, _shot.pixels))
			{
				remote_answer("the slide cannot be drawn", true);
				_shot = RemoteShot();
			}
			return true;
		}
		const bool moving = _camera.animating() || _player->transition().kind != model::Transition::Fly || _player->opening().kind != model::Opening::None || _camera_controller->fit_pending;
		if ((moving || --_shot.frames > 0) && ImGui::GetTime() < _shot.limit)
			return true;
		if (_shot.asked)
		{
			if (ImGui::GetTime() > _shot.limit + 1.0)
			{
				remote_answer("the window cannot be captured: it may be minimized", true);
				_shot = RemoteShot();
			}
			return true;
		}
		_shot.asked = true;
		return true;
	}

	// Called by frame() once the interface is built
	void App::remote_capture()
	{
		if (!_shot.wanted || !_shot.asked || !_shot.pixels.empty())
			return;
		// the foreground is drawn last: the picture has everything
		ImGui::GetForegroundDrawList()->AddCallback([](const ImDrawList*, const ImDrawCmd* cmd) {
			RemoteShot& shot = *(RemoteShot*)cmd->UserCallbackData;
			if (!read_window(shot.pixels, shot.width, shot.height))
				shot.pixels.clear();
		}, &_shot);
	}

	std::vector<std::string> App::script_codes() const { return _script_manager->script_codes(_presentation); }

	// The scripts written from outside wait for a review, also when an undo brings them back
	void App::hold_unreviewed_scripts() { _script_manager->hold_unreviewed_scripts(_presentation, _prefs); }

	// Takes the new state of the presentation, as one step of the history. The widgets that did not change are kept as they
	// are: their scripts go on, their videos too.
	void App::remote_apply(const Value& root)
	{
		if (_history->changed())
			commit();
		const std::vector<std::string> codes = script_codes();
		std::vector<std::pair<std::string, std::unique_ptr<model::Widget>>> former;
		for (model::Slide& slide : _presentation.slides)
			for (auto& w : slide.widgets)
			{
				std::string text = json::dump(w->to_json(), false);
				former.emplace_back(std::move(text), std::move(w));
			}
		const std::string data = _presentation.script_data;
		_presentation.read(root);
		_presentation.script_data = data;
		for (model::Slide& slide : _presentation.slides)
			for (auto& w : slide.widgets)
			{
				const std::string text = json::dump(w->to_json(), false);
				const auto it = std::find_if(former.begin(), former.end(), [&](const auto& f) { return f.second && f.first == text; });
				if (it != former.end())
					w = std::move(it->second);
			}
		bool media = false;
		for (const auto& f : former)
			if (f.second)
			{
				pyscript::forget(f.second.get());
				media |= f.second->type() == model::WidgetType::Media;
			}
		if (media)
			media_clear();
		_script_manager->step_key = nullptr;
		_canvas->release();
		_editor->clear_secondary();
		if (_slide >= (int)_presentation.slides.size())
			_slide = _widget = -1;
		else if (_slide >= 0 && _widget >= (int)_presentation.slides[_slide].widgets.size())
			_widget = -1;
		if (_overview_shown || _slide < 0)
			_camera_controller->fit_pending = true;
		touch();
		commit();
		for (const std::string& code : script_codes())
			if (std::find(codes.begin(), codes.end(), code) == codes.end())
				_script_manager->unreviewed.insert(code);
		hold_unreviewed_scripts();
		// a command added to a link is confirmed again, even if the user trusted the links that were there
		_link_manager->links_trusted = _link_manager->trust_choice = false;
	}

	std::string App::remote_tool(const std::string& tool, const Value& a)
	{
		Value root;
		std::string notes;
		const float side = _presentation.slide_diameter;
		const int count = (int)_presentation.slides.size();
		if (_export_manager->movie)
			throw Refusal{ "a video is being written: try again later" };

		auto editable = [&] {
			if (_recording_manager->playback.playing || _recording_manager->recording_now)
				throw Refusal{ "a talk is being recorded or played: wait for its end" };
			if (_export_manager->job)
				throw Refusal{ "a PDF is being written: try again in a moment" };
			if ((_editing && _inline_editor->is_open()) || _canvas->grabbing())
				throw Refusal{ "the user is changing a slide right now: try again in a moment" };
			root = _presentation.to_json();
		};
		// index from 0 of a slide, of a widget
		auto slide_of = [&](const char* key = "slide") {
			const int n = (int)a.num(key, 0.0);
			if (n < 1 || n > count)
				throw Refusal{ count ? "there is no slide " + number(n) + ": 1 to " + number(count) : "the presentation has no slide" };
			return n - 1;
		};
		auto widget_of = [&](int slide) {
			const int n = (int)a.num("widget", 0.0), widgets = (int)_presentation.slides[slide].widgets.size();
			if (n < 1 || n > widgets)
				throw Refusal{ "slide " + number(slide + 1) + " has " + number(widgets) + " widgets, not " + number(n) };
			return n - 1;
		};
		auto unlocked = [&](int slide, int widget) {
			if (is_locked(slide, widget))
				throw Refusal{ "the user locked it" };
		};
		auto position = [&](int size) {
			return a.get("position").type == Value::Number ? std::clamp((int)a.num("position"), 1, size + 1) - 1 : size;
		};
		auto slides = [&]() -> std::vector<Value>& { return member(root, "slides")->items; };
		auto widgets = [&](int slide) -> std::vector<Value>& { return member(slides()[slide], "widgets")->items; };
		auto object = [&](const char* key) -> const Value& {
			const Value& v = a.get(key);
			if (v.type != Value::Object)
				throw Refusal{ std::string(key) + " must be an object" };
			return v;
		};
		auto settings = [&](const Value& given) {
			for (const auto& [key, value] : given.members)
				if (key == "slides" || key == "script_data" || key == "background_image")
					throw Refusal{ key + " is not a setting that can be changed here" };
			// a theme recolours the whole presentation, as in its properties
			if (const Value& theme = given.get("theme"); theme.type == Value::String)
			{
				model::Presentation themed;
				themed.read(root);
				model::apply_theme(themed, model::theme_named(theme.string));
				root = themed.to_json();
			}
			merge(root, given);
			model::Presentation check;
			check.read(root);
			compare(given, check.to_json(), "settings", notes);
		};
		auto done = [&](const std::string& text) {
			return text + (notes.empty() ? "" : "\nTo check:" + notes) + (_script_manager->scripts_allowed ? "" : "\nThe scripts wait for the user to review and allow them in Evisto.");
		};
		auto saved_first = [&] {
			keep_script_data(true);
			if (_modified)
				throw Refusal{ "the open presentation has unsaved changes: ask the user, or save it with save_presentation" };
		};
		auto save_at = [&](std::string path) {
			absolute(path);
			if (lower_extension(path) != "evo")
				path += ".evo";
			if (path != document() && platform::exists(path))
				throw Refusal{ path + " exists already: choose another name" };
			if (!platform::is_directory(platform::parent_path(path)))
				throw Refusal{ "the folder " + platform::parent_path(path) + " does not exist" };
			if (!save_to(path))
				throw Refusal{ "cannot write " + path };
		};

		if (tool == "get_presentation")
		{
			root = _presentation.to_json();
			remove(root, "script_data");
			Value list = Value::array();
			int n = 0;
			for (const model::Slide& s : _presentation.slides)
			{
				Value shown = Value::object();
				shown.set("slide", ++n).set("title", s.title).set("has_notes", !s.notes.empty());
				if (!s.visible)
					shown.set("visible", false);
				if (s.locked)
					shown.set("locked", true);
				Value names = Value::array();
				for (const auto& w : s.widgets)
					names.add(Value::of(widget_label(*w)));
				list.add(shown.set("widgets", std::move(names)));
			}
			put(root, "slides", list);
			Value state = Value::object();
			state.set("file", document()).set("unsaved_changes", _modified).set("mode", _presenting ? "presenting" : _editing ? "creation" : "reading")
				.set("current_slide", _overview_shown ? 0 : _slide + 1).set("current_widget", _widget + 1)
				.set("scripts", script_count() == 0 ? "none" : _script_manager->scripts_allowed ? "allowed" : "waiting for the review of the user").set("recorded_talk", !_recording_manager->recording.empty());
			return json::dump(Value::object().set("state", std::move(state)).set("presentation", std::move(root)));
		}
		if (tool == "get_slide")
			return json::dump(_presentation.slides[slide_of()].to_json());
		if (tool == "new_presentation")
		{
			editable();
			saved_first();
			if (_presenting)
				throw Refusal{ "the user is presenting" };
			const Value given = a.get("settings");
			const std::string path = a.str("path"), wanted = a.str("template");
			std::string folder, names;
			for (const std::string& f : template_folders())
			{
				names += (names.empty() ? "" : ", ") + platform::file_name(f);
				if (platform::file_name(f) == wanted)
					folder = f;
			}
			if (!wanted.empty() && folder.empty())
				throw Refusal{ "no template \"" + wanted + "\": " + names };
			// everything is checked before the open presentation goes
			if (!path.empty() && platform::exists(absolute(path)))
				throw Refusal{ path + " exists already: choose another name" };
			int n = 0;
			const float new_side = (float)given.num("slide_diameter", model::Presentation().slide_diameter);
			for (const Value& s : a.get("slides").items)
				check_slide(s, "slide " + number(++n), new_side, notes);
			if (folder.empty())
				new_presentation();
			else
				new_from_template(folder);
			root = _presentation.to_json();
			if (!a.str("title").empty())
				put(root, "title", Value::of(a.str("title")));
			settings(given);
			if (!a.get("slides").items.empty())
				slides() = a.get("slides").items;
			remote_apply(root);
			if (!path.empty())
				save_at(path);
			return done("New presentation with " + number((int)_presentation.slides.size()) + " slides" + (path.empty() ? ", not saved yet" : ", saved in " + document()));
		}
		if (tool == "open_presentation")
		{
			editable();
			saved_first();
			if (_presenting)
				throw Refusal{ "the user is presenting" };
			const std::string path = absolute(a.str("path"));
			if (!can_open(path) || !open(path))
				throw Refusal{ "cannot open " + path };
			if (a.get("slide").type == Value::Number && !_presentation.slides.empty())
				_link_manager->arrive_slide = std::clamp((int)a.num("slide"), 1, (int)_presentation.slides.size()) - 1;
			return done("Opened, " + number((int)_presentation.slides.size()) + " slides");
		}
		if (tool == "save_presentation")
		{
			editable();
			const std::string path = a.str("path", document());
			if (path.empty())
				throw Refusal{ "the presentation was never saved: give a path" };
			if (path != document())
				save_at(path);
			else if (!save_to(path))
				throw Refusal{ "cannot write " + path };
			return "Saved in " + document();
		}
		if (tool == "set_presentation")
		{
			editable();
			settings(object("settings"));
			remote_apply(root);
			return done("Done");
		}
		if (tool == "add_slides")
		{
			editable();
			const std::vector<Value>& added = a.get("slides").items;
			if (added.empty())
				throw Refusal{ "slides must be a list of slides" };
			const int at = position(count);
			int n = at;
			for (const Value& s : added)
				check_slide(s, "slide " + number(++n), side, notes);
			slides().insert(slides().begin() + at, added.begin(), added.end());
			remote_apply(root);
			return done("Slides " + number(at + 1) + " to " + number(at + (int)added.size()) + " added");
		}
		if (tool == "update_slide")
		{
			editable();
			const int s = slide_of();
			unlocked(s, -1);
			const Value& changes = object("changes");
			if (changes.get("widgets").type == Value::Array)
				for (int k = 0; k < (int)_presentation.slides[s].widgets.size(); k++)
					unlocked(s, k);
			merge(slides()[s], changes);
			if (!member(slides()[s], "widgets"))
				slides()[s].set("widgets", Value::array());
			check_slide(changes, "slide " + number(s + 1), side, notes);
			remote_apply(root);
			return done("Slide " + number(s + 1) + " changed");
		}
		if (tool == "delete_slide")
		{
			editable();
			const int s = slide_of();
			unlocked(s, -1);
			slides().erase(slides().begin() + s);
			remote_apply(root);
			return "Slide " + number(s + 1) + " deleted; the next ones have a new number";
		}
		if (tool == "move_slide")
		{
			editable();
			const int s = slide_of(), to = slide_of("position");
			Value moved = slides()[s];
			slides().erase(slides().begin() + s);
			slides().insert(slides().begin() + to, std::move(moved));
			remote_apply(root);
			return "Slide " + number(s + 1) + " is now slide " + number(to + 1);
		}
		if (tool == "add_widgets")
		{
			editable();
			const int s = slide_of();
			unlocked(s, -1);
			const std::vector<Value>& added = a.get("widgets").items;
			if (added.empty())
				throw Refusal{ "widgets must be a list of widgets" };
			check_slide(Value::object().set("widgets", a.get("widgets")), "slide " + number(s + 1), side, notes);
			const int at = position((int)widgets(s).size());
			widgets(s).insert(widgets(s).begin() + at, added.begin(), added.end());
			remote_apply(root);
			return done("Widgets " + number(at + 1) + " to " + number(at + (int)added.size()) + " added to slide " + number(s + 1));
		}
		if (tool == "update_widget")
		{
			editable();
			const int s = slide_of(), w = widget_of(s);
			unlocked(s, w);
			const Value& changes = object("changes");
			merge(widgets(s)[w], changes);
			if (changes.get("visible").type == Value::Bool && changes.get("visible_if").type == Value::Null)
				put(widgets(s)[w], "visible_if", Value::of(changes.flag("visible") ? "on" : "off"));
			if (changes.get("enabled").type == Value::Bool && changes.get("enabled_if").type == Value::Null)
				put(widgets(s)[w], "enabled_if", Value::of(changes.flag("enabled") ? "on" : "off"));
			std::string ignored;
			check_slide(Value::object().set("widgets", Value::array().add(widgets(s)[w])), "slide " + number(s + 1), side, ignored);
			compare(changes, model::Widget::from_json(widgets(s)[w])->to_json(), "widget " + number(w + 1), notes);
			remote_apply(root);
			return done("Widget " + number(w + 1) + " of slide " + number(s + 1) + " changed");
		}
		if (tool == "delete_widget")
		{
			editable();
			const int s = slide_of(), w = widget_of(s);
			unlocked(s, w);
			widgets(s).erase(widgets(s).begin() + w);
			remote_apply(root);
			return "Widget deleted; the next ones have a new number";
		}
		if (tool == "redo")
		{
			editable();
			const std::string label = _history->redo_label();
			if (label.empty())
				throw Refusal{ "nothing to redo" };
			redo();
			return "Redone: " + label;
		}
		if (tool == "export")
		{
			editable();
			const std::string format = a.str("format"), path = absolute(a.str("path"));
			if (format != "pdf" && format != "png")
				throw Refusal{ "format must be pdf or png" };
			if (a.str("path").empty())
				throw Refusal{ "give `path`: the .pdf file, or the folder of the images" };
			if (count == 0)
				throw Refusal{ "the presentation has no slide" };
			if (format == "pdf" && !platform::exists(platform::parent_path(path)))
				throw Refusal{ "the folder of " + path + " does not exist" };
			if (format == "pdf")
				export_pdf(path, a.flag("slides_only"));
			else
			{
				platform::make_directories(path);
				export_png(path, a.flag("slides_only"), (int)a.num("width", 0.0));
			}
			return "Started: the " + format + " is written in a few seconds, in " + path;
		}
		if (tool == "slide_models")
		{
			const std::string name = a.str("name");
			if (!name.empty())
				editable();
			load_library();
			std::string list;
			const SlideModel* found = nullptr;
			for (const auto& m : _library)
			{
				list += (list.empty() ? "" : ", ") + m->name;
				if (m->name == name)
					found = m.get();
			}
			if (!found)
			{
				_library.clear();
				if (name.empty())
					return "Models: " + list;
				throw Refusal{ "no model \"" + name + "\"; models: " + list };
			}
			_slide = a.get("after").type == Value::Number ? std::clamp((int)a.num("after"), 0, count) - 1 : count - 1;
			_widget = -1;
			add_from_model(*found);
			_library.clear();
			return "Added as slide " + number(_slide + 1);
		}
		if (tool == "undo")
		{
			editable();
			const std::string label = _history->undo_label();
			if (label.empty())
				throw Refusal{ "nothing to undo" };
			undo();
			return "Undone: " + label;
		}
		if (tool == "add_file")
			return remote_file(a);
		if (tool == "set_data")
			return remote_data(object("values"), a.flag("saved"));
		if (tool == "get_data")
		{
			std::string data, shared;
			if (!pyscript::values(data, shared))
				data = _presentation.script_data, shared = _channels->shared_start();
			Value kept = Value::object(), now = Value::object();
			json::parse(data, kept);
			json::parse(shared, now);
			// every channel as the instruments read it now: controls, blocks, connections, scripts and forms
			Value channels = Value::object();
			for (const std::string& name : _channels->fields().names())
				if (const Value* v = _channels->fields().value(name))
					channels.set(name, *v);
			return json::dump(Value::object().set("saved", std::move(kept)).set("until_closed", std::move(now)).set("channels", std::move(channels)));
		}
		if (tool == "show")
		{
			if (_recording_manager->playback.playing)
				throw Refusal{ "a recorded talk is playing" };
			const std::string to = a.str("to");
			if (to == "overview")
				overview(true);
			else if (to == "next")
				step(1);
			else if (to == "previous")
				step(-1);
			else
			{
				const int s = slide_of();
				go_to(s, a.get("widget").type == Value::Number ? widget_of(s) : -1);
			}
			return "Done";
		}
		if (tool == "present")
		{
			const std::string action = a.str("action");
			if (action != "start" && action != "stop" && action != "play")
				throw Refusal{ "action must be start, stop or play" };
			if (_recording_manager->recording_now)
				throw Refusal{ "the user is recording a talk" };
			if (action == "stop")
				stop_presenting();
			else if (count == 0)
				throw Refusal{ "the presentation has no slide" };
			else if (action == "start")
			{
				// the opening, then the flight to the slide asked
				const int first = a.get("slide").type == Value::Number ? slide_of() : -1;
				start_presenting(true);
				if (first >= 0 && _presenting)
				{
					_link_manager->then_slide = first, _link_manager->then_widget = -1;
					if (_player->opening().kind == model::Opening::None)
						fly_then();
				}
			}
			else if (_recording_manager->recording.empty())
				throw Refusal{ "the presentation has no recorded talk" };
			else
				start_playback();
			return "Done";
		}
		if (tool == "screenshot")
		{
			if (a.get("slide").type != Value::Number)
			{
				_shot = RemoteShot();
				_shot.wanted = true;
				_shot.limit = ImGui::GetTime() + settle_time;
				return "";
			}
			const int s = a.num("slide") == 0.0 ? -1 : slide_of();
			const int w = s >= 0 && a.get("widget").type == Value::Number ? widget_of(s) : -1;
			_shot = RemoteShot();
			_shot.wanted = true;
			_shot.page = true, _shot.slide = s, _shot.widget = w;
			_shot.width = s < 0 ? page_size * 16 / 9 : page_size, _shot.height = page_size;
			return "";
		}
		throw Refusal{ "unknown tool \"" + tool + "\"" };
	}

	std::string App::remote_file(const Value& a)
	{
		if (_presentation.folder().empty())
			throw Refusal{ "save the presentation first, with save_presentation" };
		if (_recording_manager->playback.playing || _recording_manager->recording_now || _export_manager->job)
			throw Refusal{ "try again in a moment" };
		const std::string path = a.str("path"), name = a.str("name");
		std::string result, error;
		if (!path.empty())
		{
			static const char* const kinds[] = { "png", "jpg", "jpeg", "bmp", "gif", "tga", "svg", "dxf", "csv", "tsv", "txt", "mp4", "mov", "avi", "wmv", "mkv",
				"webm", "m4v", "mp3", "wav", "m4a", "aac", "wma", "flac", "ogg" };
			const std::string ext = lower_extension(absolute(path));
			if (std::none_of(std::begin(kinds), std::end(kinds), [&](const char* k) { return ext == k; }))
				throw Refusal{ "not an image, a drawing, a table, a video or a sound: " + path };
			result = _presentation.import_asset(path, error);
			if (result.empty())
				throw Refusal{ error };
		}
		else
		{
			const std::string ext = lower_extension(name);
			if (ext != "csv" && ext != "tsv" && ext != "svg")
				throw Refusal{ "give `path`, or `name` (ending with .csv, .tsv or .svg) and `text`" };
			if (name.find_first_of("\\/:*?\"<>|") != std::string::npos || name[0] == '.')
				throw Refusal{ "`name` is a plain file name" };
			const std::string folder = _presentation.path_of(model::Presentation::assets_folder);
			platform::make_directories(folder);
			result = std::string(model::Presentation::assets_folder) + "/" + name;
			if (platform::exists(_presentation.path_of(result)) && !a.flag("replace"))
				throw Refusal{ result + " exists already: use replace, or another name" };
			if (!platform::write_text(_presentation.path_of(result), a.str("text")))
				throw Refusal{ "cannot write " + result };
			_renderer->clear_drawings();							// read again at the next frame
			_textures.clear();
		}
		_modified = true;
		return result;
	}

	std::string App::remote_data(const Value& values, bool saved)
	{
		if (_recording_manager->playback.playing || _recording_manager->recording_now)
			throw Refusal{ "a talk is being recorded or played: its values are its own" };
		for (const auto& [key, value] : values.members)
			if (model::Fields::constant(key))
				throw Refusal{ "The channel  + key +  is a read-only constant" };
		auto merged = [&](const std::string& text) {
			Value all;
			if (!json::parse(text, all) || all.type != Value::Object)
				all = Value::object();
			for (const auto& [key, value] : values.members)
				if (value.type == Value::Null)
					remove(all, key);
				else
					put(all, key, value);
			return all.members.empty() ? std::string() : json::dump(all, false);
		};
		// a script has run: the dictionaries of Python are the ones in use
		const bool live = _channels->write(values, saved);
		if (saved)
		{
			_presentation.script_data = merged(_presentation.script_data);
			if (!live)
				pyscript::set_data(_presentation.script_data);
			mark_used();
		}
		_channels->invalidate();
		return "Done";
	}
}
