// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "analysis/pygrammar.h"
#include "ui/preferences.h"
#include "ui/fields.h"
#include "common/association.h"
#include "media/camera.h"
#include "media/encoder.h"
#include "remote/mcp.h"
#include "common/i18n.h"
#include "common/json.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "model/widget.h"
#include <algorithm>
#include <ctime>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	bool camera_combo(const char* id, std::string& name, std::vector<std::string>& known, const char* none_label)
	{
		bool changed = false;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (!ImGui::BeginCombo(id, name.empty() ? none_label : name.c_str()))
			return false;
		if (ImGui::IsWindowAppearing())
			known = media::Camera::list();
		if (ImGui::Selectable(none_label, name.empty()) && !name.empty())
			name.clear(), changed = true;
		for (const std::string& k : known)
			if (ImGui::Selectable(k.c_str(), k == name) && k != name)
				name = k, changed = true;
		ImGui::EndCombo();
		return changed;
	}

	bool Preferences::load(const std::string& path)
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
		movie_height = std::clamp((int)root.num("movie_height", movie_height), 240, 2160);
		movie_fps = std::clamp((int)root.num("movie_fps", movie_fps), 10, 60);
		movie_vertical = root.flag("movie_vertical", movie_vertical);
		movie_margins = root.flag("movie_margins", movie_margins);
		movie_auto = root.flag("movie_auto", movie_auto);
		movie_music = root.str("movie_music");
		microphone = root.str("microphone");
		camera = root.str("camera");
		camera_auto = root.flag("camera_auto", camera_auto);
		pointer_delay = std::clamp(root.num("pointer_delay", pointer_delay), 0.0, 60.0);
		snap_guides = root.flag("snap_guides", snap_guides);
		thumbnail_size = std::clamp(root.num("thumbnail_size", thumbnail_size), 0.0, 300.0);
		presenter_screen = root.flag("presenter_screen", presenter_screen);
		presenter_keys = root.flag("presenter_keys", presenter_keys);
		show_comments = root.flag("show_comments", show_comments);
		show_done_comments = root.flag("show_done_comments", show_done_comments);
		author = root.str("author");
		theme = std::clamp((int)root.num("theme", root.flag("light_theme") ? 2.0 : 0.0), 0, 2);	// light_theme: before version 3
		show_toolbar = root.flag("show_toolbar", show_toolbar);
		welcome_done = root.flag("welcome_done", welcome_done);
		reopen_last = root.flag("reopen_last", reopen_last);
		splash = root.flag("splash", splash);
		check_updates = root.flag("check_updates", check_updates);
		remote_control = root.flag("remote_control", remote_control);
		log_docked = root.flag("log_docked", log_docked);
		log_height = (float)root.num("log_height", log_height);
		widget_docked = root.flag("widget_docked", widget_docked);
		widget_width = (float)root.num("widget_width", widget_width);
		spell_check = root.flag("spell_check", spell_check);
		grammar_check = root.flag("grammar_check", grammar_check);
		grammar_ignored = root.str("grammar_ignored");
		const json::Value& place = root.get("window");
		window = Placement();
		if (place.type == json::Value::Object)
			window = { (int)place.num("x"), (int)place.num("y"), (int)place.num("width"), (int)place.num("height"), place.flag("maximized") };
		recent.clear();
		for (const json::Value& r : root.get("recent").items)
			if (r.type == json::Value::String && (int)recent.size() < max_recent)
				recent.push_back(r.string);
		last_document = root.str("last_document", recent.empty() ? std::string() : recent.front());
		trusted_scripts.clear();
		for (const json::Value& t : root.get("trusted_scripts").items)
			if (t.type == json::Value::Object && t.str("hash").size() == 64)
				trusted_scripts.push_back({ t.str("hash"), t.str("title"), t.str("date") });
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
		root.set("language", language).set("ui_font_size", ui_font_size).set("background", model::color_to_text(background))
			.set("animation_duration", animation_duration).set("zoom_step", zoom_step).set("zoom_boost", zoom_boost)
			.set("slide_click_threshold", slide_click_threshold).set("vote_port", vote_port).set("frame_margin", frame_margin).set("png_width", png_width)
			.set("playback_loop", playback_loop).set("playback_pointer", playback_pointer)
			.set("movie_height", movie_height).set("movie_fps", movie_fps).set("movie_vertical", movie_vertical).set("movie_margins", movie_margins).set("movie_auto", movie_auto).set("movie_music", movie_music).set("record_voice", record_voice).set("microphone", microphone).set("camera", camera).set("camera_auto", camera_auto)
			.set("pointer_delay", pointer_delay).set("snap_guides", snap_guides).set("thumbnail_size", thumbnail_size)
			.set("presenter_screen", presenter_screen).set("presenter_keys", presenter_keys).set("show_comments", show_comments).set("show_done_comments", show_done_comments).set("author", author).set("theme", theme).set("show_toolbar", show_toolbar).set("welcome_done", welcome_done).set("reopen_last", reopen_last).set("splash", splash).set("check_updates", check_updates).set("remote_control", remote_control).set("log_docked", log_docked).set("log_height", log_height).set("widget_docked", widget_docked).set("widget_width", widget_width).set("spell_check", spell_check).set("grammar_check", grammar_check)
			.set("grammar_ignored", grammar_ignored).set("recent", std::move(r)).set("last_document", last_document)
			.set("trusted_scripts", std::move(trusted));
		if (window.width > 0)
			root.set("window", json::Value::object().set("x", window.x).set("y", window.y).set("width", window.width)
				.set("height", window.height).set("maximized", window.maximized));
		json::Value sources = json::Value::array();
		for (const auto& [file, source] : data_sources)
			sources.add(json::Value::object().set("file", file).set("source", source));
		root.set("data_sources", std::move(sources));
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

	// Draws the preferences by category; returns true when the caller needs to save them.
	bool preferences_window(Preferences& prefs, bool& open)
	{
		if (!open)
			return false;
		bool changed = false;
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
		// Size the window in font units, within the available screen space.
		const float font = ImGui::GetFontSize();
		const ImVec2 space = ImGui::GetMainViewport()->WorkSize;
		ImGui::SetNextWindowSize(ImVec2(std::min(42.0f * font, space.x), std::min(21.0f * font, space.y)), ImGuiCond_FirstUseEver);
		if (ImGui::Begin((std::string(TR("DLG_PREFERENCES")) + "###preferences").c_str(), &open, ImGuiWindowFlags_NoCollapse))
		{
			// Explain a field when the pointer rests on its control.
			auto tip = [](const char* key) {
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR(key));
			};
			// Keep the translated tab title separate from its stable ID, so a change of language keeps the selected tab.
			auto tab = [&](const char* key, auto fields) {
				if (!ImGui::BeginTabItem((std::string(TR(key)) + "###" + key).c_str()))
					return;
				// Each tab has its own scrolling area and a common two-column form, with room for long labels.
				if (ImGui::BeginChild("##page") && w::begin_form("##prefs", std::min(22.0f * font, ImGui::GetContentRegionAvail().x * 0.58f)))
				{
					fields();
					w::end_form();
				}
				ImGui::EndChild();
				ImGui::EndTabItem();
			};
			// The tab bar scrolls horizontally when the window is too narrow for all the titles.
			if (ImGui::BeginTabBar("##tabs", ImGuiTabBarFlags_FittingPolicyScroll))
			{
				// Interface, startup and file association.
				tab("PREF_TAB_GENERAL", [&]() {
					// language: index -1 is the language of the system
					const auto languages = i18n::languages();
					std::vector<std::string> names;
					int index = -1;
					for (int i = 0; i < (int)languages.size(); i++)
					{
						names.push_back(languages[i].second);
						if (languages[i].first == prefs.language)
							index = i;
					}
					label_row("PREF_LANGUAGE");
					if (w::combo("##language", names, index, TR("PREF_LANGUAGE_SYSTEM")))
					{
						prefs.language = index < 0 ? std::string() : languages[index].first;
						i18n::load(prefs.language);
						changed = true;
					}

					label_row("PREF_THEME");
					const std::vector<std::string> themes = { TR("THEME_DARK"), TR("THEME_MEDIUM"), TR("THEME_LIGHT") };
					changed |= w::combo("##theme", themes, prefs.theme);
					double font_size = prefs.ui_font_size;
					label_row("PREF_UI_FONT_SIZE");
					if (w::number("##ui_font_size", font_size, 0.2f, 10.0, 40.0, "%.0f", "px"))
					{
						prefs.ui_font_size = (float)font_size;
						changed = true;
					}
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("PREF_RESTART_TIP"));

					float color[4] = { (prefs.background >> 24 & 0xFF) / 255.0f, (prefs.background >> 16 & 0xFF) / 255.0f,
						(prefs.background >> 8 & 0xFF) / 255.0f, (prefs.background & 0xFF) / 255.0f };
					label_row("PREF_BACKGROUND");
					if (ImGui::ColorEdit3("##background", color))
					{
						auto byte = [](float v) { return (uint32_t)std::clamp((int)(v * 255.0f + 0.5f), 0, 255); };
						prefs.background = byte(color[0]) << 24 | byte(color[1]) << 16 | byte(color[2]) << 8 | 0xFF;
						changed = true;
					}

					label_row("PREF_REOPEN_LAST");
					changed |= ImGui::Checkbox("##reopen", &prefs.reopen_last);
					label_row("PREF_SPLASH");
					changed |= ImGui::Checkbox("##splash", &prefs.splash);
					label_row("PREF_CHECK_UPDATES");
					changed |= ImGui::Checkbox("##updates", &prefs.check_updates);
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("PREF_CHECK_UPDATES_TIP"));
					if (association::available())
					{
						// read when the window opens: another program may have changed it
						static bool associated = false, failed = false;
						if (ImGui::IsWindowAppearing())
							associated = association::active(), failed = false;
						label_row("PREF_ASSOCIATE");
						if (ImGui::Checkbox("##associate", &associated))
						{
							const bool wanted = associated;
							failed = !association::set(wanted);
							associated = association::active();
							failed |= wanted != associated;
						}
						tip("PREF_ASSOCIATE_TIP");
						if (failed)
						{
							ImGui::SameLine();
							ImGui::TextDisabled("%s", TR("MSG_ASSOCIATE_FAILED"));
						}
					}
				});
				// Editing aids and text correction.
				tab("PREF_TAB_EDITING", [&]() {
					label_row("PREF_SNAP_GUIDES");
					changed |= ImGui::Checkbox("##snap", &prefs.snap_guides);
					tip("PREF_SNAP_GUIDES_TIP");
					label_row("PREF_THUMBNAILS");
					changed |= w::number("##thumbnails", prefs.thumbnail_size, 0.5f, 0.0, 300.0, "%.0f", "px");
					tip("PREF_THUMBNAILS_TIP");
					label_row("PREF_SPELL_CHECK");
					changed |= ImGui::Checkbox("##spell", &prefs.spell_check);
					if (pygrammar::installed())					// the edition with the grammar engine
					{
						label_row("PREF_GRAMMAR_CHECK");
						changed |= ImGui::Checkbox("##grammar", &prefs.grammar_check);
						label_row("PREF_GRAMMAR_IGNORED");
						ImGui::BeginDisabled(prefs.grammar_ignored.empty());
						if (ImGui::Button(TR("BTN_RESTORE_RULES")))
							prefs.grammar_ignored.clear(), changed = true;
						ImGui::EndDisabled();
					}
				});
				// Camera movements, zoom and framing.
				tab("PREF_TAB_NAVIGATION", [&]() {
					label_row("PREF_ANIMATION_DURATION");
					changed |= w::number("##animation", prefs.animation_duration, 0.01f, 0.0, 5.0, "%.2f", "s");
					label_row("PREF_ZOOM_STEP");
					changed |= w::number("##zoom_step", prefs.zoom_step, 0.005f, 1.01, 3.0, "%.2f", "x");
					label_row("PREF_ZOOM_BOOST");
					changed |= w::number("##zoom_boost", prefs.zoom_boost, 0.1f, 1.0, 20.0, "%.1f", "x");
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("PREF_ZOOM_BOOST_TIP"));
					label_row("PREF_SLIDE_CLICK_THRESHOLD");
					changed |= w::number("##threshold", prefs.slide_click_threshold, 1.0f, 0.0, 10000.0, "%.0f", "px");
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", TR("PREF_SLIDE_CLICK_THRESHOLD_TIP"));
					double margin = prefs.frame_margin * 100.0;
					label_row("PREF_FRAME_MARGIN");
					if (w::number("##margin", margin, 0.1f, 0.0, 40.0, "%.0f", "%%"))
					{
						prefs.frame_margin = margin / 100.0;
						changed = true;
					}
				});
				// Presenter screen, replay, pointer and camera.
				tab("PREF_TAB_PRESENTATION", [&]() {
					label_row("PREF_PRESENTER_SCREEN");
					changed |= ImGui::Checkbox("##presenter", &prefs.presenter_screen);
					label_row("PREF_POINTER_DELAY");
					changed |= w::number("##pointer", prefs.pointer_delay, 0.05f, 0.0, 60.0, "%.1f", "s");
					tip("PREF_POINTER_DELAY_TIP");
					label_row("PREF_PLAYBACK_LOOP");
					changed |= ImGui::Checkbox("##loop", &prefs.playback_loop);
					label_row("PREF_PLAYBACK_POINTER");
					changed |= ImGui::Checkbox("##playback_pointer", &prefs.playback_pointer);
					// looked for when the list opens only
					static std::vector<std::string> cameras;
					label_row("PREF_CAMERA");
					if (camera_combo("##camera", prefs.camera, cameras, TR("CAMERA_FIRST")))
						changed = true;
					label_row("PREF_CAMERA_AUTO");
					changed |= ImGui::Checkbox("##camera_auto", &prefs.camera_auto);
					tip("PREF_CAMERA_AUTO_TIP");
				});
				// Image and video export defaults.
				tab("PREF_TAB_EXPORT", [&]() {
					label_row("PREF_PNG_WIDTH");
					{
						static const int widths[] = { 1280, 1920, 2560, 3840, 7680 };
						std::vector<std::string> names;
						int index = 1;
						for (int k = 0; k < 5; k++)
						{
							names.push_back(std::to_string(widths[k]) + " x " + std::to_string(widths[k] * 9 / 16));
							if (widths[k] == prefs.png_width)
								index = k;
						}
						if (w::combo("##png_width", names, index))
						{
							prefs.png_width = widths[index];
							changed = true;
						}
					}
					// Video settings are available only when the encoder is present.
					if (media::Encoder::available())
					{
						static const std::vector<int> heights{ 720, 1080, 1440, 2160 }, rates{ 25, 30, 50, 60 };
						auto choose = [&](const char* label, const char* id, const std::vector<int>& values, int& value, bool size) {
							std::vector<std::string> names;
							int index = -1;
							for (int i = 0; i < (int)values.size(); i++)
							{
								names.push_back(size ? std::to_string(values[i] * 16 / 9) + " x " + std::to_string(values[i]) : std::to_string(values[i]));
								if (values[i] == value)
									index = i;
							}
							label_row(label);
							if (w::combo(id, names, index))
								value = values[index], changed = true;
						};
						choose("PREF_MOVIE_SIZE", "##movie_size", heights, prefs.movie_height, true);
						choose("PREF_MOVIE_FPS", "##movie_fps", rates, prefs.movie_fps, false);
					}
				});
				// External control, audience voting and script permissions.
				tab("PREF_TAB_ACCESS", [&]() {
					label_row("PREF_REMOTE");
					changed |= ImGui::Checkbox("##remote", &prefs.remote_control);
					tip("PREF_REMOTE_TIP");
					if (prefs.remote_control)
					{
						ImGui::SameLine();
						if (ImGui::Button(TR("BTN_REMOTE_COPY")))
							ImGui::SetClipboardText(remote::client_settings().c_str());
						tip("BTN_REMOTE_COPY_TIP");
					}
					label_row("PREF_VOTE_PORT");
					ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
					if (ImGui::InputInt("##vote_port", &prefs.vote_port, 0, 0))
					{
						prefs.vote_port = std::clamp(prefs.vote_port, 1024, 65535);
						changed = true;
					}
					tip("PREF_VOTE_PORT_TIP");
					// scripts allowed for good, each one revoked by its button
					label_row("PREF_TRUSTED_SCRIPTS");
					if (prefs.trusted_scripts.empty())
						ImGui::TextDisabled("%s", TR("PREF_TRUSTED_NONE"));
					for (size_t i = 0; i < prefs.trusted_scripts.size(); i++)
					{
						const Preferences::TrustedScripts& t = prefs.trusted_scripts[i];
						ImGui::PushID((int)i);
						if (ImGui::SmallButton(TR("BTN_REVOKE")))
						{
							prefs.trusted_scripts.erase(prefs.trusted_scripts.begin() + i);
							changed = true;
							ImGui::PopID();
							break;
						}
						ImGui::SameLine();
						ImGui::Text("%s  %s", t.date.c_str(), t.title.empty() ? "-" : t.title.c_str());
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("SHA-256 %s", t.hash.c_str());
						ImGui::PopID();
					}
				});
				ImGui::EndTabBar();
			}
		}
		ImGui::End();
		return changed;
	}
}
