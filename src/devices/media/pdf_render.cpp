// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "devices/media/pdf_render.h"
#include "common/portable.h"

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winrt/Windows.Data.Pdf.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <thread>

#pragma comment(lib, "runtimeobject.lib")

namespace winrt_pdf = winrt::Windows::Data::Pdf;

namespace media::pdf
{
	namespace
	{
		// The calls of Windows.Data.Pdf wait for asynchronous operations, which the thread of the interface must not do: they run
		// on a thread of their own, in the multithreaded apartment
		bool on_worker(std::string& error, const std::function<void()>& work)
		{
			std::string failure;
			std::thread worker([&] {
				try
				{
					winrt::init_apartment(winrt::apartment_type::multi_threaded);
					work();
				}
				catch (const winrt::hresult_error& e)
				{
					failure = winrt::to_string(e.message());
					if (failure.empty())
						failure = "PDF error";
				}
				catch (const std::exception& e)
				{
					failure = e.what();
				}
			});
			worker.join();
			if (!failure.empty())
				error = failure;
			return failure.empty();
		}

		winrt_pdf::PdfDocument open(const std::string& path)
		{
			const std::filesystem::path p = std::filesystem::absolute(portable::utf8_path(path));
			const auto file = winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(p.wstring()).get();
			return winrt_pdf::PdfDocument::LoadFromFileAsync(file).get();
		}
	}

	bool available()
	{
		return true;
	}

	int page_count(const std::string& path, std::string& error)
	{
		int count = 0;
		if (!on_worker(error, [&] { count = (int)open(path).PageCount(); }))
			return 0;
		return count;
	}

	bool render_page(const std::string& path, int page, int width, const std::string& png, std::string& error)
	{
		return on_worker(error, [&] {
			const winrt_pdf::PdfDocument document = open(path);
			if (page < 1 || page > (int)document.PageCount())
				throw std::runtime_error("no such page");
			const winrt_pdf::PdfPage p = document.GetPage((uint32_t)page - 1);
			winrt_pdf::PdfPageRenderOptions options;
			options.DestinationWidth((uint32_t)std::clamp(width, 64, 8000));
			winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
			p.RenderToStreamAsync(stream, options).get();
			const uint32_t size = (uint32_t)stream.Size();
			winrt::Windows::Storage::Streams::DataReader reader(stream.GetInputStreamAt(0));
			reader.LoadAsync(size).get();
			std::string bytes(size, '\0');
			reader.ReadBytes(winrt::array_view<uint8_t>((uint8_t*)bytes.data(), (uint8_t*)bytes.data() + size));
			std::ofstream out(portable::utf8_path(png), std::ios::binary);
			out.write(bytes.data(), (std::streamsize)bytes.size());
			if (!out)
				throw std::runtime_error("cannot write " + png);
		});
	}
}

#else

#include <poppler-document.h>
#include <poppler-page.h>
#include <poppler-page-renderer.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace media::pdf
{
	namespace
	{
		std::unique_ptr<poppler::document> open(const std::string& path, std::string& error)
		{
			std::unique_ptr<poppler::document> doc(poppler::document::load_from_file(path));
			if (!doc || doc->is_locked()) { error = "Cannot open PDF"; return {}; }
			return doc;
		}
	}
	bool available() { return poppler::page_renderer::can_render(); }
	int page_count(const std::string& path, std::string& error)
	{
		auto doc = open(path, error);
		return doc ? doc->pages() : 0;
	}
	bool render_page(const std::string& path, int page, int width, const std::string& png, std::string& error)
	{
		auto doc = open(path, error);
		if (!doc) return false;
		if (page < 1 || page > doc->pages()) { error = "No such PDF page"; return false; }
		std::unique_ptr<poppler::page> contents(doc->create_page(page - 1));
		if (!contents) { error = "Cannot read PDF page"; return false; }
		const auto rect = contents->page_rect();
		if (rect.width() <= 0 || rect.height() <= 0) { error = "Invalid PDF page size"; return false; }
		const double dpi = 72.0 * std::clamp(width, 64, 8000) / rect.width();
		if (!std::isfinite(dpi) || rect.height() * dpi / 72.0 > 16000) { error = "PDF page is too large"; return false; }
		poppler::page_renderer renderer;
		renderer.set_render_hint(poppler::page_renderer::antialiasing);
		renderer.set_render_hint(poppler::page_renderer::text_antialiasing);
		const auto image = renderer.render_page(contents.get(), dpi, dpi);
		if (!image.is_valid() || !image.save(png, "png")) { error = "Cannot render PDF page"; return false; }
		return true;
	}
}
#endif
