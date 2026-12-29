// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Export of the talk as a PDF or as PNG images: one page per step (or per slide), each drawn off screen as the audience would see it.

#include "app/app.h"
#include "settings/preferences.h"
#include "view/renderer.h"
#include "common/portable.h"
#include "app/export_manager.h"
#include "app/runtime/channel_manager.h"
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
		_export_manager->job = std::make_shared<ExportManager::Export>();
		_export_manager->job->path = file;
		queue_steps(slides_only);
	}

	void App::queue_steps(bool slides_only) { _export_manager->queue_steps(_presentation, _channels->fields(), slides_only); }

	void App::export_png(const std::string& path, bool slides_only, int width)
	{
		const std::string folder = path.empty() ? platform::open_folder_dialog() : path;
		if (folder.empty())
			return;
		std::error_code ec;
		std::filesystem::create_directories(portable::utf8_path(folder), ec);
		_export_manager->job = std::make_shared<ExportManager::Export>();
		_export_manager->job->path = folder;
		_export_manager->job->png = true;
		_export_manager->job->width = std::clamp(width > 0 ? width : _prefs.png_width, 160, 7680);
		_export_manager->job->height = _export_manager->job->width * 9 / 16;
		queue_steps(slides_only);
	}

	// One page per frame, so the window stays alive and shows the progress
	void App::export_step()
	{
		_export_manager->export_step(_presentation, _page_built,
			[this](int slide, int widget, int width, int height) { return page_windows(slide, widget, width, height); },
			[this](int slide, int widget, int width, int height, std::vector<uint8_t>& rgba) { return render_page(slide, widget, width, height, rgba); },
			[this](const std::string& text, bool error) { status(text, error); });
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
		// a picture drawn once must hold all its images
		const bool progressive = _textures.progressive();
		_textures.set_progressive(false);
		fill(&dl);
		_textures.set_progressive(progressive);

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

	bool App::blurred(const ImVec2& size, float radius, const view::Renderer::Scene& scene, view::BlurredPicture& out)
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
		if (_export_manager->page_tight && slide >= 0)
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
		else if (_export_manager->job && _export_manager->job->alone && slide >= 0 && widget >= 0)
		{
			const model::Widget& w = *_presentation.slides[slide].widgets[widget];
			cam.set(_layout.real_view(slide, cam.fit(_layout.widget_min(slide, w.frame), _layout.widget_max(slide, w.frame), 0.02f, w.angle)));
		}
		else if (slide < 0)
			cam.set(cam.fit(_layout.bounds_min, _layout.bounds_max, margin));
		else if (widget < 0)
			cam.set(_layout.real_view(slide, cam.fit(_layout.slide_min(slide), _layout.slide_max(slide), margin)));
		else
		{
			const model::Widget& w = *_presentation.slides[slide].widgets[widget];
			const model::Widget::Place at = w.place();
			view::View v = cam.fit(_layout.widget_min(slide, at.frame), _layout.widget_max(slide, at.frame), margin, at.angle);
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
		const view::Renderer::FocusState focus = _renderer->focus_state();
		_renderer->show_focus(slide, widget, true);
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
		_renderer->restore_focus(focus);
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
		std::ofstream out(portable::utf8_path(folder) / model::Presentation::thumbnail_name, std::ios::binary);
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
			_renderer->draw_background(dl, _presentation, _textures, ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height));
			const view::Renderer::FocusState focus = _renderer->focus_state();
			_renderer->show_focus(slide, widget, true);
			const auto kept = keep_appearances();
			update_hidden(true, slide, _page_built, false);	// as in the talk, also from the creation mode
			_renderer->draw(dl, cam, _layout, _presentation, _textures, _prefs.background);
			restore_appearances(kept);
			update_hidden(!_editing);
			_renderer->restore_focus(focus);
			for (const LiveControls& c : _live_controls)
				draw_live(dl, c.window, c.window->Pos, 1.0f, ImVec2((float)width, (float)height));
		});
		_live_controls.clear();
		return target->read(rgba);
	}
}
