// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Export of the talk as a PDF or as PNG images: one page per step (or per slide), each drawn off screen as the audience would see it.

#include "ui/app.h"
#include "ui/channel_manager.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "export/pdf.h"
#include "imgui_app_platform.h"
#include "imgui_app_render.h"
#include "imgui_internal.h"
#include "view/text_trace.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <filesystem>
#include <fstream>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"

namespace ui
{
	namespace platform = imgui_app::platform;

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
		bool slides_only = false;	// one page per slide, each one complete
		int width = page_width, height = page_height;
		size_t written = 0;
		int settled = 0;			// frames given to the controls of the next page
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
		_export->slides_only = slides_only;
		_export->steps.push_back({ -1, -1 });
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			if (!_presentation.slides[s].visible)
				continue;
			_export->steps.push_back({ s, -1 });
			// on a slide that stays whole, a step which brings nothing would repeat the page before it
			bool brings = false;
			if (!slides_only)
				for (int k = 0; k < (int)_presentation.slides[s].widgets.size(); k++)
					if (const model::Widget& w = *_presentation.slides[s].widgets[k]; w.visible && _channels->fields().holds(w.visible_if))
					{
						brings |= w.appear != model::Appear::None;
						if (!w.focusable)
							continue;
						if (brings || !_presentation.slides[s].still)
							_export->steps.push_back({ s, k });
						brings = false;
					}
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
			const auto [slide, widget] = e.steps[e.next];
			_page_built = e.slides_only ? INT_MAX : widget;	// a step shows what the talk has built so far
			const int shown = slide >= 0 && _presentation.slides[slide].still ? -1 : widget;		// what the page frames
			if (e.settled < page_settle && page_windows(slide, shown, e.width, e.height))
			{
				e.settled++;
				return;
			}
			e.next++, e.settled = 0;
			std::vector<uint8_t> rgba;
			std::vector<exporter::PageText> texts;
			bool drawn;
			{
				view::TextTrace trace;
				drawn = render_page(slide, shown, e.width, e.height, rgba);
				_page_built = INT_MAX;
				for (view::TracedText& t : trace.texts)
					if (!e.png && t.base.x < e.width && t.base.y > 0.0f && t.base.y < e.height + t.size)
						texts.push_back({ std::move(t.text), t.base.x, t.base.y, t.size, t.width, t.angle, std::move(t.advances) });
			}
			if (drawn)
			{
				if (!e.png)
					e.pdf.add_page(rgba.data(), e.width, e.height, page_width_pt, std::move(texts));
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
		return imgui_app::render::read_window(rgba, width, height);
	}

