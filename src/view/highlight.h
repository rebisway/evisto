// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Syntax colouring of code: a small lexer per family of languages (keywords, types, strings, numbers, comments, preprocessor)

#pragma once
#ifndef _HIGHLIGHT_H
#define _HIGHLIGHT_H

#include "imgui.h"
#include <string>
#include <vector>

namespace view
{
	namespace highlight
	{
		enum class Kind { Plain, Keyword, Type, String, Number, Comment, Preprocessor, Function };

		struct Span
		{
			int start = 0, end = 0;					// bytes, end exclusive
			Kind kind = Kind::Plain;
		};

		// Coloured pieces of a text, sorted, without overlap; the bytes between them are plain.
		// language: c, cpp, csharp, java, javascript, json, python, rust, shell, sql; another one gives no span.
		std::vector<Span> spans(const std::string& code, const std::string& language);
		// Colour of a kind of token, for a dark background or a light one
		ImU32 color(Kind kind, bool light = false);
		// Tabs replaced by spaces up to the next multiple of `width` columns
		std::string expand_tabs(const std::string& code, int width = 4);
	}
}

#endif
