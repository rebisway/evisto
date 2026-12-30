// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "settings/preferences.h"
#include "common/json.h"
#include "model/widget.h"
#include "imgui_app_platform.h"
#include <algorithm>
#include <ctime>

namespace platform = imgui_app::platform;

namespace ui
{	bool Preferences::load(const std::string& path)
	{
		std::string text;
		json::Value root;
		if (!platform::read_text(path, text) || !json::parse(text, root) || root.type != json::Value::Object)
			return false;
		language = root.str("language");
		ui_font_size = (float)std::clamp(root.num("ui_font_size", ui_font_size), 10.0, 40.0);
		background = model::color_from_text(root.str("background"), background);
		animation_duration = std::clamp(root.num("animation_duration", animation_duration), 0.0, 5.0);
		zoom_step = std::clamp(root.num("zoom_step", zoom_step), 1.01, 3.0);
		zoom_boost = std::clamp(root.num("zoom_boost", zoom_boost), 1.0, 20.0);
		slide_click_threshold = std::clamp(root.num("slide_click_threshold", slide_click_threshold), 0.0, 10000.0);
		vote_port = (int)std::clamp(root.num("vote_port", vote_port), 1024.0, 65535.0);
		brokers.clear();
		for (const auto& [name, b] : root.get("brokers").members)
			brokers[name] = { b.str("user"), b.str("password") };
		frame_margin = std::clamp(root.num("frame_margin", frame_margin), 0.0, 0.4);
		png_width = (int)std::clamp(root.num("png_width", png_width), 320.0, 7680.0);
		playback_loop = root.flag("playback_loop", playback_loop);
		playback_pointer = root.flag("playback_pointer", playback_pointer);
		record_voice = root.flag("record_voice", record_voice);
		audio_buffer = std::clamp((int)root.num("audio_buffer", audio_buffer), 0, 200);
		movie_height = std::clamp((int)root.num("movie_height", movie_height), 240, 2160);
		movie_fps = std::clamp((int)root.num("movie_fps", movie_fps), 10, 60);
		movie_vertical = root.flag("movie_vertical", movie_vertical);
		movie_margins = root.flag("movie_margins", movie_margins);
		movie_auto = root.flag("movie_auto", movie_auto);
		movie_music = root.str("movie_music");
		microphone = root.str("microphone");
		camera = root.str("camera");
		graphics_card = root.str("graphics_card");
		camera_auto = root.flag("camera_auto", camera_auto);
		pointer_delay = std::clamp(root.num("pointer_delay", pointer_delay), 0.0, 60.0);
		snap_guides = root.flag("snap_guides", snap_guides);
		wire_flow = root.flag("wire_flow", wire_flow);
		grid_step = (float)std::clamp(root.num("grid_step", grid_step), 0.0, 1000.0);
		thumbnail_size = std::clamp(root.num("thumbnail_size", thumbnail_size), 0.0, 300.0);
		presenter_screen = root.flag("presenter_screen", presenter_screen);
		presenter_keys = root.flag("presenter_keys", presenter_keys);
		presenter_timer = root.flag("presenter_timer", presenter_timer);
		presenter_next = root.flag("presenter_next", presenter_next);
		presenter_notes = root.flag("presenter_notes", presenter_notes);
		presenter_split = std::clamp((float)root.num("presenter_split", presenter_split), 0.3f, 0.8f);
		presenter_notes_size = std::clamp((float)root.num("presenter_notes_size", presenter_notes_size), 1.0f, 3.0f);
		show_comments = root.flag("show_comments", show_comments);
		show_done_comments = root.flag("show_done_comments", show_done_comments);
		author = root.str("author");
		theme = std::clamp((int)root.num("theme", root.flag("light_theme") ? 2.0 : 0.0), 0, 2);	// light_theme: before version 3
		show_toolbar = root.flag("show_toolbar", show_toolbar);
		show_wires = model::wire_mode_from_json(root.get("show_wires"), show_wires);
		wire_fade_ms = std::clamp(root.num("wire_fade_ms", wire_fade_ms), 10.0, 10000.0);
		welcome_done = root.flag("welcome_done", welcome_done);
		reopen_last = root.flag("reopen_last", reopen_last);
		splash = root.flag("splash", splash);
		check_updates = root.flag("check_updates", check_updates);
		remote_control = root.flag("remote_control", remote_control);
		script_mode = std::clamp((int)root.num("script_mode", script_mode), 0, 2);
		log_docked = root.flag("log_docked", log_docked);
		log_height = (float)root.num("log_height", log_height);
		channels_docked = root.flag("channels_docked", channels_docked);
		wire_style = std::clamp((int)root.num("wire_style", wire_style), 0, 3);
		wire_labels = root.flag("wire_labels", wire_labels);
		panel_text = std::clamp(root.num("panel_text", panel_text), 50.0, 150.0);
		widget_docked = root.flag("widget_docked", widget_docked);
		widget_width = (float)root.num("widget_width", widget_width);
		auto read_sections = [&](const char* key, PropertySections& sections) {
			const json::Value& v = root.get(key);
			sections.placement = v.flag("placement", sections.placement);
			sections.behavior = v.flag("behavior", sections.behavior);
			sections.parameters = v.flag("parameters", sections.parameters);
		};
		read_sections("widget_sections", widget_sections);
		read_sections("slide_sections", slide_sections);
		read_sections("presentation_sections", presentation_sections);
		spell_check = root.flag("spell_check", spell_check);
		grammar_check = root.flag("grammar_check", grammar_check);
		grammar_ignored = root.str("grammar_ignored");
		const json::Value& place = root.get("window");
		window = WindowPlacement();
		if (place.type == json::Value::Object)
			window = { (int)place.num("x"), (int)place.num("y"), (int)place.num("width"), (int)place.num("height"), place.flag("maximized") };
		for (auto [key, list] : { std::pair("widget_favorites", &widget_favorites), std::pair("widget_recent", &widget_recent) })
		{
			list->clear();
			for (const json::Value& v : root.get(key).items)
				if (v.type == json::Value::String)
					list->push_back(v.string);
		}
		recent.clear();
		for (const json::Value& r : root.get("recent").items)
			if (r.type == json::Value::String && (int)recent.size() < max_recent)
				recent.push_back(r.string);
		last_document = root.str("last_document", recent.empty() ? std::string() : recent.front());
		trusted_scripts.clear();
		for (const json::Value& t : root.get("trusted_scripts").items)
			if (t.type == json::Value::Object && t.str("hash").size() == 64)
				trusted_scripts.push_back({ t.str("hash"), t.str("title"), t.str("date") });
		writable_files.clear();
		for (const json::Value& f : root.get("writable_files").items)
			writable_files.push_back(f.string);
		data_sources.clear();
		for (const json::Value& s : root.get("data_sources").items)
			data_sources.push_back({ s.str("file"), s.str("source") });
		return true;
	}

