// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A page of a PDF file in an image widget: the file is kept in the assets, and the page, drawn as a picture, is a file of the
// assets too, named after the PDF and the page. Choosing another page draws it (once) and gives it to the widget.

#include "app/app.h"
#include "common/portable.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "imgui_app_platform.h"
#include "devices/media/pdf_render.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace platform = imgui_app::platform;

namespace ui
{
	static constexpr int render_width = 1800;			// pixels of a page drawn

	// Size of a PNG file from its header; false when it is not one
	static bool png_size(const std::string& path, int& w, int& h)
	{
		std::ifstream in(portable::utf8_path(path), std::ios::binary);
		unsigned char head[24] = {};
		if (!in.read((char*)head, sizeof(head)) || head[1] != 'P' || head[2] != 'N' || head[3] != 'G')
			return false;
		w = head[16] << 24 | head[17] << 16 | head[18] << 8 | head[19];
		h = head[20] << 24 | head[21] << 16 | head[22] << 8 | head[23];
		return w > 0 && h > 0;
	}

	int App::pdf_pages(const std::string& relative)
	{
		const auto it = _pdf_pages.find(relative);
		if (it != _pdf_pages.end())
			return it->second;
		std::string error;
		const int count = media::pdf::page_count(_presentation.path_of(relative), error);
		if (count == 0)
			Logger::warning("PDF " + relative + ": " + error);
		return _pdf_pages[relative] = count;
	}

	// The picture of a page, in the assets; empty when it cannot be drawn
	std::string App::pdf_page_file(const std::string& pdf, int page)
	{
		std::string stem = platform::file_name(pdf);
		if (const size_t dot = stem.rfind('.'); dot != std::string::npos && dot > 0)
			stem.resize(dot);
		const std::string relative = std::string(model::Presentation::assets_folder) + "/" + stem + "-page-" + std::to_string(page) + ".png";
		if (platform::exists(_presentation.path_of(relative)))
			return relative;
		std::string error;
		platform::make_directories(_presentation.path_of(model::Presentation::assets_folder));
		if (!media::pdf::render_page(_presentation.path_of(pdf), page, render_width, _presentation.path_of(relative), error))
		{
			Logger::error("PDF " + pdf + " page " + std::to_string(page) + ": " + error);
			status(i18n::fmt(TR("MSG_PDF_FAILED"), platform::file_name(pdf).c_str()), true);
			return "";
		}
		return relative;
	}

	bool App::set_pdf_page(model::ImageWidget& image, int page)
	{
		const int count = pdf_pages(image.pdf);
		page = std::clamp(page, 1, std::max(count, 1));
		const std::string file = pdf_page_file(image.pdf, page);
		if (file.empty())
			return false;
		image.page = page, image.file = file;
		// the frame follows the proportions of the new page, at the same width
		int w = 0, h = 0;
		if (png_size(_presentation.path_of(file), w, h))
			image.frame.h = image.frame.w * (float)h / (float)w;
		touch();
		return true;
	}

	// A new image widget holding a page of a PDF; asks for the file when none is given
	bool App::add_pdf(const std::string& path, int page)
	{
		if (!media::pdf::available() || _slide < 0 || _slide >= (int)_presentation.slides.size())
			return false;
		if (_presentation.folder().empty())
		{
			status(TR("MSG_SAVE_FIRST"));
			if (!save_as())
				return false;
		}
		std::string source = path;
		if (source.empty())
		{
			const std::string filter = std::string(TR("FILTER_PDF")) + '\0' + "*.pdf" + '\0' + '\0';
			source = platform::open_file_dialog(filter.c_str());
			if (source.empty())
				return false;
		}
		std::string error;
		const std::string pdf = _presentation.import_asset(source, error);
		if (pdf.empty())
		{
			Logger::error(error);
			status(i18n::fmt(TR("MSG_IMPORT_FAILED"), source.c_str()), true);
			return false;
		}
		const int count = pdf_pages(pdf);
		if (count == 0)
		{
			status(i18n::fmt(TR("MSG_PDF_FAILED"), platform::file_name(source).c_str()), true);
			return false;
		}
		const std::string file = pdf_page_file(pdf, std::clamp(page, 1, count));
		if (file.empty())
			return false;
		const size_t before = _presentation.slides[_slide].widgets.size();
		_next_image = file;
		add_widget(model::WidgetType::Image);
		auto& widgets = _presentation.slides[_slide].widgets;
		if (widgets.size() <= before || widgets.back()->type() != model::WidgetType::Image)
			return false;
		auto& image = static_cast<model::ImageWidget&>(*widgets.back());
		image.pdf = pdf, image.page = std::clamp(page, 1, count);
		// a page is larger than a picture: it takes the room of a slide's content
		int w = 0, h = 0;
		if (png_size(_presentation.path_of(file), w, h))
		{
			image.frame.w = _presentation.slide_diameter * 0.6f;
			image.frame.h = image.frame.w * (float)h / (float)w;
			image.frame.x = (_presentation.slide_diameter - image.frame.w) * 0.5f;
			image.frame.y = (_presentation.slide_diameter - image.frame.h) * 0.5f;
		}
		touch();
		return true;
	}
}
