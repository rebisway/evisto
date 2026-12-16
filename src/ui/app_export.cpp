// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Export of the talk as a PDF or as PNG images: one page per step (or per slide), each drawn off screen as the audience would see it.

#include "ui/app.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "export/pdf.h"
#include "imgui_app_platform.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"

namespace ui
{
	namespace platform = imgui_app::platform;

	// OpenGL 3 framebuffer objects, loaded at run time
	namespace gl
	{
		using GLuint = unsigned int;
		using GLenum = unsigned int;
		using GLint = int;
		using GLsizei = int;
		constexpr GLenum FRAMEBUFFER = 0x8D40, COLOR_ATTACHMENT0 = 0x8CE0, FRAMEBUFFER_COMPLETE = 0x8CD5, FRAMEBUFFER_BINDING = 0x8CA6;
		constexpr GLenum TEXTURE_2D = 0x0DE1, RGBA = 0x1908, RGBA8 = 0x8058, UNSIGNED_BYTE = 0x1401;

		struct Functions
		{
			void (*GenFramebuffers)(GLsizei, GLuint*) = nullptr;
			void (*DeleteFramebuffers)(GLsizei, const GLuint*) = nullptr;
			void (*BindFramebuffer)(GLenum, GLuint) = nullptr;
			void (*FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
			GLenum (*CheckFramebufferStatus)(GLenum) = nullptr;
			void (*GenTextures)(GLsizei, GLuint*) = nullptr;
			void (*DeleteTextures)(GLsizei, const GLuint*) = nullptr;
			void (*BindTexture)(GLenum, GLuint) = nullptr;
			void (*TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
			void (*ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = nullptr;
			void (*GetIntegerv)(GLenum, GLint*) = nullptr;

			bool load()
			{
				if (GenFramebuffers)
					return true;
				auto get = [](auto& f, const char* name) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(glfwGetProcAddress(name)); return f != nullptr; };
				return get(GenFramebuffers, "glGenFramebuffers") & get(DeleteFramebuffers, "glDeleteFramebuffers")
					& get(BindFramebuffer, "glBindFramebuffer") & get(FramebufferTexture2D, "glFramebufferTexture2D")
					& get(CheckFramebufferStatus, "glCheckFramebufferStatus") & get(GenTextures, "glGenTextures")
					& get(DeleteTextures, "glDeleteTextures") & get(BindTexture, "glBindTexture") & get(TexImage2D, "glTexImage2D")
					& get(ReadPixels, "glReadPixels") & get(GetIntegerv, "glGetIntegerv");
			}
		};
		static Functions f;
	}

	static ImU32 to_imgui(uint32_t rgba)
	{
		return IM_COL32(rgba >> 24 & 0xFF, rgba >> 16 & 0xFF, rgba >> 8 & 0xFF, rgba & 0xFF);
	}

	static constexpr int page_width = 1920, page_height = 1080;	// pixels of a page
	static constexpr float page_width_pt = 960.0f;				// 13.33 inches, the width of a widescreen slide

	struct App::Export
	{
		std::string path;
		std::vector<std::pair<int, int>> steps;	// (slide, widget); (-1, -1) = the whole talk
		size_t next = 0;
		exporter::Pdf pdf;
		bool png = false;			// images written to the folder `path` instead of a PDF
		int width = page_width, height = page_height;
		size_t written = 0;
	};

	void App::export_pdf(const std::string& path, bool slides_only)
	{
		std::string file = path;
		if (file.empty())
		{
			const std::string filter = std::string(TR("FILTER_PDF")) + '\0' + "*.pdf" + '\0' + '\0';
			std::string name = _presentation.title.empty() ? "presentation" : _presentation.title;
			for (char& c : name)
				if (std::string("\\/:*?\"<>|").find(c) != std::string::npos)
					c = '_';
			file = platform::save_file_dialog(filter.c_str(), name + ".pdf");
			if (file.empty())
				return;
		}
		if (file.size() < 4 || file.compare(file.size() - 4, 4, ".pdf") != 0)
			file += ".pdf";
		_export = std::make_shared<Export>();
		_export->path = file;
		queue_steps(slides_only);
	}

