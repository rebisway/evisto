// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The elements of the media library added to the current slide

#include "app/app.h"
#include "app/object_library.h"
#include "common/i18n.h"
#include "common/logger.h"
#include "model/widgets/content.h"
#include <algorithm>

namespace ui
{
	// Adds a file of the computer to the current slide, as an image or as a drawing according to its type
	bool App::add_media(const std::string& path)
	{
		if (_slide < 0 || _slide >= (int)_presentation.slides.size() || _presentation.slides[_slide].locked || !ObjectLibrary::is_media(path))
			return false;
		const size_t before = _presentation.slides[_slide].widgets.size();
		if (ObjectLibrary::is_drawing(path))
			add_widget(model::WidgetType::Drawing, model::ShapeWidget::Kind::Rectangle, path);
		else
		{
			// the image is copied into the folder of the presentation, which must exist
			if (_presentation.folder().empty())
			{
				status(TR("MSG_SAVE_FIRST"));
				if (!save_as())
					return false;
			}
			std::string error;
			_next_image = _presentation.import_asset(path, error);
			if (_next_image.empty())
			{
				Logger::error(error);
				status(i18n::fmt(TR("MSG_IMPORT_FAILED"), path.c_str()), true);
				return false;
			}
			add_widget(model::WidgetType::Image);
		}
		return _presentation.slides[_slide].widgets.size() > before;
	}

	// Adds an element of the library to the current slide
	bool App::add_object(const std::string& path)
	{
		const size_t before = _slide >= 0 && _slide < (int)_presentation.slides.size() ? _presentation.slides[_slide].widgets.size() : 0;
		if (!add_media(path) || _presentation.slides[_slide].widgets.size() <= before)
			return false;
		// an image of the user keeps the size of any image
		if (_presentation.slides[_slide].widgets.back()->type() != model::WidgetType::Drawing)
			return true;
		// an object is a detail of the slide: a fifth of it, around the same centre
		model::Rect& f = _presentation.slides[_slide].widgets.back()->frame;
		const float side = _presentation.slide_diameter * 0.2f, k = side / std::max(f.w, f.h);
		const float cx = f.x + f.w * 0.5f, cy = f.y + f.h * 0.5f;
		f.w *= k, f.h *= k;
		f.x = cx - f.w * 0.5f, f.y = cy - f.h * 0.5f;
		touch();
		return true;
	}
}