	bool Preferences::save(const std::string& path) const
	{
		json::Value r = json::Value::array();
		for (const std::string& folder : recent)
			r.add(json::Value::of(folder));
		json::Value trusted = json::Value::array();
		for (const TrustedScripts& t : trusted_scripts)
		{
			json::Value item = json::Value::object();
			item.set("hash", t.hash).set("title", t.title).set("date", t.date);
			trusted.add(std::move(item));
		}
		json::Value broker_list = json::Value::object();
		for (const auto& [name, b] : brokers)
			if (!b.user.empty() || !b.password.empty())
				broker_list.set(name, json::Value::object().set("user", b.user).set("password", b.password));
		json::Value root = json::Value::object();
		root.set("brokers", std::move(broker_list));
		auto write_sections = [&](const char* key, const PropertySections& sections) {
			root.set(key, json::Value::object().set("placement", sections.placement).set("behavior", sections.behavior).set("parameters", sections.parameters));
		};
		write_sections("widget_sections", widget_sections);
		write_sections("slide_sections", slide_sections);
		write_sections("presentation_sections", presentation_sections);
		root.set("language", language).set("ui_font_size", ui_font_size).set("background", model::color_to_text(background))
			.set("animation_duration", animation_duration).set("zoom_step", zoom_step).set("zoom_boost", zoom_boost)
			.set("slide_click_threshold", slide_click_threshold).set("vote_port", vote_port).set("frame_margin", frame_margin).set("png_width", png_width)
			.set("playback_loop", playback_loop).set("playback_pointer", playback_pointer)
			.set("movie_height", movie_height).set("movie_fps", movie_fps).set("movie_vertical", movie_vertical).set("movie_margins", movie_margins).set("movie_auto", movie_auto).set("movie_music", movie_music).set("record_voice", record_voice).set("audio_buffer", audio_buffer).set("microphone", microphone).set("camera", camera).set("graphics_card", graphics_card).set("camera_auto", camera_auto)
			.set("pointer_delay", pointer_delay).set("snap_guides", snap_guides).set("wire_flow", wire_flow).set("grid_step", grid_step).set("thumbnail_size", thumbnail_size)
			.set("presenter_screen", presenter_screen).set("presenter_keys", presenter_keys).set("presenter_timer", presenter_timer).set("presenter_next", presenter_next).set("presenter_notes", presenter_notes).set("presenter_split", presenter_split).set("presenter_notes_size", presenter_notes_size).set("show_comments", show_comments).set("show_done_comments", show_done_comments).set("author", author).set("theme", theme).set("show_toolbar", show_toolbar).set("show_wires", model::wire_mode_json(show_wires)).set("wire_fade_ms", wire_fade_ms).set("welcome_done", welcome_done).set("reopen_last", reopen_last).set("splash", splash).set("check_updates", check_updates).set("remote_control", remote_control).set("script_mode", script_mode).set("log_docked", log_docked).set("log_height", log_height).set("channels_docked", channels_docked).set("panel_text", panel_text).set("wire_style", wire_style).set("wire_labels", wire_labels).set("widget_docked", widget_docked).set("widget_width", widget_width).set("spell_check", spell_check).set("grammar_check", grammar_check)
			.set("grammar_ignored", grammar_ignored).set("recent", std::move(r)).set("last_document", last_document)
			.set("trusted_scripts", std::move(trusted));
		for (auto [key, list] : { std::pair("widget_favorites", &widget_favorites), std::pair("widget_recent", &widget_recent) })
		{
			json::Value values = json::Value::array();
			for (const std::string& v : *list)
				values.add(json::Value::of(v));
			root.set(key, std::move(values));
		}
		if (window.width > 0)
			root.set("window", json::Value::object().set("x", window.x).set("y", window.y).set("width", window.width)
				.set("height", window.height).set("maximized", window.maximized));
		json::Value sources = json::Value::array();
		for (const auto& [file, source] : data_sources)
			sources.add(json::Value::object().set("file", file).set("source", source));
		root.set("data_sources", std::move(sources));
		json::Value writable = json::Value::array();
		for (const std::string& file : writable_files)
			writable.add(json::Value::of(file));
		root.set("writable_files", std::move(writable));
		return platform::write_text(path, json::dump(root) + "\n");
	}

