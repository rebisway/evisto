// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Fonts of the text widgets, loaded on first use. A name is a file of the fonts folder of the program ("DejaVuSans.ttf")
// or of the assets of the presentation ("assets/title.otf").

#pragma once
#ifndef _FONTS_H
#define _FONTS_H

#include "imgui.h"
#include "model/presentation.h"
#include <map>
#include <string>
#include <vector>

namespace view
{
	class FontCache
	{
	public:
		// Font of a name, `fallback` when the name is empty or the file cannot be read (a failure is not retried)
		ImFont* get(const std::string& name, const model::Presentation& p, ImFont* fallback);
		// Names of the fonts that can be chosen: those of the program, then those of the assets
		static std::vector<std::string> available(const model::Presentation& p);
		// Bold, italic or bold italic of a font, when a file beside it has the usual name (Name-Bold.ttf, Name-Oblique.ttf...);
		// an empty name is the default font (DejaVuSans). Null when there is none: the markdown renderer fakes the style.
		enum class Style { Bold, Italic, BoldItalic };
		ImFont* variant(const std::string& name, Style style, const model::Presentation& p);

	private:
		std::map<std::string, ImFont*> _fonts;		// absolute path -> font, null when it failed
		std::map<std::string, ImFont*> _variants;	// name + style -> font, null when there is none
	};
}

#endif
