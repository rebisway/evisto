// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the text, image, shape and script widgets

#pragma once
#include "imgui.h"
#include "model/widgets/content.h"

namespace model
{
	class ScriptWidget;
}

namespace analysis
{
	class Checker;
}

namespace ui
{
	class ContentHost;
	class ProseField;

	std::string shape_key(model::ShapeWidget::Kind kind);	// of its name in the language files

	class ContentPanel
	{
	public:
		ContentPanel(ContentHost& host, ProseField& markdown, ProseField& code, analysis::Checker& checker)
			: _host(host), _markdown(markdown), _code(code), _checker(checker) {}
		void text(model::TextWidget& t);
		void image(model::ImageWidget& img);
	private:
		void crop_popup(model::ImageWidget& img);
		int _crop_grab = 0;							// sides dragged: 1 left, 2 top, 4 right, 8 bottom; 15 the whole
		ImVec2 _crop_from;							// mouse at the previous frame, as fractions of the image
	public:
		void shape(model::ShapeWidget& s);
		void script(model::ScriptWidget& sc);

	private:
		ContentHost& _host;
		ProseField& _markdown;
		ProseField& _code;
		analysis::Checker& _checker;
	};
}
