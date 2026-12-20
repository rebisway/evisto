// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Export of a recorded talk as a video: the playback runs as usual, but each frame of the application lasts exactly one
// picture of the video, at its size, and is drawn off screen. The window shows the picture and the progress instead.

#include "ui/app.h"
#include "ui/presentation_player.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_app_render.h"
#include "imgui_internal.h"
#include "media/encoder.h"
#include "media/offline.h"
#include "media/sound.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	static constexpr int settling = 4;					// frames drawn before the first picture: sizes, fonts, textures

	struct App::Movie
	{
		std::string path, part;							// the file asked, and the one written until it is complete
		int width = 0, height = 0, fps = 30;
		bool vertical = false, margins = false;			// 9:16 picture; content kept out of the zones the social networks cover
		std::string music;								// sound file looped under the video; empty = none
		bool synthetic = false;							// the durations come from the content: the recording of the user is put back at the end
		model::Recording kept;
		int settle = settling;
		int64_t done = 0, total = 0;					// pictures
		double started = 0.0;							// real time
		bool cancelled = false;
		media::Encoder encoder;
		std::unique_ptr<imgui_app::render::Target> target;	// the picture of the video, drawn off screen
		ImDrawList overlay{ ImGui::GetDrawListSharedData() };	// what the window shows
		ImVec2 window{ 0.0f, 0.0f };
	};

	// A talk made from the content alone: each slide stays as long as its text takes to read, and its widgets that appear
	// one after another take a share of that time
	static model::Recording automatic_recording(const model::Presentation& p)
	{
		using Event = model::RecordedEvent;
		model::Recording r;
		auto add = [&](double time, Event::Kind kind, int slide, int widget) {
			Event e;
			e.time = time, e.kind = kind, e.a = slide, e.b = widget;
			r.events.push_back(e);
		};
		for (const model::Slide& s : p.slides)
			r.slides.push_back(s.title);
		double t = 0.0;
		add(t, Event::Overview, -1, -1);
		t += p.opening != model::Opening::None ? p.opening_duration + 1.0 : 1.5;
		for (int i = 0; i < (int)p.slides.size(); i++)
		{
			const model::Slide& s = p.slides[i];
			if (!s.visible)
				continue;
			int words = 0;
			auto count = [&](const std::string& text) {
				bool inside = false;
				for (char c : text)
				{
					const bool letter = std::isalnum((unsigned char)c) || (unsigned char)c >= 0x80;
					words += letter && !inside;
					inside = letter;
				}
			};
			count(s.title);
			std::vector<int> steps;						// widgets that come into view on their own step
			for (int w = 0; w < (int)s.widgets.size(); w++)
			{
				const model::Widget& widget = *s.widgets[w];
				if (widget.type() == model::WidgetType::Text)
					count(static_cast<const model::TextWidget&>(widget).markdown);
				if (widget.appear != model::Appear::None && widget.focusable && widget.visible)
					steps.push_back(w);
			}
			const double total = std::max(std::clamp(2.5 + 0.25 * words, 3.0, 12.0), 1.5 * (double)(steps.size() + 1));
			const double intro = steps.empty() ? total : std::min(2.0, total / (double)(steps.size() + 1));
			add(t, Event::Step, i, -1);
			t += intro;
			for (int w : steps)
			{
				add(t, Event::Step, i, w);
				t += (total - intro) / (double)steps.size();
			}
		}
		r.duration = t + 1.0;
		return r;
	}

	// Margins of the picture, as fractions of its size; the top and the bottom are where the interfaces of Instagram, TikTok
	// and YouTube Shorts put their title bar, their captions and their buttons
	void App::movie_margins(float& left, float& top, float& right, float& bottom) const
	{
		left = top = right = bottom = 0.0f;
		if (_movie && _movie->margins)
			left = 0.06f, right = 0.10f, top = 0.12f, bottom = 0.20f;
	}

	double App::play_now() const
	{
		return _movie ? (double)_movie->done / _movie->fps : glfwGetTime();
	}

	void App::export_movie(const std::string& path)
	{
		const bool automatic = _recording.empty() || _prefs.movie_auto;
		if (_presenting || _export || _movie || _presentation.slides.empty() || !media::Encoder::available())
			return;
		std::string file = path;
		if (file.empty())
		{
			const std::string filter = std::string(TR("FILTER_MOVIE")) + '\0' + "*.mp4" + '\0' + '\0';
			std::string name = _presentation.title.empty() ? "presentation" : _presentation.title;
			for (char& c : name)
				if (std::string("\\/:*?\"<>|").find(c) != std::string::npos)
					c = '_';
			file = platform::save_file_dialog(filter.c_str(), name + ".mp4");
			if (file.empty())
				return;
		}
		if (file.size() < 4 || file.compare(file.size() - 4, 4, ".mp4") != 0)
			file += ".mp4";

		auto movie = std::make_shared<Movie>();
		Movie& m = *movie;
		m.path = file;
		m.part = file + ".part";
		m.vertical = _prefs.movie_vertical;
		m.margins = m.vertical && _prefs.movie_margins;
		m.music = _prefs.movie_music;
		const int side = std::clamp(_prefs.movie_height, 240, 2160) / 2 * 2;	// the short side of a vertical picture, else its height
		m.height = m.vertical ? side * 16 / 9 / 2 * 2 : side;
		m.width = m.vertical ? side : side * 16 / 9 / 2 * 2;
		m.fps = std::clamp(_prefs.movie_fps, 10, 60);
		if (automatic)
		{
			m.synthetic = true;
			m.kept = std::move(_recording);
			_recording = automatic_recording(_presentation);
		}
		m.total = std::max<int64_t>((int64_t)std::ceil(_recording.duration * m.fps), 1);
		m.target = imgui_app::render::create_target(m.width, m.height);
		if (!m.target || !m.target->valid())
		{
			if (m.synthetic)
				_recording = std::move(m.kept);
			status(i18n::fmt(TR("MSG_EXPORT_FAILED_MOVIE"), file.c_str()), true);
			return;
		}

		media_clear();									// opened again out of real time
		media::offline::start();
		media::sound::set_offline(true);
		_movie = movie;
		start_playback();
		m.started = glfwGetTime();
		m.encoder.open(m.part, m.width, m.height, m.fps);
		imgui_app::render::set_vsync(false);			// as fast as the pictures are encoded
	}

	void App::finish_movie(bool cancelled)
	{
		if (!_movie)
			return;
		const std::shared_ptr<Movie> m = _movie;
		stop_presenting();
		media_clear();
		media::offline::stop();
		media::sound::set_offline(false);
		_movie.reset();									// real time again
		if (!m->music.empty())
			media::sound::stop(m.get());
		if (m->synthetic)
			_recording = std::move(m->kept);
		imgui_app::render::set_vsync(true);
		const bool written = m->encoder.close() && !cancelled;
		m->target.reset();

		std::error_code ec;
		const fs::path part = fs::u8path(m->part);
		if (written)
			fs::rename(part, fs::u8path(m->path), ec);
		if (!written || ec)
		{
			std::error_code ignored;
			fs::remove(part, ignored);
		}
		if (written && !ec)
		{
			Logger::success("Video: " + m->path);
			status(i18n::fmt(TR("MSG_EXPORTED_MOVIE"), m->path.c_str()));
		}
		else if (cancelled)
			status(TR("MSG_MOVIE_CANCELLED"));
		else
		{
			Logger::error("Video export: " + (ec ? "cannot write " + m->path : m->encoder.error()));
			status(i18n::fmt(TR("MSG_EXPORT_FAILED_MOVIE"), m->path.c_str()), true);
		}
	}

	// Before ImGui starts a frame: it has the size of the video and lasts one picture
	void App::movie_frame()
	{
		Movie& m = *_movie;
		ImGuiIO& io = ImGui::GetIO();
		m.window = io.DisplaySize;
		io.DisplaySize = ImVec2((float)m.width, (float)m.height);
		io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
		io.DeltaTime = m.settle > 0 ? 1e-4f : 1.0f / m.fps;
		if (!m.music.empty())
			media::sound::play_file(&m, m.music, 0.7f, true);	// asked at each picture: that keeps the loop going
		m.overlay._ResetForNewFrame();
	}

	// What the window shows: the picture and the progress, built while the fonts can still be completed
	void App::movie_overlay()
	{
		if (!_movie)
			return;
		Movie& m = *_movie;
		const ImVec2 size = m.window;
		if (size.x <= 0.0f || size.y <= 0.0f)				// minimized: the export goes on
			return;
		ImDrawList& dl = m.overlay;
		const float em = ImGui::GetFontSize(), foot = em * 4.5f;
		dl.PushTexture(ImGui::GetIO().Fonts->TexRef);
		dl.PushClipRect(ImVec2(0.0f, 0.0f), size);
		dl.AddRectFilled(ImVec2(0.0f, 0.0f), size, IM_COL32(16, 17, 21, 255));
		const float k = std::max(std::min((size.x - em * 2.0f) / m.width, (size.y - foot - em) / m.height), 0.01f);
		const ImVec2 a((size.x - m.width * k) * 0.5f, em + (size.y - foot - em - m.height * k) * 0.5f);
		dl.AddImage(m.target->texture(), a, ImVec2(a.x + m.width * k, a.y + m.height * k), m.target->uv0(), m.target->uv1());
		const float part = (float)m.done / (float)m.total, y = size.y - em * 1.6f;
		std::string text = i18n::fmt(TR("MOVIE_PROGRESS"), (int)(part * 100.0f));
		const double spent = glfwGetTime() - m.started;
		if (spent > 2.0 && m.done > 0)
		{
			const int left = (int)(spent / m.done * (double)(m.total - m.done) + 0.5);
			char time[32];
			std::snprintf(time, sizeof(time), "%d:%02d", left / 60, left % 60);
			text += " - " + i18n::fmt(TR("MOVIE_LEFT"), time);
		}
		dl.AddText(ImVec2(em, size.y - foot + em * 1.2f), IM_COL32(235, 235, 240, 255), text.c_str());
		const char* hint = TR("MOVIE_HINT");
		dl.AddText(ImVec2(size.x - em - ImGui::CalcTextSize(hint).x, size.y - foot + em * 1.2f), IM_COL32(160, 165, 178, 255), hint);
		dl.AddRectFilled(ImVec2(em, y), ImVec2(size.x - em, y + em * 0.5f), IM_COL32(70, 74, 86, 255), em * 0.25f);
		dl.AddRectFilled(ImVec2(em, y), ImVec2(em + std::max((size.x - em * 2.0f) * part, em * 0.5f), y + em * 0.5f), IM_COL32(90, 160, 255, 255), em * 0.25f);
	}

	// Once the frame is complete: draws it into the picture of the video, then gives the window the progress to show
	void App::movie_picture()
	{
		Movie& m = *_movie;
		ImDrawData* data = ImGui::GetDrawData();
		m.target->draw(data);
		if (m.settle > 0)
			m.settle--;
		else if (m.done < m.total)
		{
			std::vector<uint8_t> rgba;
			m.target->read(rgba);
			// the samples heard while this picture is shown; no drift, even when they do not fall on whole numbers
			const int64_t from = m.done * media::sound_rate / m.fps, to = (m.done + 1) * media::sound_rate / m.fps;
			std::vector<float> mix((size_t)(to - from) * media::sound_channels, 0.0f);
			media::offline::advance(mix.data(), (int)(to - from));
			media::sound::mix(mix.data(), (int)(to - from));
			m.encoder.add(std::move(rgba), std::move(mix));
			m.done++;
		}

		data->CmdLists.clear();
		data->CmdListsCount = data->TotalIdxCount = data->TotalVtxCount = 0;
		data->DisplaySize = m.window;
		int w = 0, h = 0;
		glfwGetFramebufferSize(_window.handle(), &w, &h);
		data->FramebufferScale = m.window.x > 0.0f ? ImVec2(w / m.window.x, h / m.window.y) : ImVec2(1.0f, 1.0f);
		if (m.overlay.CmdBuffer.Size > 0 && m.window.x > 0.0f)
			data->AddDrawList(&m.overlay);
	}

	// At the start of a frame; true when the export has just ended
	bool App::movie_ended()
	{
		if (!_movie)
			return false;
		if (!_player->playback().playing || _movie->cancelled)
			finish_movie(true);
		else if (_movie->done >= _movie->total || _movie->encoder.failed())
			finish_movie(false);
		else
			return false;
		return true;
	}

	void App::cancel_movie()
	{
		if (_movie)
			_movie->cancelled = true;
	}

	// Choice of the size and of the rhythm, then of the file
	void App::movie_window()
	{
		if (_open_movie)
		{
			ImGui::OpenPopup("###movie");
			_open_movie = false;
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal((std::string(TR("DLG_MOVIE")) + "###movie").c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
			return;
		const float em = ImGui::GetFontSize();
		bool changed = false, go = false;
		ImGui::SetNextItemWidth(em * 12.0f);
		const bool vertical = _prefs.movie_vertical;
		auto size_text = [&](int h) { return vertical ? std::to_string(h) + " x " + std::to_string(h * 16 / 9 / 2 * 2) : std::to_string(h * 16 / 9) + " x " + std::to_string(h); };
		if (ImGui::BeginCombo(TR("MOVIE_SIZE"), size_text(_prefs.movie_height).c_str()))
		{
			for (int h : { 720, 1080, 1440, 2160 })
				if (ImGui::Selectable(size_text(h).c_str(), h == _prefs.movie_height))
					_prefs.movie_height = h, changed = true;
			ImGui::EndCombo();
		}
		changed |= ImGui::Checkbox(TR("MOVIE_VERTICAL"), &_prefs.movie_vertical);
		if (_prefs.movie_vertical)
			changed |= ImGui::Checkbox(TR("MOVIE_MARGINS"), &_prefs.movie_margins);
		if (!_recording.empty())
			changed |= ImGui::Checkbox(TR("MOVIE_AUTO"), &_prefs.movie_auto);
		else
			ImGui::TextDisabled("%s", TR("MOVIE_AUTO_NOTE"));
		// music: a sound file, looped under the video
		{
			const auto base = fs::u8path(_prefs.movie_music).filename().u8string();
			const std::string name = _prefs.movie_music.empty() ? std::string(TR("MOVIE_MUSIC_NONE")) : std::string(base.begin(), base.end());
			ImGui::AlignTextToFramePadding();
			ImGui::Text("%s: %s", TR("MOVIE_MUSIC"), name.c_str());
			ImGui::SameLine();
			if (ImGui::Button(TR("MOVIE_MUSIC_CHOOSE")))
			{
				const std::string filter = std::string(TR("FILTER_SOUND")) + '\0' + "*.mp3;*.wav;*.m4a;*.wma;*.aac" + '\0' + '\0';
				const std::string file = platform::open_file_dialog(filter.c_str());
				if (!file.empty())
					_prefs.movie_music = file, changed = true;
			}
			if (!_prefs.movie_music.empty())
			{
				ImGui::SameLine();
				if (ImGui::Button(TR("MOVIE_MUSIC_REMOVE")))
					_prefs.movie_music.clear(), changed = true;
			}
		}
		ImGui::SetNextItemWidth(em * 12.0f);
		if (ImGui::BeginCombo(TR("MOVIE_FPS"), std::to_string(_prefs.movie_fps).c_str()))
		{
			for (int fps : { 25, 30, 50, 60 })
				if (ImGui::Selectable(std::to_string(fps).c_str(), fps == _prefs.movie_fps))
					_prefs.movie_fps = fps, changed = true;
			ImGui::EndCombo();
		}
		changed |= ImGui::Checkbox(TR("REC_POINTER"), &_prefs.playback_pointer);
		if (changed)
			save_preferences();
		ImGui::Spacing();
		go = ImGui::Button(TR("MOVIE_EXPORT"));
		ImGui::SameLine();
		if (go || ImGui::Button(TR("BTN_CANCEL")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		if (go)
			export_movie();
	}
}
