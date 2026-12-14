// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Draws the wheel: title at the centre, slides and their widgets, through the camera. Text is laid out in world units
// (its line breaks do not depend on the zoom) and drawn at the size it has on screen.

#pragma once
#ifndef _RENDERER_H
#define _RENDERER_H

#include "imgui.h"
#include "model/presentation.h"
#include "view/camera.h"
#include "view/fonts.h"
#include "view/highlight.h"
#include "view/textures.h"
#include "view/wheel.h"
#include <string>
#include <unordered_map>

struct ImGuiMdDocument;

namespace view
{
	struct Fonts
	{
		ImFont* text = nullptr;
		ImFont* mono = nullptr;
		FontCache* cache = nullptr;					// fonts chosen by the text widgets
	};

	class Renderer
	{
	public:
		explicit Renderer(const Fonts& fonts) : _fonts(fonts) {}
		~Renderer();
		Renderer(const Renderer&) = delete;
		Renderer& operator=(const Renderer&) = delete;

		// `background` (0xRRGGBBAA) is the colour behind the wheel: it masks what widgets put outside the disc of their slide
		void draw(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p, Textures& textures, uint32_t background);
		// Light theme: dark grey slides become light, light grey texts and titles become dark; coloured ones stay
		void set_light(bool light) { _light = light; }
		// The widget which has the focus is drawn above the other widgets of its slide (-1: none)
		void set_focus(int slide, int widget) { _focus_slide = slide, _focus_widget = widget; }

	private:
		// A colour of the presentation as drawn: in the light theme a grey as light (or dark) as `dark_default` becomes `light_default`
		ImU32 themed(uint32_t rgba, uint32_t dark_default, uint32_t light_default) const;

		void draw_title(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p);
		// Circle linking the slides through their centres, drawn between them
		void draw_ring(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p);
		void draw_slide(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p, int index, Textures& textures,
			ImU32 background);
		// Lines of text in a world rectangle; `size` is the font size in world units
		void draw_lines(ImDrawList* dl, const Camera& cam, ImFont* font, float size, const ImVec2& world_min, const ImVec2& world_max,
			ImU32 col, const char* text, bool wrap, int align);
		// Markdown of a text widget (imgui-md laid out in world units), clipped to its frame
		void draw_markdown(ImDrawList* dl, const Camera& cam, const model::TextWidget& t, const ImVec2& world_min, const ImVec2& world_max,
			const model::Presentation& p, Textures& textures);
		// Code with syntax colours, one line per source line, clipped to the frame
		void draw_code(ImDrawList* dl, const Camera& cam, const model::CodeWidget& c, const ImVec2& world_min, const ImVec2& world_max);
		void draw_image(ImDrawList* dl, const Camera& cam, const ImVec2& world_min, const ImVec2& world_max, const model::ImageWidget& img,
			const model::Presentation& p, Textures& textures);

		Fonts _fonts;
		bool _light = false;
		int _focus_slide = -1, _focus_widget = -1;
		// parsed markdown of the text widgets drawn lately, by widget
		struct Markdown
		{
			std::string text;
			ImGuiMdDocument* doc = nullptr;
			int tick = 0;							// draw call that used it last
		};
		std::unordered_map<const model::Widget*, Markdown> _markdown;
		int _tick = 0;								// counts the calls of draw(): entries unused for long are dropped
		// colours of the code widgets, by widget
		struct Code
		{
			std::string code, language, expanded;	// source, language, source without tabs
			std::vector<highlight::Span> spans;		// in `expanded`
			int tick = 0;							// draw call that used it last
		};
		std::unordered_map<const model::Widget*, Code> _code;
	};
}

#endif
