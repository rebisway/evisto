// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/preferences.h"
#include "common/i18n.h"
#include "common/json.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "model/widget.h"
#include <algorithm>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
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
		slide_click_threshold = std::clamp(root.num("slide_click_threshold", slide_click_threshold), 0.0, 10000.0);
		frame_margin = std::clamp(root.num("frame_margin", frame_margin), 0.0, 0.4);
		presenter_screen = root.flag("presenter_screen", presenter_screen);
		light_theme = root.flag("light_theme", light_theme);
		show_toolbar = root.flag("show_toolbar", show_toolbar);
		spell_check = root.flag("spell_check", spell_check);
		grammar_check = root.flag("grammar_check", grammar_check);
		grammar_ignored = root.str("grammar_ignored");
		recent.clear();
		for (const json::Value& r : root.get("recent").items)
			if (r.type == json::Value::String && (int)recent.size() < max_recent)
				recent.push_back(r.string);
		return true;
	}

	bool Preferences::save(const std::string& path) const
	{
		json::Value r = json::Value::array();
		for (const std::string& folder : recent)
			r.add(json::Value::of(folder));
		json::Value root = json::Value::object();
		root.set("language", language).set("ui_font_size", ui_font_size).set("background", model::color_to_text(background))
			.set("animation_duration", animation_duration).set("zoom_step", zoom_step)
			.set("slide_click_threshold", slide_click_threshold).set("frame_margin", frame_margin)
			.set("presenter_screen", presenter_screen).set("light_theme", light_theme).set("show_toolbar", show_toolbar).set("spell_check", spell_check).set("grammar_check", grammar_check)
			.set("grammar_ignored", grammar_ignored).set("recent", std::move(r));
		return platform::write_text(path, json::dump(root) + "\n");
	}

	void Preferences::add_recent(const std::string& folder)
	{
		recent.erase(std::remove(recent.begin(), recent.end(), folder), recent.end());
		recent.insert(recent.begin(), folder);
		if ((int)recent.size() > max_recent)
			recent.resize(max_recent);
	}

	bool preferences_window(Preferences& prefs, bool& open)
	{
		if (!open)
			return false;
		bool changed = false;
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(560, 0), ImGuiCond_FirstUseEver);
		if (ImGui::Begin((std::string(TR("DLG_PREFERENCES")) + "###preferences").c_str(), &open, ImGuiWindowFlags_NoCollapse))
		{
			if (w::begin_form("##prefs", 240.0f))
			{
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
				w::row(TR("PREF_LANGUAGE"));
				if (w::combo("##language", names, index, TR("PREF_LANGUAGE_SYSTEM")))
				{
					prefs.language = index < 0 ? std::string() : languages[index].first;
					i18n::load(prefs.language);
					changed = true;
				}

				double font_size = prefs.ui_font_size;
				w::row(TR("PREF_UI_FONT_SIZE"));
				if (w::number("##ui_font_size", font_size, 0.2f, 10.0, 40.0, "%.0f", "px"))
				{
					prefs.ui_font_size = (float)font_size;
					changed = true;
				}
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PREF_RESTART_TIP"));

				float color[4] = { (prefs.background >> 24 & 0xFF) / 255.0f, (prefs.background >> 16 & 0xFF) / 255.0f,
					(prefs.background >> 8 & 0xFF) / 255.0f, (prefs.background & 0xFF) / 255.0f };
				w::row(TR("PREF_BACKGROUND"));
				if (ImGui::ColorEdit3("##background", color))
				{
					auto byte = [](float v) { return (uint32_t)std::clamp((int)(v * 255.0f + 0.5f), 0, 255); };
					prefs.background = byte(color[0]) << 24 | byte(color[1]) << 16 | byte(color[2]) << 8 | 0xFF;
					changed = true;
				}

				w::row(TR("PREF_ANIMATION_DURATION"));
				changed |= w::number("##animation", prefs.animation_duration, 0.01f, 0.0, 5.0, "%.2f", "s");
				w::row(TR("PREF_ZOOM_STEP"));
				changed |= w::number("##zoom_step", prefs.zoom_step, 0.005f, 1.01, 3.0, "%.2f", "x");
				w::row(TR("PREF_SLIDE_CLICK_THRESHOLD"));
				changed |= w::number("##threshold", prefs.slide_click_threshold, 1.0f, 0.0, 10000.0, "%.0f", "px");
				if (ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", TR("PREF_SLIDE_CLICK_THRESHOLD_TIP"));
				double margin = prefs.frame_margin * 100.0;
				w::row(TR("PREF_LIGHT_THEME"));
				changed |= ImGui::Checkbox("##light", &prefs.light_theme);
				w::row(TR("PREF_FRAME_MARGIN"));
				if (w::number("##margin", margin, 0.1f, 0.0, 40.0, "%.0f", "%%"))
				{
					prefs.frame_margin = margin / 100.0;
					changed = true;
				}
				w::row(TR("PREF_PRESENTER_SCREEN"));
				changed |= ImGui::Checkbox("##presenter", &prefs.presenter_screen);
				w::row(TR("PREF_SPELL_CHECK"));
				changed |= ImGui::Checkbox("##spell", &prefs.spell_check);
				w::row(TR("PREF_GRAMMAR_CHECK"));
				changed |= ImGui::Checkbox("##grammar", &prefs.grammar_check);
				w::row(TR("PREF_GRAMMAR_IGNORED"));
				ImGui::BeginDisabled(prefs.grammar_ignored.empty());
				if (ImGui::Button(TR("BTN_RESTORE_RULES")))
					prefs.grammar_ignored.clear(), changed = true;
				ImGui::EndDisabled();
				w::end_form();
			}
		}
		ImGui::End();
		return changed;
	}
}
