// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Media widgets: one player per widget, opened when the widget is seen large enough, closed when it has not been seen
// for a while. During the talk a media widget plays while it is the active step.

#include "ui/app.h"
#include "ui/fields.h"
#include "ui/channel_manager.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cfloat>
#include <cctype>
#include <filesystem>

namespace platform = imgui_app::platform;
namespace w = imgui_widgets;

namespace
{
	constexpr float open_width = 40.0f;				// pixels on screen from which a player is opened
	constexpr double pause_after = 0.5;				// seconds without being drawn before a player is paused
	constexpr double forget_after = 30.0;			// ... and closed
}

namespace ui
{
	media::Player* App::media_player(const model::MediaWidget& m, bool open)
	{
		if (!m.active)
			return nullptr;
		auto it = _media.find(&m);
		if (it != _media.end() && it->second.file != m.file)
		{
			_media.erase(it);								// another file
			it = _media.end();
		}
		if (it == _media.end())
		{
			if (!open || m.file.empty())
				return nullptr;
			MediaEntry entry;
			entry.file = m.file;
			std::string error;
			entry.player = media::Player::open(_presentation.path_of(m.file), error);
			if (!entry.player)
				entry.error = error;
			it = _media.emplace(&m, std::move(entry)).first;
		}
		MediaEntry& e = it->second;
		e.used = ImGui::GetTime();
		if (e.player)
		{
			e.player->set_volume(m.volume);
			e.player->set_loop(m.loop);
			if (e.error.empty() && !e.player->error().empty())
				e.error = e.player->error();
		}
		if (!e.error.empty() && !e.reported)
		{
			Logger::error("Media " + m.file + ": " + e.error);
			e.reported = true;
		}
		return e.player.get();
	}

	void App::speaker_frame()
	{
		using Speaker = model::SpeakerWidget;
		std::set<const Speaker*> seen;
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
			for (const auto& widget : _presentation.slides[i].widgets)
			{
				if (widget->type() != model::WidgetType::Speaker) continue;
				auto& speaker = static_cast<Speaker&>(*widget);
				speaker.sounding = false;
				if (i != _slide || !speaker.active || (!_editing && speaker.unbuilt)) continue;
				seen.insert(&speaker);
				auto& state = _speakers[&speaker];
				double gate_value = 0.0, pitch = speaker.pitch_value, volume = speaker.volume;
				_channels->number(speaker.gate, gate_value);
				if (!speaker.pitch.empty()) _channels->number(speaker.pitch, pitch);
				if (!speaker.volume_channel.empty()) _channels->number(speaker.volume_channel, volume);
				const bool gate = std::isfinite(gate_value) && gate_value != 0.0;
				const float gain = std::isfinite(volume) ? (float)std::clamp(volume / 100.0, 0.0, 1.0) : 0.0f;
				const double frequency = speaker.source == Speaker::Source::Midi ? 440.0 * std::pow(2.0, (std::clamp(pitch, 0.0, 127.0) - 69.0) / 12.0) : pitch;
				const std::string path = speaker.source == Speaker::Source::File ? _presentation.path_of(speaker.file) : "";
				const std::string key = std::to_string((int)speaker.source) + ":" + (speaker.source == Speaker::Source::File ? path + (speaker.loop ? ":loop" : ":once") : std::to_string(frequency) + ":" + std::to_string(speaker.wave));
				if (state.key != key)
				{
					media::sound::stop(&speaker);
					state.key = key;
					state.gate = false;
				}
				if (speaker.source == Speaker::Source::File)
				{
					if (gate && !speaker.file.empty() && !path.empty() && (speaker.loop || !state.gate))
					{
						if (!speaker.loop) media::sound::stop(&speaker);
						media::sound::play_file(&speaker, path, gain, speaker.loop);
					}
					else if (!gate && speaker.loop) media::sound::stop(&speaker);
					media::sound::set_volume(&speaker, gain);
				}
				else if (gate && std::isfinite(pitch) && std::isfinite(frequency) && pitch > 0.0)
					media::sound::play_tone(&speaker, frequency, (media::sound::Wave)speaker.wave, gain);
				else media::sound::stop(&speaker);
				state.gate = gate;
				speaker.sounding = media::sound::playing(&speaker);
			}
		for (auto it = _speakers.begin(); it != _speakers.end();)
		{
			if (seen.count(it->first)) ++it;
			else
			{
				media::sound::stop(it->first);
				it = _speakers.erase(it);
			}
		}
	}

