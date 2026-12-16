// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Export of a recorded talk as a video: the playback runs as usual, but each frame of the application lasts exactly one
// picture of the video, at its size, and is drawn off screen. The window shows the picture and the progress instead.

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "imgui_impl_opengl3.h"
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
#ifdef __APPLE__
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace platform = imgui_app::platform;
namespace fs = std::filesystem;

namespace ui
{
	static constexpr int settling = 4;					// frames drawn before the first picture: sizes, fonts, textures

	// OpenGL 3 framebuffer objects, loaded at run time
	namespace
	{
		struct Functions
		{
			void (*GenFramebuffers)(GLsizei, GLuint*) = nullptr;
			void (*DeleteFramebuffers)(GLsizei, const GLuint*) = nullptr;
			void (*BindFramebuffer)(GLenum, GLuint) = nullptr;
			void (*FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;

			bool load()
			{
				auto get = [](auto& f, const char* name) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(glfwGetProcAddress(name)); return f != nullptr; };
				return get(GenFramebuffers, "glGenFramebuffers") & get(DeleteFramebuffers, "glDeleteFramebuffers")
					& get(BindFramebuffer, "glBindFramebuffer") & get(FramebufferTexture2D, "glFramebufferTexture2D");
			}
		};
		constexpr GLenum FRAMEBUFFER = 0x8D40, COLOR_ATTACHMENT0 = 0x8CE0;
	}

	struct App::Movie
	{
		std::string path, part;							// the file asked, and the one written until it is complete
		int width = 0, height = 0, fps = 30;
		int settle = settling;
		int64_t done = 0, total = 0;					// pictures
		double started = 0.0;							// real time
		bool cancelled = false;
		media::Encoder encoder;
		Functions gl;
		GLuint texture = 0, framebuffer = 0;
		ImDrawList overlay{ ImGui::GetDrawListSharedData() };	// what the window shows
		ImVec2 window{ 0.0f, 0.0f };
	};

	double App::play_now() const
	{
		return _movie ? (double)_movie->done / _movie->fps : glfwGetTime();
	}

	void App::export_movie(const std::string& path)
	{
		if (_presenting || _export || _movie || _recording.empty() || _presentation.slides.empty() || !media::Encoder::available())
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
		m.height = std::clamp(_prefs.movie_height, 240, 2160) / 2 * 2;
		m.width = m.height * 16 / 9 / 2 * 2;
		m.fps = std::clamp(_prefs.movie_fps, 10, 60);
		m.total = std::max<int64_t>((int64_t)std::ceil(_recording.duration * m.fps), 1);
		if (!m.gl.load())
		{
			status(i18n::fmt(TR("MSG_EXPORT_FAILED_MOVIE"), file.c_str()), true);
			return;
		}
		glGenTextures(1, &m.texture);
		glBindTexture(GL_TEXTURE_2D, m.texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m.width, m.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		m.gl.GenFramebuffers(1, &m.framebuffer);

		media_clear();									// opened again out of real time
		media::offline::start();
		media::sound::set_offline(true);
		_movie = movie;
		start_playback();
		m.started = glfwGetTime();
		m.encoder.open(m.part, m.width, m.height, m.fps);
		glfwSwapInterval(0);							// as fast as the pictures are encoded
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
		glfwSwapInterval(1);
		const bool written = m->encoder.close() && !cancelled;
		m->gl.DeleteFramebuffers(1, &m->framebuffer);
		glDeleteTextures(1, &m->texture);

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
		// OpenGL rows start at the bottom
		dl.AddImage((ImTextureID)(intptr_t)m.texture, a, ImVec2(a.x + m.width * k, a.y + m.height * k), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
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
		GLint previous = 0;
		glGetIntegerv(0x8CA6, &previous);				// GL_FRAMEBUFFER_BINDING
		m.gl.BindFramebuffer(FRAMEBUFFER, m.framebuffer);
		m.gl.FramebufferTexture2D(FRAMEBUFFER, COLOR_ATTACHMENT0, GL_TEXTURE_2D, m.texture, 0);
		glViewport(0, 0, m.width, m.height);
		glDisable(GL_SCISSOR_TEST);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		ImGui_ImplOpenGL3_RenderDrawData(data);
		if (m.settle > 0)
			m.settle--;
		else if (m.done < m.total)
		{
			std::vector<uint8_t> rgba((size_t)m.width * m.height * 4);
			glPixelStorei(GL_PACK_ALIGNMENT, 4);
			glReadPixels(0, 0, m.width, m.height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
			// the samples heard while this picture is shown; no drift, even when they do not fall on whole numbers
			const int64_t from = m.done * media::sound_rate / m.fps, to = (m.done + 1) * media::sound_rate / m.fps;
			std::vector<float> mix((size_t)(to - from) * media::sound_channels, 0.0f);
			media::offline::advance(mix.data(), (int)(to - from));
			media::sound::mix(mix.data(), (int)(to - from));
			m.encoder.add(std::move(rgba), std::move(mix));
			m.done++;
		}
		m.gl.BindFramebuffer(FRAMEBUFFER, (GLuint)previous);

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
		if (!_playing || _movie->cancelled)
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
		const std::string size = std::to_string(_prefs.movie_height * 16 / 9) + " x " + std::to_string(_prefs.movie_height);
		if (ImGui::BeginCombo(TR("MOVIE_SIZE"), size.c_str()))
		{
			for (int h : { 720, 1080, 1440, 2160 })
				if (ImGui::Selectable((std::to_string(h * 16 / 9) + " x " + std::to_string(h)).c_str(), h == _prefs.movie_height))
					_prefs.movie_height = h, changed = true;
			ImGui::EndCombo();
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