	void App::queue_steps(bool slides_only)
	{
		_export->steps.push_back({ -1, -1 });
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			if (!_presentation.slides[s].visible)
				continue;
			_export->steps.push_back({ s, -1 });
			if (!slides_only)
				for (int k = 0; k < (int)_presentation.slides[s].widgets.size(); k++)
					if (const model::Widget& w = *_presentation.slides[s].widgets[k]; w.focusable && w.visible && _fields.holds(w.visible_if))
						_export->steps.push_back({ s, k });
		}
	}

	void App::export_png(const std::string& path, bool slides_only, int width)
	{
		const std::string folder = path.empty() ? platform::open_folder_dialog() : path;
		if (folder.empty())
			return;
		std::error_code ec;
		std::filesystem::create_directories(std::filesystem::u8path(folder), ec);
		_export = std::make_shared<Export>();
		_export->path = folder;
		_export->png = true;
		_export->width = std::clamp(width > 0 ? width : _prefs.png_width, 160, 7680);
		_export->height = _export->width * 9 / 16;
		queue_steps(slides_only);
	}

	// File name of the image of a step: numbered in the order of the talk, so the files sort as the pages of a PDF
	static std::string png_name(size_t number, int slide, int widget)
	{
		char name[64];
		if (slide < 0)
			std::snprintf(name, sizeof name, "%03zu-overview.png", number);
		else if (widget < 0)
			std::snprintf(name, sizeof name, "%03zu-slide-%d.png", number, slide + 1);
		else
			std::snprintf(name, sizeof name, "%03zu-slide-%d-step-%d.png", number, slide + 1, widget + 1);
		return name;
	}

	// One page per frame, so the window stays alive and shows the progress
	void App::export_step()
	{
		if (!_export)
			return;
		Export& e = *_export;
		if (e.next < e.steps.size())
		{
			std::vector<uint8_t> rgba;
			const auto [slide, widget] = e.steps[e.next++];
			if (render_page(slide, widget, e.width, e.height, rgba))
			{
				if (!e.png)
					e.pdf.add_page(rgba.data(), e.width, e.height, page_width_pt);
				else
				{
					for (size_t i = 3; i < rgba.size(); i += 4)
						rgba[i] = 255;
					const std::filesystem::path file = std::filesystem::u8path(e.path) / png_name(e.next, slide, widget);
					// encoded in memory, so that a path with accents is opened through the wide-character API
					std::string png;
					stbi_write_png_to_func([](void* out, void* data, int size) { static_cast<std::string*>(out)->append((const char*)data, size); },
						&png, e.width, e.height, 4, rgba.data(), e.width * 4);
					std::ofstream out(file, std::ios::binary);
					if (out.write(png.data(), (std::streamsize)png.size()))
						e.written++;
				}
			}
			status(i18n::fmt(TR(e.png ? "MSG_EXPORTING_PNG" : "MSG_EXPORTING"), (int)e.next, (int)e.steps.size()));
			return;
		}
		std::string error;
		if (e.png)
		{
			if (e.written == e.steps.size())
			{
				Logger::success("PNG: " + e.path);
				status(i18n::fmt(TR("MSG_EXPORTED_PNG"), (int)e.written, e.path.c_str()));
			}
			else
			{
				Logger::error("PNG export: an image could not be written to " + e.path);
				status(i18n::fmt(TR("MSG_EXPORT_FAILED_PNG"), e.path.c_str()), true);
			}
		}
		else if (e.pdf.pages() == e.steps.size() && e.pdf.save(e.path, _presentation.title, error))
		{
			Logger::success("PDF: " + e.path);
			status(i18n::fmt(TR("MSG_EXPORTED"), e.path.c_str()));
		}
		else
		{
			Logger::error("PDF export: " + (error.empty() ? std::string("a page could not be drawn") : error));
			status(i18n::fmt(TR("MSG_EXPORT_FAILED"), e.path.c_str()), true);
		}
		_export.reset();
	}

	bool read_window(std::vector<uint8_t>& rgba, int& width, int& height)
	{
		const ImGuiIO& io = ImGui::GetIO();
		width = (int)(io.DisplaySize.x * io.DisplayFramebufferScale.x), height = (int)(io.DisplaySize.y * io.DisplayFramebufferScale.y);
		if (width <= 0 || height <= 0 || !gl::f.load())
			return false;
		const size_t row = (size_t)width * 4;
		std::vector<uint8_t> up(row * height);
		gl::f.ReadPixels(0, 0, width, height, gl::RGBA, gl::UNSIGNED_BYTE, up.data());
		// OpenGL rows start at the bottom
		rgba.resize(up.size());
		for (int y = 0; y < height; y++)
			std::copy(up.data() + row * (height - 1 - y), up.data() + row * (height - y), rgba.data() + row * y);
		return true;
	}