	// State of a video or a sound for the renderer; the file is only opened when the widget is large enough on screen
	view::MediaView App::media_view(const model::MediaWidget& m)
	{
		view::MediaView v;
		const float width = m.frame.w * _camera.scale() * _layout.largest;
		media::Player* p = media_player(m, width >= open_width);
		auto it = _media.find(&m);
		v.failed = it != _media.end() && !it->second.error.empty();
		if (!p)
			return v;
		p->update();
		v.texture = p->texture();
		v.width = p->width();
		v.height = p->height();
		v.playing = p->playing();
		const double d = p->duration();
		v.progress = d > 0.0 ? (float)(p->time() / d) : -1.0f;
		return v;
	}

	// The media widget of the active step plays (when it plays by itself); the one left pauses
	void App::media_frame()
	{
		speaker_frame();
		for (const auto& slide : _presentation.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Media && !widget->active)
				{
					const auto it = _media.find(static_cast<const model::MediaWidget*>(widget.get()));
					if (it != _media.end() && it->second.player && it->second.player->playing())
						it->second.player->pause();
				}
		const model::MediaWidget* focus = nullptr;
		if (!_editing && _slide >= 0 && _slide < (int)_presentation.slides.size() && _widget >= 0
			&& _widget < (int)_presentation.slides[_slide].widgets.size()
			&& _presentation.slides[_slide].widgets[_widget]->type() == model::WidgetType::Media
			&& _presentation.slides[_slide].widgets[_widget]->active)
			focus = static_cast<const model::MediaWidget*>(_presentation.slides[_slide].widgets[_widget].get());
		if (focus != _media_focus)
		{
			auto left = _media.find(_media_focus);
			if (left != _media.end() && left->second.player)
				left->second.player->pause();
			_media_focus = focus;
			if (focus && focus->autoplay)
				if (media::Player* p = media_player(*focus, true))
					p->play();
		}
		// players not drawn for a while: their widget is out of view or deleted; paused, then closed
		const double now = ImGui::GetTime();
		for (auto it = _media.begin(); it != _media.end();)
		{
			const double idle = it->first == _media_focus ? 0.0 : now - it->second.used;
			if (idle > forget_after)
				it = _media.erase(it);
			else
			{
				if (idle > pause_after && it->second.player && it->second.player->playing())
					it->second.player->pause();
				++it;
			}
		}
	}

	void App::media_clear()
	{
		media::sound::stop_all();
		_speakers.clear();
		_media_library_selection.clear();
		_media_remove_pending = false;
		_media_library_target = nullptr;
		_media_library_textures.clear();
		_media.clear();
		_media_focus = nullptr;
	}

	bool App::media_toggle(const model::Widget& widget)
	{
		if (widget.type() != model::WidgetType::Media)
			return false;
		media::Player* p = media_player(static_cast<const model::MediaWidget&>(widget), true);
		if (!p)
			return false;
		if (p->playing())
			p->pause();
		else
			p->play();
		return true;
	}

	// Properties of a media widget in the widget window
	void App::media_properties(model::MediaWidget& m)
	{
		label_row("PROP_FILE");
		if (path_button("media", m.file))
		{
			const std::string file = import_media();
			if (!file.empty())
				m.file = file, touch();
		}
		label_row("PROP_AUTOPLAY");
		if (ImGui::Checkbox("##autoplay", &m.autoplay))
			touch();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", TR("PROP_AUTOPLAY_TIP"));
		label_row("PROP_LOOP");
		if (ImGui::Checkbox("##loop", &m.loop))
			touch();
		label_row("PROP_VOLUME");
		float volume = m.volume * 100.0f;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("##volume", &volume, 0.0f, 100.0f, "%.0f %%"))
			m.volume = volume / 100.0f, touch();

