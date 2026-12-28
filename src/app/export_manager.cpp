// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/export_movie_state.h"
#include "common/portable.h"
#include "devices/media/offline.h"
#include "devices/media/sound.h"

#include "common/i18n.h"
#include "common/logger.h"
#include "view/text_trace.h"
#include <climits>
#include <cstdio>
#include <filesystem>
#include <fstream>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb/stb_image_write.h"

namespace ui
{
	static constexpr int page_settle = 3;
	static constexpr float page_width_pt = 960.0f;
	void ExportManager::queue_steps(const model::Presentation& _presentation, const model::Fields& fields, bool slides_only)
	{
		job->slides_only = slides_only;
		job->steps.push_back({ -1, -1 });
		for (int s = 0; s < (int)_presentation.slides.size(); s++)
		{
			if (!_presentation.slides[s].visible)
				continue;
			job->steps.push_back({ s, -1 });
			// on a slide that stays whole, a step which brings nothing would repeat the page before it
			bool brings = false;
			if (!slides_only)
				for (int k : _presentation.slides[s].step_order())
					if (const model::Widget& w = *_presentation.slides[s].widgets[k]; fields.holds(w.visible_if) && !_presentation.hidden_layers.count(w.layer))
					{
						brings |= w.appear != model::Appear::None;
						if (!w.focusable)
							continue;
						if (brings || !_presentation.slides[s].still)
							job->steps.push_back({ s, k });
						brings = false;
					}
		}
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

	void ExportManager::export_step(const model::Presentation& _presentation, int& _page_built,
		const PageWindows& page_windows, const RenderPage& render_page, const Status& report)
	{
		if (!job)
			return;
		Export& e = *job;
		if (e.next < e.steps.size())
		{
			const auto [slide, widget] = e.steps[e.next];
			_page_built = e.slides_only ? INT_MAX : widget;	// a step shows what the talk has built so far
			const int shown = slide >= 0 && _presentation.slides[slide].still && !e.alone ? -1 : widget;		// what the page frames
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
				std::vector<std::pair<model::Widget*, bool>> others;
				if (e.alone)
					for (int k = 0; k < (int)_presentation.slides[slide].widgets.size(); k++)
						if (model::Widget& w = *_presentation.slides[slide].widgets[k]; k != widget)
							others.emplace_back(&w, w.visible), w.visible = false;
				drawn = render_page(slide, shown, e.width, e.height, rgba);
				for (auto& [w, visible] : others)
					w->visible = visible;
				_page_built = INT_MAX;
				for (view::TracedText& t : trace.texts)
					if (!e.png && t.base.x < e.width && t.base.y > 0.0f && t.base.y < e.height + t.size)
						texts.push_back({ std::move(t.text), t.base.x, t.base.y, t.size, t.width, t.angle, std::move(t.advances) });
			}
			if (drawn)
			{
				if (e.printer)
					e.written += e.printer->page(rgba.data(), e.width, e.height);
				else if (!e.png)
					e.pdf.add_page(rgba.data(), e.width, e.height, page_width_pt, std::move(texts));
				else
				{
					for (size_t i = 3; i < rgba.size(); i += 4)
						rgba[i] = 255;
					const std::filesystem::path file = portable::utf8_path(e.path) / png_name(e.next, slide, widget);
					// encoded in memory, so that a path with accents is opened through the wide-character API
					std::string png;
					stbi_write_png_to_func([](void* out, void* data, int size) { static_cast<std::string*>(out)->append((const char*)data, size); },
						&png, e.width, e.height, 4, rgba.data(), e.width * 4);
					std::ofstream out(file, std::ios::binary);
					if (out.write(png.data(), (std::streamsize)png.size()))
						e.written++;
				}
			}
			report(i18n::fmt(TR(e.printer ? "MSG_PRINTING" : e.png ? "MSG_EXPORTING_PNG" : "MSG_EXPORTING"), (int)e.next, (int)e.steps.size()), false);
			return;
		}
		std::string error;
		if (e.printer)
		{
			const bool sent = e.printer->close() && e.written == e.steps.size();
			if (!sent)
				Logger::error("printing: a sheet could not be sent");
			report(TR(sent ? "MSG_PRINTED" : "MSG_PRINT_FAILED"), !sent);
		}
		else if (e.png)
		{
			if (e.written == e.steps.size())
			{
				Logger::success("PNG: " + e.path);
				report(i18n::fmt(TR("MSG_EXPORTED_PNG"), (int)e.written, e.path.c_str()), false);
			}
			else
			{
				Logger::error("PNG export: an image could not be written to " + e.path);
				report(i18n::fmt(TR("MSG_EXPORT_FAILED_PNG"), e.path.c_str()), true);
			}
		}
		else if (e.pdf.pages() == e.steps.size() && e.pdf.save(e.path, _presentation.title, error))
		{
			Logger::success("PDF: " + e.path);
			report(i18n::fmt(TR("MSG_EXPORTED"), e.path.c_str()), false);
		}
		else
		{
			Logger::error("PDF export: " + (error.empty() ? std::string("a page could not be drawn") : error));
			report(i18n::fmt(TR("MSG_EXPORT_FAILED"), e.path.c_str()), true);
		}
		job.reset();
	}

	void ExportManager::movie_margins(float& left, float& top, float& right, float& bottom) const
	{
		left = top = right = bottom = 0.0f;
		if (movie && movie->margins)
			left = 0.06f, right = 0.10f, top = 0.12f, bottom = 0.20f;
	}

	double ExportManager::movie_time(double now) const
	{
		return movie ? (double)movie->done / movie->fps : now;
	}

	void ExportManager::finish_video(Movie& m, bool cancelled, const std::function<void(const std::string&, bool)>& report)
	{
		const bool written = m.encoder.close() && !cancelled;
		m.target.reset();

		std::error_code ec;
		const std::filesystem::path part = portable::utf8_path(m.part);
		if (written)
			std::filesystem::rename(part, portable::utf8_path(m.path), ec);
		if (!written || ec)
		{
			std::error_code ignored;
			std::filesystem::remove(part, ignored);
		}
		if (written && !ec)
		{
			Logger::success("Video: " + m.path);
			report(i18n::fmt(TR("MSG_EXPORTED_MOVIE"), m.path.c_str()), false);
		}
		else if (cancelled)
			report(TR("MSG_MOVIE_CANCELLED"), false);
		else
		{
			Logger::error("Video export: " + (ec ? "cannot write " + m.path : m.encoder.error()));
			report(i18n::fmt(TR("MSG_EXPORT_FAILED_MOVIE"), m.path.c_str()), true);
		}
	}

	void ExportManager::encode_picture()
	{
		Movie& m = *movie;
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
	}
}