	bool App::render_page(int slide, int widget, int width, int height, std::vector<uint8_t>& rgba)
	{
		if (!gl::f.load())
			return false;

		// the view of the step, framed as the main view frames it
		view::Camera cam;
		cam.set_viewport(ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
		const float margin = (float)_prefs.frame_margin;
		if (slide < 0)
			cam.set(cam.fit(_layout.bounds_min, _layout.bounds_max, margin));
		else if (widget < 0)
			cam.set(cam.fit(_layout.slide_min(slide), _layout.slide_max(slide), margin));
		else
		{
			const model::Widget& w = *_presentation.slides[slide].widgets[widget];
			cam.set(cam.fit(_layout.widget_min(slide, w.frame), _layout.widget_max(slide, w.frame), margin, w.angle));
		}

		// the draw list, as the renderer fills it for the main view
		ImDrawList dl(ImGui::GetDrawListSharedData());
		dl._ResetForNewFrame();
		dl.PushTexture(ImGui::GetIO().Fonts->TexRef);
		dl.PushClipRect(ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
		dl.AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height), to_imgui(_prefs.background));
		_renderer.draw_background(&dl, _presentation, _textures, ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
		const view::Renderer::FocusState focus = _renderer.focus_state();
		_renderer.show_focus(slide, widget, true);
		update_hidden(true);							// as in the talk, also from the creation mode
		_renderer.draw(&dl, cam, _layout, _presentation, _textures, _prefs.background);
		update_hidden(!_editing);
		_renderer.restore_focus(focus);

		ImDrawData data;
		data.Valid = true;
		data.DisplayPos = ImVec2(0.0f, 0.0f);
		data.DisplaySize = ImVec2((float)width, (float)height);
		data.FramebufferScale = ImVec2(1.0f, 1.0f);
		// glyphs baked for this page are uploaded first; when they made the atlas grow, its new texture is not in the list of
		// ImGui before the end of the frame
		ImVector<ImTextureData*> textures = ImGui::GetPlatformIO().Textures;
		if (!textures.contains(ImGui::GetIO().Fonts->TexData))
			textures.push_back(ImGui::GetIO().Fonts->TexData);
		data.Textures = &textures;
		data.AddDrawList(&dl);

		// drawn into a texture of the size of the page, then read back
		gl::GLint previous = 0;
		gl::f.GetIntegerv(gl::FRAMEBUFFER_BINDING, &previous);
		gl::GLuint tex = 0, fbo = 0;
		gl::f.GenTextures(1, &tex);
		gl::f.BindTexture(gl::TEXTURE_2D, tex);
		gl::f.TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, width, height, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
		gl::f.GenFramebuffers(1, &fbo);
		gl::f.BindFramebuffer(gl::FRAMEBUFFER, fbo);
		gl::f.FramebufferTexture2D(gl::FRAMEBUFFER, gl::COLOR_ATTACHMENT0, gl::TEXTURE_2D, tex, 0);
		const bool complete = gl::f.CheckFramebufferStatus(gl::FRAMEBUFFER) == gl::FRAMEBUFFER_COMPLETE;
		if (complete)
		{
			ImGui_ImplOpenGL3_RenderDrawData(&data);
			rgba.resize((size_t)width * height * 4);
			gl::f.ReadPixels(0, 0, width, height, gl::RGBA, gl::UNSIGNED_BYTE, rgba.data());
			// OpenGL rows start at the bottom
			const size_t row = (size_t)width * 4;
			std::vector<uint8_t> line(row);
			for (int y = 0; y < height / 2; y++)
			{
				uint8_t* a = rgba.data() + y * row;
				uint8_t* b = rgba.data() + (height - 1 - y) * row;
				std::copy(a, a + row, line.data());
				std::copy(b, b + row, a);
				std::copy(line.data(), line.data() + row, b);
			}
		}
		gl::f.BindFramebuffer(gl::FRAMEBUFFER, (gl::GLuint)previous);
		gl::f.DeleteFramebuffers(1, &fbo);
		gl::f.DeleteTextures(1, &tex);
		return complete;
	}
}