		// playback, to try it in creation mode
		label_row("PROP_PLAYBACK");
		media::Player* p = media_player(m, true);
		auto it = _media.find(&m);
		if (!p)
		{
			ImGui::TextColored(ImVec4(0.95f, 0.42f, 0.38f, 1.0f), "%s", it != _media.end() && !it->second.error.empty() ? it->second.error.c_str() : "-");
			return;
		}
		if (ImGui::Button(p->playing() ? TR("BTN_MEDIA_PAUSE") : TR("BTN_MEDIA_PLAY")))
			p->playing() ? p->pause() : p->play();
		ImGui::SameLine();
		const double d = p->duration();
		float t = (float)p->time();
		char label[48];
		std::snprintf(label, sizeof(label), "%d:%02d / %d:%02d", (int)t / 60, (int)t % 60, (int)d / 60, (int)d % 60);
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("##position", &t, 0.0f, (float)std::max(d, 0.01), label))
			p->seek(t);
		if (!p->error().empty())
			ImGui::TextColored(ImVec4(0.95f, 0.42f, 0.38f, 1.0f), "%s", p->error().c_str());
	}

	void App::speaker_properties(model::SpeakerWidget& speaker)
	{
		using Source = model::SpeakerWidget::Source;
		label_row("SPEAKER_SOURCE");
		int source = (int)speaker.source;
		if (w::combo("##speaker_source", { TR("SPEAKER_FILE"), TR("SPEAKER_TONE"), TR("SPEAKER_MIDI") }, source))
		{
			speaker.source = (Source)source;
			speaker.pitch_value = speaker.source == Source::Midi ? 0.0 : 440.0;
			touch();
		}
		if (speaker.source == Source::File)
		{
			label_row("PROP_FILE");
			if (path_button("speaker_sound", speaker.file)) open_media_library(false, &speaker);
			label_row("SPEAKER_LOOP");
			if (ImGui::Checkbox("##speaker_loop", &speaker.loop)) touch();
		}
		else
		{
			label_row("PROP_BLOCK_OP");
			if (w::combo("##speaker_wave", { TR("WAVE_SINE"), TR("WAVE_SQUARE"), TR("WAVE_TRIANGLE"), TR("WAVE_RANDOM") }, speaker.wave)) touch();
		}
		auto channel = [&](const char* key, std::string& name, double* fixed, double maximum) {
			ImGui::PushID(key);
			label_row(key);
			ImGui::SetNextItemWidth(fixed ? -ImGui::GetFontSize() * 5.5f : -ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
			if (w::input("##channel", name, TR("PROP_CHANNEL_HINT"))) touch();
			ImGui::SameLine();
			if (channel_picker(_channels->fields(), name)) touch();
			if (fixed)
			{
				ImGui::SameLine();
				ImGui::BeginDisabled(!name.empty());
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (w::number("##fixed", *fixed, 1.0f, 0.0, maximum, "%.0f")) touch();
				ImGui::EndDisabled();
			}
			ImGui::PopID();
		};
		channel("SPEAKER_GATE", speaker.gate, nullptr, 1.0);
		if (speaker.source != Source::File)
			channel(speaker.source == Source::Midi ? "SPEAKER_NOTE" : "SPEAKER_FREQUENCY", speaker.pitch, &speaker.pitch_value, speaker.source == Source::Midi ? 127.0 : 20000.0);
		channel("SPEAKER_VOLUME", speaker.volume_channel, &speaker.volume, 100.0);
	}

	void App::open_media_library(bool images, const model::Widget* target)
	{
		media::sound::stop(&_media_library_selection);
		_show_media_library = _media_library_focus = true;
		_media_library_images = images;
		_media_library_target = target;
		_media_library_selection.clear();
		_media_remove_pending = false;
	}

	void App::media_library_window()
	{
		const void* preview = &_media_library_selection;
		if (!_show_media_library || _presenting)
		{
			if (media::sound::playing(preview)) media::sound::stop(preview);
			_show_media_library = false;
			_media_library_target = nullptr;
			_media_library_textures.clear();
			return;
		}
		namespace fs = std::filesystem;
		auto utf8 = [](const fs::path& path) {
			const auto s = path.generic_u8string();
			return std::string(s.begin(), s.end());
		};
		const float em = ImGui::GetFontSize();
		const bool focus = _media_library_focus;
		if (focus) ImGui::SetNextWindowFocus();
		_media_library_focus = false;
		ImGui::SetNextWindowSize(ImVec2(em * 50.0f, em * 30.0f), ImGuiCond_FirstUseEver);
		if (!ImGui::Begin((std::string(TR("MEDIA_LIBRARY")) + "###media_library").c_str(), &_show_media_library))
		{
			ImGui::End();
			return;
		}
		bool images = _media_library_images;
		if (ImGui::BeginTabBar("##media_kinds"))
		{
			for (int i = 0; i < 2; i++)
				if (ImGui::BeginTabItem(TR(i ? "MEDIA_IMAGES" : "MEDIA_SOUNDS"), nullptr,
					focus && (bool)i == _media_library_images ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
				{
					if (!focus || (bool)i == _media_library_images) images = i != 0;
					ImGui::EndTabItem();
				}
			ImGui::EndTabBar();
		}
		if (images != _media_library_images)
		{
			media::sound::stop(preview);
			_media_library_selection.clear();
			_media_remove_pending = false;
			_media_library_images = images;
		}
		const fs::path root = fs::u8path(platform::combine(portable::data_folder(), images ? "images" : "sounds"));
		auto supported = [&](const fs::path& path) {
			std::string ext = utf8(path.extension());
			std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			if (images) return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".gif" || ext == ".tga";
			return ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".aac" || ext == ".wma" || ext == ".flac";
		};
		std::error_code ec;
		fs::create_directories(root, ec);
		if (ImGui::Button(TR(images ? "MEDIA_ADD_IMAGE" : "SOUND_ADD")))
		{
			const std::string filter = std::string(TR(images ? "FILTER_IMAGES" : "SPEAKER_FILE")) + '\0'
				+ (images ? "*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tga" : "*.wav;*.mp3;*.m4a;*.aac;*.wma;*.flac") + '\0' + '\0';
			const std::string path = platform::open_file_dialog(filter.c_str());
			if (!path.empty())
			{
				const fs::path source = fs::u8path(path);
				fs::path target = root / source.filename();
				for (int n = 2; fs::exists(target, ec); n++)
					target = root / fs::u8path(utf8(source.stem()) + "-" + std::to_string(n) + utf8(source.extension()));
				if (supported(source) && fs::copy_file(source, target, fs::copy_options::none, ec))
				{
					media::sound::stop(preview);
					_media_library_selection = utf8(target.filename());
					_media_library_textures.clear();
				}
				else status(i18n::fmt(TR("MSG_IMPORT_FAILED"), path.c_str()), true);
				_media_remove_pending = false;
			}
		}
		ImGui::SameLine();
		if (ImGui::Button(TR("SOUND_FOLDER"))) platform::open_with_system(utf8(root));
		std::vector<std::string> files;
		for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
			if (it->is_regular_file(ec) && supported(it->path())) files.push_back(utf8(it->path().filename()));
		std::sort(files.begin(), files.end());
		const float height = std::max(em * 5.0f, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing());
		const float width = ImGui::GetContentRegionAvail().x;
		ImGui::BeginChild("##media_files", ImVec2(images ? width * 0.46f : width, height), ImGuiChildFlags_Borders);
		for (const auto& name : files)
			if (ImGui::Selectable(name.c_str(), name == _media_library_selection))
			{
				media::sound::stop(preview);
				_media_library_selection = name;
				_media_remove_pending = false;
			}
		ImGui::EndChild();
		const bool selected = std::find(files.begin(), files.end(), _media_library_selection) != files.end();
		const std::string path = utf8(root / fs::u8path(_media_library_selection));
		if (images)
		{
			ImGui::SameLine();
			ImGui::BeginChild("##image_preview", ImVec2(0, height), ImGuiChildFlags_Borders);
			if (selected)
			{
				const view::Texture& tex = _media_library_textures.get(path);
				if (tex.valid())
				{
					const ImVec2 room = ImGui::GetContentRegionAvail();
					const float scale = std::min(room.x / tex.width, room.y / tex.height);
					if (scale > 0) ImGui::Image(tex.ref(), ImVec2(tex.width * scale, tex.height * scale));
				}
			}
			ImGui::EndChild();
		}
		ImGui::BeginDisabled(!selected);
		if (!images)
		{
			if (ImGui::Button(TR(media::sound::playing(preview) ? "SOUND_STOP" : "SOUND_PREVIEW")))
			{
				if (media::sound::playing(preview)) media::sound::stop(preview);
				else media::sound::play_file(preview, path, 0.35f, false);
			}
			ImGui::SameLine();
		}
		model::Widget* target = selected_widget();
		const auto type = images ? model::WidgetType::Image : model::WidgetType::Speaker;
		const bool replace = target && target == _media_library_target && target->type() == type;
		const bool can_use = _editing && _slide >= 0 && _slide < (int)_presentation.slides.size() && !is_locked(_slide, replace ? _widget : -1);
		ImGui::BeginDisabled(!can_use);
		auto use = [&](const std::string& relative) {
			if (relative.empty()) return;
			if (replace)
			{
				if (images)
				{
					auto& image = static_cast<model::ImageWidget&>(*target);
					image.file = relative;
					image.pdf.clear();
					image.thumbnail = false;
				}
				else
				{
					auto& speaker = static_cast<model::SpeakerWidget&>(*target);
					speaker.file = relative;
					speaker.source = model::SpeakerWidget::Source::File;
				}
				touch();
				_show_media_library = false;
			}
			else add_widget(type, model::ShapeWidget::Kind::Rectangle, relative);
			media::sound::stop(preview);
		};
		if (ImGui::Button(TR(replace ? "MEDIA_USE" : "BTN_INSERT")))
		{
			if (!_presentation.folder().empty() || save_as())
			{
				std::string error;
				const std::string relative = _presentation.import_asset(path, error);
				if (!relative.empty()) use(relative);
				else status(i18n::fmt(TR("MSG_IMPORT_FAILED"), path.c_str()), true);
			}
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button(TR(_media_remove_pending ? "SOUND_CONFIRM_REMOVE" : "SOUND_REMOVE")))
		{
			if (_media_remove_pending)
			{
				media::sound::stop(preview);
				if (fs::remove(fs::u8path(path), ec)) _media_library_selection.clear();
				else status(ec.message(), true);
				_media_library_textures.clear();
				_media_remove_pending = false;
			}
			else _media_remove_pending = true;
		}
		ImGui::EndDisabled();
		if (images && replace)
		{
			ImGui::SameLine();
			ImGui::BeginDisabled(!can_use);
			if (ImGui::Button(TR("BTN_CHOOSE"))) use(import_image());
			ImGui::EndDisabled();
		}
		ImGui::End();
	}

	std::string App::import_media()
	{
		// the file is copied into the folder of the presentation, which must exist
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return "";
		}
		const std::string filter = std::string(TR("FILTER_MEDIA")) + '\0' + "*.mp4;*.m4v;*.mov;*.wmv;*.avi;*.mkv;*.webm;*.mp3;*.wav;*.m4a;*.aac;*.wma;*.flac" + '\0'
			+ TR("FILTER_ALL") + '\0' + "*.*" + '\0' + '\0';
		const std::string source = platform::open_file_dialog(filter.c_str());
		if (source.empty())
			return "";
		std::string error;
		const std::string relative = _presentation.import_asset(source, error);
		if (relative.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), source.c_str()), true);
		}
		return relative;
	}
}
