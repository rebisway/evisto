// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/presentation.h"
#include "model/fields.h"
#include "export/pdf.h"
#include "export/printer.h"
#include <functional>
#include <memory>

namespace ui
{

	// PDF, PNG and video export jobs.
	class ExportManager
	{
	public:
		struct Movie;
		void movie_margins(float& left, float& top, float& right, float& bottom) const;
		double movie_time(double now) const;
		void encode_picture();
		static void finish_video(Movie& movie, bool cancelled, const std::function<void(const std::string&, bool)>& report);
		std::shared_ptr<Movie> movie;				// while a video is being written
		bool open_movie = false;
		struct Export
		{
			std::string path;
			std::vector<std::pair<int, int>> steps;	// (slide, widget); (-1, -1) = the whole talk
			size_t next = 0;
			exporter::Pdf pdf;
			bool png = false;			// images written to the folder `path` instead of a PDF
			bool slides_only = false;	// one page per slide, each one complete
			int width = 1920, height = 1080;
			size_t written = 0;
			bool alone = false;				// the widget of a step, without its neighbours
			std::unique_ptr<exporter::PrintJob> printer;	// sheets sent to a printer instead of a file
			int settled = 0;			// frames given to the controls of the next page
		};
		std::shared_ptr<Export> job;			// while pages are being written
		bool page_tight = false;					// page_camera frames the selection alone, without margin
		using PageWindows = std::function<bool(int, int, int, int)>;
		using RenderPage = std::function<bool(int, int, int, int, std::vector<uint8_t>&)>;
		using Status = std::function<void(const std::string&, bool)>;
		void queue_steps(const model::Presentation& presentation, const model::Fields& fields, bool slides_only);
		void export_step(const model::Presentation& presentation, int& built, const PageWindows& windows, const RenderPage& render, const Status& report);
	};
}