	bool Preferences::trusts(const std::string& hash) const
	{
		return std::any_of(trusted_scripts.begin(), trusted_scripts.end(), [&](const TrustedScripts& t) { return t.hash == hash; });
	}

	// Remembers a script accepted by the user, by the hash of its code
	void Preferences::trust(const std::string& hash, const std::string& title)
	{
		if (trusts(hash))
			return;
		const std::time_t now = std::time(nullptr);
		char date[16];
		std::strftime(date, sizeof(date), "%Y-%m-%d", std::localtime(&now));
		trusted_scripts.push_back({ hash, title, date });
	}

	void Preferences::remember_source(const std::string& key, const std::string& path)
	{
		data_sources.erase(std::remove_if(data_sources.begin(), data_sources.end(), [&](const auto& s) { return s.first == key; }), data_sources.end());
		data_sources.insert(data_sources.begin(), { key, path });
		if ((int)data_sources.size() > max_sources)
			data_sources.resize(max_sources);
	}

	std::string Preferences::source_of(const std::string& key) const
	{
		for (const auto& [file, source] : data_sources)
			if (file == key)
				return source;
		return "";
	}

	void Preferences::add_recent(const std::string& folder)
	{
		last_document = folder;
		recent.erase(std::remove(recent.begin(), recent.end(), folder), recent.end());
		recent.insert(recent.begin(), folder);
		if ((int)recent.size() > max_recent)
			recent.resize(max_recent);
	}

}
