// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Media widgets: one player per widget, opened when the widget is seen large enough, closed when it has not been seen
// for a while. During the talk a media widget plays while it is the active step.

#include "ui/app.h"
#include "ui/fields.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cstdio>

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
