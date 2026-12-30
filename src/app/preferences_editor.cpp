// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/gpu_test.h"
#include "imgui_app_render.h"
#include "app/preferences_editor.h"
#include "editor/panels/camera_panel.h"
#include "analysis/pygrammar.h"
#include "settings/preferences.h"
#include "app/fields.h"
#include "common/association.h"
#include "devices/media/camera.h"
#include "devices/media/encoder.h"
#include "remote/mcp.h"
#include "common/i18n.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include "model/widget.h"
#include <algorithm>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace ui
{
	// Backgrounds of the wheel of each theme: the default of one theme becomes the default of the other, a chosen colour stays
	static constexpr uint32_t theme_backgrounds[3] = { 0x16181DFF, 0x2B2F37FF, 0xD5D9E0FF };
	// defaults of earlier versions, replaced the same way
	static constexpr uint32_t old_backgrounds[] = { 0x1A1C22FF, 0x353942FF, 0xC9CED6FF, 0xDDE1E8FF };

	void PreferencesEditor::set_theme(Preferences& prefs, int theme)
	{
		theme = std::clamp(theme, 0, 2);
		bool is_default = false;
		for (uint32_t b : theme_backgrounds)
			is_default |= prefs.background == b;
		for (uint32_t b : old_backgrounds)
			is_default |= prefs.background == b;
		if (is_default)
			prefs.background = theme_backgrounds[theme];
		prefs.theme = theme;
	}

	// The windows stand apart from the background of the presentation: lighter in the dark and medium themes, a mid grey
	// (never white) in the light one, with fields of a third tone
	imgui_app::Theme PreferencesEditor::theme_of(int theme)
	{
		imgui_app::Theme t;
		if (theme == 0)
		{
			t.window_bg = ImVec4(0.150f, 0.160f, 0.186f, 1.0f), t.child_bg = ImVec4(0.168f, 0.179f, 0.207f, 1.0f);
			t.popup_bg = ImVec4(0.172f, 0.183f, 0.212f, 0.98f), t.menu_bg = ImVec4(0.125f, 0.134f, 0.157f, 1.0f);
			t.border = ImVec4(0.27f, 0.29f, 0.34f, 1.0f);
			t.frame = ImVec4(0.215f, 0.230f, 0.265f, 1.0f), t.frame_hovered = ImVec4(0.255f, 0.275f, 0.318f, 1.0f), t.frame_active = ImVec4(0.290f, 0.315f, 0.365f, 1.0f);
			t.tab = ImVec4(0.190f, 0.205f, 0.240f, 1.0f);
		}
		else if (theme == 1)
		{
			t.window_bg = ImVec4(0.262f, 0.276f, 0.306f, 1.0f), t.child_bg = ImVec4(0.282f, 0.297f, 0.329f, 1.0f);
			t.popup_bg = ImVec4(0.288f, 0.303f, 0.336f, 0.98f), t.menu_bg = ImVec4(0.228f, 0.241f, 0.268f, 1.0f);
			t.border = ImVec4(0.40f, 0.42f, 0.47f, 1.0f);
			t.frame = ImVec4(0.340f, 0.358f, 0.398f, 1.0f), t.frame_hovered = ImVec4(0.385f, 0.406f, 0.452f, 1.0f), t.frame_active = ImVec4(0.425f, 0.450f, 0.502f, 1.0f);
			t.tab = ImVec4(0.305f, 0.321f, 0.357f, 1.0f);
		}
		else
		{
			t = imgui_app::Theme::light_theme();
			t.window_bg = ImVec4(0.720f, 0.735f, 0.765f, 1.0f), t.child_bg = ImVec4(0.690f, 0.706f, 0.738f, 1.0f);
			t.popup_bg = ImVec4(0.760f, 0.773f, 0.800f, 0.98f), t.menu_bg = ImVec4(0.665f, 0.682f, 0.715f, 1.0f);
			t.border = ImVec4(0.540f, 0.560f, 0.600f, 1.0f);
			t.frame = ImVec4(0.820f, 0.830f, 0.852f, 1.0f), t.frame_hovered = ImVec4(0.780f, 0.805f, 0.855f, 1.0f), t.frame_active = ImVec4(0.730f, 0.770f, 0.845f, 1.0f);
			t.tab = ImVec4(0.660f, 0.676f, 0.710f, 1.0f);
		}
		return t;
	}


	// Draws the preferences by category; returns true when the caller needs to save them.
	bool PreferencesEditor::draw(Preferences& prefs)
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
					// the cards are known once the graphics API has started; index -1 leaves the choice to Evisto
					const std::vector<std::string> cards = imgui_app::render::device_names();
					int card = -1;
					for (int i = 0; i < (int)cards.size(); i++)
						if (cards[i] == prefs.graphics_card)
							card = i;
					label_row("PREF_GRAPHICS_CARD");
					ImGui::BeginDisabled(cards.empty());
					if (w::combo("##graphics_card", cards, card, TR("PREF_CARD_AUTO")))
					{
						prefs.graphics_card = card < 0 ? std::string() : cards[card];
						changed = true;
					}
					ImGui::EndDisabled();
					if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
						ImGui::SetTooltip("%s", TR("PREF_GRAPHICS_CARD_TIP"));
					// with a choice to make, the speed of each card helps
					if (cards.size() > 1)
					{
						const gpu_test::State test = gpu_test::state();
						label_row("PREF_CARD_TEST");
						ImGui::BeginDisabled(test.running);
						if (ImGui::Button(TR(test.running ? "PREF_CARD_TESTING" : "PREF_CARD_TEST_RUN")))
							gpu_test::start(cards);
						ImGui::EndDisabled();
						if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
							ImGui::SetTooltip("%s", TR("PREF_CARD_TEST_TIP"));
						for (size_t i = 0; i < test.speeds.size(); i++)
							if (test.speeds[i] > 0.0)
								ImGui::Text("%s : %.0f %s", test.cards[i].c_str(), test.speeds[i], TR("PREF_CARD_SPEED"));
							else
								ImGui::Text("%s : %s", test.cards[i].c_str(), TR("PREF_CARD_FAILED"));
					}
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
					label_row("PREF_AUDIO_BUFFER");
					{
						static constexpr int sizes[] = { 0, 5, 10, 20, 50, 100 };
						std::vector<std::string> names{ TR("PREF_AUDIO_BUFFER_AUTO") };
						int index = 0;
						for (int i = 1; i < 6; i++)
						{
							names.push_back(std::to_string(sizes[i]) + " ms");
							if (prefs.audio_buffer == sizes[i])
								index = i;
						}
						if (w::combo("##audio_buffer", names, index))
							prefs.audio_buffer = sizes[index], changed = true;
					}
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
					label_row("PREF_GRID");
					{
						double step = prefs.grid_step;
						if (w::number("##grid", step, 1.0f, 0.0, 1000.0, "%.0f"))
							prefs.grid_step = (float)step, changed = true;
					}
					tip("PREF_GRID_TIP");
					label_row("PREF_WIRE_FADE");
					changed |= w::number("##wire_fade", prefs.wire_fade_ms, 10.0f, 10.0, 10000.0, "%.0f", "ms");
					label_row("PREF_WIRE_FLOW");
					changed |= ImGui::Checkbox("##wire_flow", &prefs.wire_flow);
					tip("PREF_WIRE_FLOW_TIP");
					label_row("PREF_WIRE_STYLE");
					{
						std::string styles;
						for (const char* key : { "PREF_WIRE_CURVED", "PREF_WIRE_STRAIGHT", "PREF_WIRE_SQUARE", "PREF_WIRE_AROUND" })
							styles += std::string(TR(key)) + '\0';
						changed |= ImGui::Combo("##wire_style", &prefs.wire_style, styles.c_str());
					}
					label_row("PREF_WIRE_LABELS");
					changed |= ImGui::Checkbox("##wire_labels", &prefs.wire_labels);
					label_row("PREF_PANEL_TEXT");
					changed |= w::number("##panel_text", prefs.panel_text, 1.0f, 50.0, 150.0, "%.0f", "%");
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
					label_row("PREF_SCRIPT_MODE");
					const char* modes[] = { TR("SCRIPT_MODE_NONE"), TR("SCRIPT_MODE_ASK"), TR("SCRIPT_MODE_ALL") };
					changed |= ImGui::Combo("##script_mode", &prefs.script_mode, modes, 3);
					tip("PREF_SCRIPT_MODE_TIP");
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