	void App::draw_offscreen(imgui_app::render::Target& target, int width, int height, const std::function<void(ImDrawList*)>& fill)
	{
		ImDrawList dl(ImGui::GetDrawListSharedData());
		dl._ResetForNewFrame();
		dl.PushTexture(ImGui::GetIO().Fonts->TexRef);
		dl.PushClipRect(ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
		fill(&dl);

		ImDrawData data;
		data.Valid = true;
		data.DisplayPos = ImVec2(0.0f, 0.0f);
		data.DisplaySize = ImVec2((float)width, (float)height);
		data.FramebufferScale = ImVec2(1.0f, 1.0f);
		// the textures of the atlas itself: the glyphs baked for this page are uploaded first, also when they made it grow. The list
		// of ImGui is the one of the previous frame until the end of this one, with textures freed since.
		ImVector<ImTextureData*> textures = ImGui::GetIO().Fonts->TexList;
		data.Textures = &textures;
		data.AddDrawList(&dl);
		target.draw(&data);
	}

	bool App::blurred(const ImVec2& size, float radius, const view::Renderer::Scene& scene, view::Renderer::Picture& out)
	{
		const int frame = ImGui::GetFrameCount();
		// given back a while after their last use
		std::erase_if(_blurs, [&](const Blur& b) { return b.used < frame - 120; });
		auto it = std::find_if(_blurs.begin(), _blurs.end(), [&](const Blur& b) { return b.used != frame; });
		Blur& e = it != _blurs.end() ? *it : _blurs.emplace_back();
		e.used = frame;
		// the wider the blur, the smaller the picture can be
		const float res = radius > 12.0f ? 0.25f : radius > 4.0f ? 0.5f : 1.0f;
		const int width = std::max((int)std::ceil(size.x * res), 1), height = std::max((int)std::ceil(size.y * res), 1);
		if (!e.a || width != e.width || height != e.height)
		{
			e.a = imgui_app::render::create_target(width, height), e.b = imgui_app::render::create_target(width, height);
			e.width = width, e.height = height;
		}
		if (!e.a || !e.b || !e.a->valid() || !e.b->valid())
			return false;
		draw_offscreen(*e.a, width, height, [&](ImDrawList* dl) { scene(dl, res); });

		// each picture is the mean of the other one moved around in a disc: the n-th copy counts for 1 / n
		auto average = [&](imgui_app::render::Target& from, imgui_app::render::Target& to, float r, float phase) {
			draw_offscreen(to, width, height, [&](ImDrawList* dl) {
				static constexpr int copies = 20;
				for (int i = 0; i < copies; i++)
				{
					const float d = r * std::sqrt((float)i / (copies - 1)), angle = phase + (float)i * 2.3999632f;
					const ImVec2 o(std::cos(angle) * d, std::sin(angle) * d);
					dl->AddImage(from.texture(), o, ImVec2(o.x + (float)width, o.y + (float)height), from.uv0(), from.uv1(), IM_COL32(255, 255, 255, (255 + i / 2) / (i + 1)));
				}
			});
		};
		average(*e.a, *e.b, radius * res, 0.0f);
		average(*e.b, *e.a, radius * res * 0.6f, 1.1f);
		out = { e.a->texture(), e.a->uv0(), e.a->uv1() };
		return true;
	}

	// The view of a step, framed as the main view frames it
	view::Camera App::page_camera(int slide, int widget, int width, int height) const
	{
		view::Camera cam;
		cam.set_viewport(ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
		const float margin = (float)_prefs.frame_margin;
		if (_page_tight && slide >= 0)
		{
			// the selected widgets alone, close: the thumbnail of a widget file
			ImVec2 lo(FLT_MAX, FLT_MAX), hi(-FLT_MAX, -FLT_MAX);
			for (int i : selection())
			{
				const model::Rect& f = _presentation.slides[slide].widgets[i]->frame;
				const ImVec2 a = _layout.widget_min(slide, f), b = _layout.widget_max(slide, f);
				lo = ImVec2(std::min({ lo.x, a.x, b.x }), std::min({ lo.y, a.y, b.y }));
				hi = ImVec2(std::max({ hi.x, a.x, b.x }), std::max({ hi.y, a.y, b.y }));
			}
			cam.set(_layout.real_view(slide, cam.fit(lo, hi, 0.02f)));
		}
		else if (slide < 0)
			cam.set(cam.fit(_layout.bounds_min, _layout.bounds_max, margin));
		else if (widget < 0)
			cam.set(_layout.real_view(slide, cam.fit(_layout.slide_min(slide), _layout.slide_max(slide), margin)));
		else
		{
			const model::Widget& w = *_presentation.slides[slide].widgets[widget];
			view::View v = cam.fit(_layout.widget_min(slide, w.frame), _layout.widget_max(slide, w.frame), margin, w.angle);
			v.scale /= 1.0f + _presentation.highlight_of(w).zoom;
			cam.set(_layout.real_view(slide, v));
		}
		return cam;
	}

	std::vector<std::pair<bool, double>> App::keep_appearances() const
	{
		std::vector<std::pair<bool, double>> kept;
		for (const auto& slide : _presentation.slides)
			for (const auto& w : slide.widgets)
				kept.push_back({ w->unbuilt, w->appear_start });
		return kept;
	}

	void App::restore_appearances(const std::vector<std::pair<bool, double>>& kept)
	{
		size_t k = 0;
		for (auto& slide : _presentation.slides)
			for (auto& w : slide.widgets)
				if (k < kept.size())
					std::tie(w->unbuilt, w->appear_start) = kept[k++];
	}

	bool App::page_windows(int slide, int widget, int width, int height)
	{
		_live_controls.clear();
		const view::Renderer::FocusState focus = _renderer.focus_state();
		_renderer.show_focus(slide, widget, true);
		const auto kept = keep_appearances();
		update_hidden(true, slide, _page_built, false);	// as in the talk, also from the creation mode
		// the windows are cut at the viewport, which is as large as the page for a moment
		ImGuiViewport* viewport = ImGui::GetMainViewport();
		const ImVec2 pos = viewport->Pos, size = viewport->Size;
		viewport->Pos = ImVec2(0.0f, 0.0f), viewport->Size = ImVec2((float)width, (float)height);
		live_windows(page_camera(slide, widget, width, height), slide, widget, true, true);
		viewport->Pos = pos, viewport->Size = size;
		restore_appearances(kept);
		update_hidden(!_editing);
		_renderer.restore_focus(focus);
		_page_frame = ImGui::GetFrameCount();
		return !_live_controls.empty();
	}

	bool App::write_thumbnail(const std::string& folder)
	{
		constexpr int width = 480, height = 300;
		std::vector<uint8_t> rgba;
		if (_presentation.slides.empty())
			return true;
		if (!render_page(-1, -1, width, height, rgba))
			return false;
		for (size_t i = 3; i < rgba.size(); i += 4)
			rgba[i] = 255;
		std::string png;
		stbi_write_png_to_func([](void* out, void* data, int size) { static_cast<std::string*>(out)->append((const char*)data, size); },
			&png, width, height, 4, rgba.data(), width * 4);
		std::ofstream out(std::filesystem::u8path(folder) / model::Presentation::thumbnail_name, std::ios::binary);
		return (bool)out.write(png.data(), (std::streamsize)png.size());
	}

	bool App::render_page(int slide, int widget, int width, int height, std::vector<uint8_t>& rgba)
	{
		const view::Camera cam = page_camera(slide, widget, width, height);
		page_windows(slide, widget, width, height);

		// drawn into a picture of the size of the page, then read back
		const std::unique_ptr<imgui_app::render::Target> target = imgui_app::render::create_target(width, height);
		if (!target || !target->valid())
			return false;
		draw_offscreen(*target, width, height, [&](ImDrawList* dl) {
			dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height), to_imgui(_prefs.background));
			_renderer.draw_background(dl, _presentation, _textures, ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
			const view::Renderer::FocusState focus = _renderer.focus_state();
			_renderer.show_focus(slide, widget, true);
			const auto kept = keep_appearances();
			update_hidden(true, slide, _page_built, false);	// as in the talk, also from the creation mode
			_renderer.draw(dl, cam, _layout, _presentation, _textures, _prefs.background);
			restore_appearances(kept);
			update_hidden(!_editing);
			_renderer.restore_focus(focus);
			for (const LiveControls& c : _live_controls)
				draw_live(dl, c.window, c.window->Pos, 1.0f, ImVec2((float)width, (float)height));
		});
		_live_controls.clear();
		return target->read(rgba);
	}
}
