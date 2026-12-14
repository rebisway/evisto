// Rondo - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/renderer.h"
#include "imgui_md.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

namespace view
{
	static constexpr float max_glyph_px = 512.0f;		// larger text is rasterized at this size and its vertices scaled
	static constexpr float min_glyph_px = 3.0f;			// smaller text is unreadable: grey bars stand for its lines
	static constexpr float line_spacing = 1.2f;			// line height relative to the font size
	static constexpr int perspective_grid = 12;			// cells per side of a distorted image (bilinear mapping)
	static constexpr float pi = 3.14159265358979f;

	static ImU32 to_imgui(uint32_t rgba)
	{
		return IM_COL32(rgba >> 24 & 0xFF, rgba >> 16 & 0xFF, rgba >> 8 & 0xFF, rgba & 0xFF);
	}

	static bool outside(const ImVec2& a, const ImVec2& b, const ImVec2& vp_pos, const ImVec2& vp_size)
	{
		return b.x < vp_pos.x || b.y < vp_pos.y || a.x > vp_pos.x + vp_size.x || a.y > vp_pos.y + vp_size.y;
	}

	// Size the glyphs are rasterized at for a text shown at `px` pixels: whole pixels for small text, else steps of an eighth
	// of an octave, at most max_glyph_px. A zoom animation then reuses a few baked sizes instead of baking one per frame.
	static float raster_size(float px)
	{
		if (px < 24.0f)
			return std::max(1.0f, std::round(px));
		return std::min(max_glyph_px, std::exp2(std::round(std::log2(px) * 8.0f) / 8.0f));
	}

	// One line of text at `px` pixels, clipped to `frame` (screen). The glyphs are laid out at raster_size(px) around `pos`
	// and their vertices scaled to px.
	static void text_px(ImDrawList* dl, ImFont* font, float px, const ImVec2& pos, ImU32 col, const char* b, const char* e, const ImVec4& frame)
	{
		// the frame clips the text, with some room on the sides: glyphs overhang their advance a little, and ImGui
		// truncates the position to whole pixels
		const float side = std::max(2.0f, px * 0.15f);
		const ImVec4 clip(frame.x - side, frame.y, frame.z + side, frame.w);
		const float raster = raster_size(px);
		const float k = px / raster;
		if (std::fabs(k - 1.0f) < 1e-3f)
		{
			dl->AddText(font, px, pos, col, b, e, 0.0f, &clip);
			return;
		}
		// laid out from a whole pixel (as RenderText does), then scaled around it and moved to the exact position
		const ImVec2 o(std::floor(pos.x), std::floor(pos.y));
		const ImVec4 local(o.x + (clip.x - pos.x) / k, o.y + (clip.y - pos.y) / k, o.x + (clip.z - pos.x) / k, o.y + (clip.w - pos.y) / k);
		// RenderText rather than AddText: AddText would intersect `local` with the clip of the draw list, while the
		// unscaled frame may lie off screen
		const int start = dl->VtxBuffer.Size;
		font->RenderText(dl, raster, o, col, local, b, e, 0.0f, true);
		for (int i = start; i < dl->VtxBuffer.Size; i++)
		{
			ImVec2& v = dl->VtxBuffer[i].pos;
			v = ImVec2(pos.x + (v.x - o.x) * k, pos.y + (v.y - o.y) * k);
		}
	}

	// Segments of a circle of `r` pixels: the polygon strays less than a quarter of a pixel from the circle. A multiple of 8,
	// so the corners of the square around the disc (at 45 degrees) fall on segment ends.
	static int circle_segments(float r)
	{
		if (r < 2.0f)
			return 8;
		const float a = std::acos(1.0f - 0.25f / r);
		const int n = std::clamp((int)std::ceil(pi / a), 16, 8192);
		return (n + 7) / 8 * 8;
	}

	// Filled disc; when it covers the whole viewport, the viewport is filled instead of a huge polygon
	static void disc(ImDrawList* dl, const Camera& cam, const ImVec2& c, float r, ImU32 col)
	{
		const ImVec2 vp = cam.viewport_pos(), vs = cam.viewport_size();
		const ImVec2 corners[4] = { vp, ImVec2(vp.x + vs.x, vp.y), ImVec2(vp.x + vs.x, vp.y + vs.y), ImVec2(vp.x, vp.y + vs.y) };
		bool covers = true;
		for (const ImVec2& k : corners)
			covers &= (k.x - c.x) * (k.x - c.x) + (k.y - c.y) * (k.y - c.y) <= r * r;
		if (covers)
		{
			dl->AddRectFilled(corners[0], corners[2], col);
			return;
		}
		const int n = circle_segments(r);
		dl->PathArcTo(c, r, 0.0f, 2.0f * pi * (n - 1) / n, n - 1);
		dl->PathFillConvex(col);
	}

	// Covers with `col` the part of the square around a disc that lies outside the disc: quads between the circle and the
	// square, along the rays from the centre. Only the quads on screen are drawn.
	static void mask_outside(ImDrawList* dl, const Camera& cam, const ImVec2& c, float r, ImU32 col, ImU32 edge)
	{
		const ImVec2 vp = cam.viewport_pos(), vs = cam.viewport_size();
		const int n = circle_segments(r);
		auto circle = [&](float a) { return ImVec2(c.x + r * std::cos(a), c.y + r * std::sin(a)); };
		auto square = [&](float a) {
			const float k = r / std::max(std::fabs(std::cos(a)), std::fabs(std::sin(a)));
			return ImVec2(c.x + k * std::cos(a), c.y + k * std::sin(a));
		};
		for (int i = 0; i < n; i++)
		{
			const float a0 = pi * 0.25f + 2.0f * pi * i / n, a1 = pi * 0.25f + 2.0f * pi * (i + 1) / n;
			const ImVec2 p0 = circle(a0), p1 = circle(a1), q0 = square(a0), q1 = square(a1);
			const float x0 = std::min({ p0.x, p1.x, q0.x, q1.x }), x1 = std::max({ p0.x, p1.x, q0.x, q1.x });
			const float y0 = std::min({ p0.y, p1.y, q0.y, q1.y }), y1 = std::max({ p0.y, p1.y, q0.y, q1.y });
			if (x1 < vp.x || y1 < vp.y || x0 > vp.x + vs.x || y0 > vp.y + vs.y)
				continue;
			dl->AddQuadFilled(p0, p1, q1, q0, col);
		}
		// the quads have no anti-aliasing: a thin line in the colour of the slide smooths the edge again
		dl->AddCircle(c, r - 0.5f, edge, n, 1.0f);
	}

	// True when something of the slide may be drawn outside its disc
	static bool overflows(const model::Slide& slide, float diameter)
	{
		const float r = diameter * 0.5f;
		for (const auto& w : slide.widgets)
		{
			if (w->type() == model::WidgetType::Image)
			{
				const auto& img = static_cast<const model::ImageWidget&>(*w);
				if (img.rotation != 0.0f)
					return true;
				for (const model::Point& k : img.corners)
					if (k.x != 0.0f || k.y != 0.0f)
						return true;
			}
			const model::Rect& f = w->frame;
			for (const ImVec2 k : { ImVec2(f.x, f.y), ImVec2(f.x + f.w, f.y), ImVec2(f.x + f.w, f.y + f.h), ImVec2(f.x, f.y + f.h) })
				if ((k.x - r) * (k.x - r) + (k.y - r) * (k.y - r) > r * r)
					return true;
		}
		return false;
	}

	Renderer::~Renderer()
	{
		for (auto& m : _markdown)
			ImGuiMd::DestroyDocument(m.second.doc);
	}

	void Renderer::draw(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p, Textures& textures, uint32_t background)
	{
		draw_title(dl, cam, wheel, p);
		for (int i = 0; i < (int)wheel.centers.size(); i++)
			draw_slide(dl, cam, wheel, p, i, textures, to_imgui(background));
		draw_ring(dl, cam, wheel, p);
		// the widgets not drawn for a while (off screen, deleted) give back their parsed text
		static constexpr int keep_ticks = 600;
		if (++_tick % 60 == 0)
		{
			for (auto it = _markdown.begin(); it != _markdown.end(); )
				if (_tick - it->second.tick > keep_ticks)
				{
					ImGuiMd::DestroyDocument(it->second.doc);
					it = _markdown.erase(it);
				}
				else
					++it;
			for (auto it = _code.begin(); it != _code.end(); )
				it = _tick - it->second.tick > keep_ticks ? _code.erase(it) : std::next(it);
		}
	}

	// Title at the centre, on one line, as large as the free space inside the ring of slides allows
	// defaults of the model (dark) and their light counterparts
	static constexpr uint32_t default_slide = 0x2A2E38FF, light_slide = 0xF6F7FAFF;
	static constexpr uint32_t default_title = 0xEBEBF0FF, light_title = 0x23262EFF;
	static constexpr uint32_t default_text = 0xFFFFFFFF, light_text = 0x23262EFF;
	static constexpr uint32_t default_ring = 0x454B5AFF, light_ring = 0xB4BAC6FF;

	ImU32 Renderer::themed(uint32_t rgba, uint32_t dark_default, uint32_t light_default) const
	{
		if (!_light)
			return to_imgui(rgba);
		// a grey on the same side as the dark default (dark slide, light text) is swapped; a colour (yellow highlight...) stays
		const int r = rgba >> 24 & 0xFF, g = rgba >> 16 & 0xFF, b = rgba >> 8 & 0xFF;
		const int spread = std::max({ r, g, b }) - std::min({ r, g, b });
		const float luma = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
		const int dr = dark_default >> 24 & 0xFF, dg = dark_default >> 16 & 0xFF, db = dark_default >> 8 & 0xFF;
		const bool dark_side = (0.299f * dr + 0.587f * dg + 0.114f * db) / 255.0f < 0.5f;
		const bool swap = spread < 48 && (dark_side ? luma < 0.35f : luma > 0.7f);
		return to_imgui(swap ? (light_default & ~0xFFu) | (rgba & 0xFFu) : rgba);
	}

	void Renderer::draw_title(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p)
	{
		if (p.title.empty() || !_fonts.text)
			return;
		const float room = std::max(wheel.radius - wheel.diameter * 0.5f, wheel.diameter * 0.25f) * 2.0f * 0.85f;
		const float unit_width = _fonts.text->CalcTextSizeA(100.0f, FLT_MAX, 0.0f, p.title.c_str()).x / 100.0f;
		const float size = std::min(wheel.diameter * 0.25f, room / std::max(unit_width, 1e-3f));
		draw_lines(dl, cam, _fonts.text, size, ImVec2(-room * 0.5f, -size * 0.65f), ImVec2(room * 0.5f, size * 0.75f),
			themed(p.title_color, default_title, light_title), p.title.c_str(), false, 1);
	}

	void Renderer::draw_ring(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p)
	{
		const int n = (int)wheel.centers.size();
		const float width = p.ring * cam.scale();
		if (width < 0.5f || n < 2)
			return;
		// the wheel is centred on the world origin; nothing to draw when the viewport is wholly outside the ring or inside its hole
		const ImVec2 c = cam.to_screen(ImVec2(0.0f, 0.0f));
		const float r = wheel.radius * cam.scale();
		const ImVec2 lo = cam.viewport_pos(), hi(lo.x + cam.viewport_size().x, lo.y + cam.viewport_size().y);
		const float nx = std::clamp(c.x, lo.x, hi.x) - c.x, ny = std::clamp(c.y, lo.y, hi.y) - c.y;
		const float fx = std::max(std::abs(lo.x - c.x), std::abs(hi.x - c.x)), fy = std::max(std::abs(lo.y - c.y), std::abs(hi.y - c.y));
		if (std::sqrt(nx * nx + ny * ny) > r + width || std::sqrt(fx * fx + fy * fy) < r - width)
			return;
		// arcs from the edge of a slide to the edge of the next one: drawn over the corners which mask the widgets, never over a slide.
		// The circle meets the disc of a slide (centred on it) at half the angle 2 asin(d / 4R) on each side of its centre.
		const float step = 2.0f * pi / n;
		const float half = 2.0f * std::asin(std::min(1.0f, wheel.diameter / (4.0f * wheel.radius)));
		if (step <= 2.0f * half)
			return;												// the slides touch: no gap to link
		const ImU32 col = themed(p.ring_color, default_ring, light_ring);
		const int segments = std::max(4, circle_segments(r) / n);
		for (int i = 0; i < n; i++)
		{
			// slide i is at angle i * step clockwise from the top: screen angle i * step - pi/2 (y goes down)
			const float a0 = i * step - pi * 0.5f + half, a1 = (i + 1) * step - pi * 0.5f - half;
			dl->PathArcTo(c, r, a0, a1, segments);
			dl->PathStroke(col, ImDrawFlags_None, width);
		}
	}

	void Renderer::draw_slide(ImDrawList* dl, const Camera& cam, const Wheel& wheel, const model::Presentation& p, int index, Textures& textures,
		ImU32 background)
	{
		const ImVec2 a = cam.to_screen(wheel.slide_min(index)), b = cam.to_screen(wheel.slide_max(index));
		if (outside(a, b, cam.viewport_pos(), cam.viewport_size()))
			return;
		const ImVec2 center = cam.to_screen(wheel.centers[index]);
		const float r = wheel.diameter * 0.5f * cam.scale();
		const ImU32 color = themed(p.slide_color, default_slide, light_slide);
		disc(dl, cam, center, r, color);

		// nothing of the slide goes beyond its square; mask_outside covers the rest outside the disc
		dl->PushClipRect(a, b, true);
		const model::Slide& slide = p.slides[index];
		const int count = (int)slide.widgets.size();
		const int focus = index == _focus_slide && _focus_widget < count ? _focus_widget : -1;
		for (int k = 0; k < count; k++)
		{
			// in the order of the slide, the focused widget last: it comes in front of the ones it overlaps
			const int n = focus < 0 ? k : k < focus ? k : k + 1 < count ? k + 1 : focus;
			const auto& w = slide.widgets[n];
			const ImVec2 lo = wheel.widget_min(index, w->frame), hi = wheel.widget_max(index, w->frame);
			if (outside(cam.to_screen(lo), cam.to_screen(hi), cam.viewport_pos(), cam.viewport_size()) && w->type() != model::WidgetType::Image)
				continue;										// an image may be rotated or distorted beyond its frame
			switch (w->type())
			{
			case model::WidgetType::Text:
			{
				draw_markdown(dl, cam, static_cast<const model::TextWidget&>(*w), lo, hi, p, textures);
				break;
			}
			case model::WidgetType::Image:
				draw_image(dl, cam, lo, hi, static_cast<const model::ImageWidget&>(*w), p, textures);
				break;
			case model::WidgetType::Code:
			{
				draw_code(dl, cam, static_cast<const model::CodeWidget&>(*w), lo, hi);
				break;
			}
			}
		}
		dl->PopClipRect();
		if (overflows(slide, wheel.diameter))
			mask_outside(dl, cam, center, r, background, color);
		// circle around the slide, inside its disc (thinner than half a pixel: not drawn)
		const float border = p.slide_border * cam.scale();
		if (border >= 0.5f)
			dl->AddCircle(center, r - border * 0.5f, to_imgui(p.slide_border_color), circle_segments(r), border);

		// number of the slide, discreet, at the bottom of the disc
		char number[16];
		snprintf(number, sizeof(number), "%d", index + 1);
		const ImVec2 sc = wheel.centers[index];
		const float ns = wheel.diameter * 0.035f, y = sc.y + wheel.diameter * 0.5f - ns * 2.2f;
		draw_lines(dl, cam, _fonts.text, ns, ImVec2(sc.x - ns * 3.0f, y), ImVec2(sc.x + ns * 3.0f, y + ns * 1.4f),
			IM_COL32(150, 155, 170, 160), number, false, 1);
	}

	void Renderer::draw_lines(ImDrawList* dl, const Camera& cam, ImFont* font, float size, const ImVec2& lo, const ImVec2& hi,
		ImU32 col, const char* text, bool wrap, int align)
	{
		if (!font || !*text || size <= 0.0f)
			return;
		const float px = size * cam.scale();
		const float width = hi.x - lo.x;
		const ImVec2 slo = cam.to_screen(lo), shi = cam.to_screen(hi);
		const ImVec4 clip(slo.x, slo.y, shi.x, shi.y);
		const float vp_top = cam.viewport_pos().y, vp_bottom = vp_top + cam.viewport_size().y;
		// greyed bars for unreadable text keep the shape of the paragraphs
		const ImU32 bar = (col & ~IM_COL32_A_MASK) | ((ImU32)((col >> IM_COL32_A_SHIFT & 0xFF) * 0.3f) << IM_COL32_A_SHIFT);

		float y = lo.y;
		const char* s = text;
		const char* end = text + std::strlen(text);
		while (s <= end && y < hi.y)
		{
			const char* para_end = std::find(s, end, '\n');
			// one paragraph, broken into lines; an empty paragraph is an empty line
			const char* ls = s;
			do
			{
				const char* le = para_end;
				if (wrap && width > 0.0f)
				{
					le = font->CalcWordWrapPosition(size, ls, para_end, width);
					if (le == ls && ls < para_end)
						le = ls + 1;							// a word wider than the frame: at least one character per line
				}
				const float line_top_px = cam.to_screen(ImVec2(0.0f, y)).y;
				if (line_top_px > vp_bottom)
					return;
				if (line_top_px + size * line_spacing * cam.scale() >= vp_top && le > ls)
				{
					const float w = font->CalcTextSizeA(size, FLT_MAX, 0.0f, ls, le).x;
					const float x = align == 1 ? lo.x + (width - w) * 0.5f : align == 2 ? hi.x - w : lo.x;
					const ImVec2 pos = cam.to_screen(ImVec2(x, y));
					if (px < min_glyph_px)
						dl->AddRectFilled(ImVec2(std::max(pos.x, clip.x), pos.y + px * 0.35f),
							ImVec2(std::min(pos.x + w * cam.scale(), clip.z), pos.y + px * 0.75f), bar);
					else
						text_px(dl, font, px, pos, col, ls, le, clip);
				}
				y += size * line_spacing;
				// the spaces at a wrap do not start the next line
				ls = le;
				while (ls < para_end && (*ls == ' ' || *ls == '\t'))
					ls++;
			} while (ls < para_end && y < hi.y);
			s = para_end + 1;
		}
	}

	// Images of the markdown: files of the presentation; their size in pixels is their size in world units
	struct MarkdownImages
	{
		const model::Presentation* presentation;
		Textures* textures;
	};

	static ImTextureID markdown_image(const char* url, ImVec2* size, void* user)
	{
		const MarkdownImages& m = *(const MarkdownImages*)user;
		if (m.presentation->folder().empty() || std::strstr(url, "://"))
			return 0;
		const Texture& tex = m.textures->get(m.presentation->path_of(url));
		if (!tex.valid())
			return 0;
		*size = ImVec2((float)tex.width, (float)tex.height);
		return (ImTextureID)(intptr_t)tex.id;
	}

	void Renderer::draw_markdown(ImDrawList* dl, const Camera& cam, const model::TextWidget& t, const ImVec2& lo, const ImVec2& hi,
		const model::Presentation& p, Textures& textures)
	{
		if (t.markdown.empty() || t.size <= 0.0f)
			return;
		Markdown& m = _markdown[&t];
		if (!m.doc || m.text != t.markdown)
		{
			if (!m.doc)
				m.doc = ImGuiMd::CreateDocument();
			m.text = t.markdown;
			ImGuiMd::SetText(m.doc, m.text.data(), m.text.data() + m.text.size());
		}
		m.tick = _tick;

		ImGuiMdConfig config;
		ImFont* regular = _fonts.cache ? _fonts.cache->get(t.font, p, _fonts.text) : _fonts.text;
		config.Fonts.Regular = regular;
		if (_fonts.cache)
		{
			config.Fonts.Bold = _fonts.cache->variant(t.font, FontCache::Style::Bold, p);
			config.Fonts.Italic = _fonts.cache->variant(t.font, FontCache::Style::Italic, p);
			config.Fonts.BoldItalic = _fonts.cache->variant(t.font, FontCache::Style::BoldItalic, p);
		}
		config.Fonts.Code = _fonts.mono;
		const ImU32 text_color = themed(t.color, default_text, light_text);
		config.Colors.Text = text_color;
		config.Colors.Link = _light ? IM_COL32(30, 95, 210, 255) : IM_COL32(110, 170, 255, 255);
		config.Colors.CodeBg = IM_COL32(128, 128, 140, 60);
		config.IndentSpacing = t.size * 1.4f;
		config.ParagraphSpacing = 0.5f;
		config.LineSpacing = line_spacing;
		config.Align = (int)t.align;
		config.ShowTooltips = false;
		MarkdownImages images{ &p, &textures };
		config.ImageCallback = markdown_image;
		config.UserData = &images;

		ImGuiMdCanvas canvas;
		canvas.DrawList = dl;
		canvas.Origin = cam.to_screen(lo);
		canvas.Width = hi.x - lo.x;
		canvas.FontSize = t.size;
		canvas.Zoom = cam.scale();
		canvas.TextColor = text_color;
		// the frame clips the text, with some room on the sides for the glyphs which overhang their advance
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float side = std::max(2.0f, t.size * cam.scale() * 0.15f);
		dl->PushClipRect(ImVec2(a.x - side, a.y), ImVec2(b.x + side, b.y), true);
		ImGuiMd::RenderCanvas(m.doc, config, canvas);
		dl->PopClipRect();
	}

	void Renderer::draw_code(ImDrawList* dl, const Camera& cam, const model::CodeWidget& c, const ImVec2& lo, const ImVec2& hi)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		dl->AddRectFilled(a, b, _light ? IM_COL32(232, 234, 240, 255) : IM_COL32(20, 22, 28, 255), c.size * 0.3f * cam.scale());
		if (c.code.empty() || c.size <= 0.0f || !_fonts.mono)
			return;
		Code& k = _code[&c];
		if (k.code != c.code || k.language != c.language || k.tick == 0)
		{
			k.code = c.code;
			k.language = c.language;
			k.expanded = highlight::expand_tabs(c.code);
			k.spans = highlight::spans(k.expanded, c.language);
		}
		k.tick = _tick;

		ImFont* font = _fonts.mono;
		const float pad = c.size * 0.5f;
		const ImVec2 slo = cam.to_screen(ImVec2(lo.x + pad, lo.y + pad)), shi = cam.to_screen(ImVec2(hi.x - pad, hi.y - pad));
		const ImVec4 clip(slo.x, slo.y, shi.x, shi.y);
		const float px = c.size * cam.scale();
		const float row = c.size * line_spacing;
		const float vp_top = cam.viewport_pos().y, vp_bottom = vp_top + cam.viewport_size().y;
		const ImU32 plain = highlight::color(highlight::Kind::Plain, _light);
		const char* text = k.expanded.c_str();
		const int n = (int)k.expanded.size();
		size_t span = 0;
		float y = lo.y + pad;
		for (int ls = 0; ls <= n && y < hi.y - pad; y += row)
		{
			int le = ls;
			while (le < n && text[le] != '\n')
				le++;
			const float top = cam.to_screen(ImVec2(0.0f, y)).y;
			if (top > vp_bottom)
				break;
			while (span < k.spans.size() && k.spans[span].end <= ls)
				span++;
			if (top + row * cam.scale() >= vp_top && le > ls)
			{
				// pieces of the line: plain text between the coloured spans
				int pos = ls;
				size_t sp = span;
				while (pos < le)
				{
					int end = le;
					ImU32 col = plain;
					if (sp < k.spans.size() && k.spans[sp].start <= pos)
					{
						end = std::min(le, k.spans[sp].end);
						col = highlight::color(k.spans[sp].kind, _light);
						if (k.spans[sp].end <= end)
							sp++;
					}
					else if (sp < k.spans.size() && k.spans[sp].start < le)
						end = k.spans[sp].start;
					const float x = lo.x + pad + font->CalcTextSizeA(c.size, FLT_MAX, 0.0f, text + ls, text + pos).x;
					const ImVec2 at = cam.to_screen(ImVec2(x, y));
					if (at.x > clip.z)
						break;
					if (px < min_glyph_px)
					{
						const float w = font->CalcTextSizeA(c.size, FLT_MAX, 0.0f, text + pos, text + end).x * cam.scale();
						const ImU32 bar = (col & ~IM_COL32_A_MASK) | ((ImU32)((col >> IM_COL32_A_SHIFT & 0xFF) * 0.3f) << IM_COL32_A_SHIFT);
						dl->AddRectFilled(ImVec2(std::max(at.x, clip.x), at.y + px * 0.35f), ImVec2(std::min(at.x + w, clip.z), at.y + px * 0.75f), bar);
					}
					else
						text_px(dl, font, px, at, col, text + pos, text + end, clip);
					pos = end;
				}
			}
			ls = le + 1;
		}
	}

	// The cropped image is fitted into the frame (aspect kept), its corners moved by the perspective offsets, then rotated
	// around the centre of the frame
	void Renderer::draw_image(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::ImageWidget& img,
		const model::Presentation& p, Textures& textures)
	{
		const Texture& tex = img.file.empty() ? Texture() : textures.get(p.path_of(img.file));
		const ImVec2 fs(hi.x - lo.x, hi.y - lo.y);
		if (!tex.valid())
		{
			// placeholder: the frame, crossed
			const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
			const ImU32 c = IM_COL32(150, 155, 170, 120);
			dl->AddRect(a, b, c);
			dl->AddLine(a, b, c);
			dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, a.y), c);
			return;
		}

		const float aspect = (tex.width * img.crop.w) / std::max(tex.height * img.crop.h, 1e-3f);
		ImVec2 size = fs;
		if (fs.x / fs.y > aspect)
			size.x = fs.y * aspect;
		else
			size.y = fs.x / aspect;
		const ImVec2 c((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f);
		ImVec2 q[4] = { ImVec2(c.x - size.x * 0.5f, c.y - size.y * 0.5f), ImVec2(c.x + size.x * 0.5f, c.y - size.y * 0.5f),
			ImVec2(c.x + size.x * 0.5f, c.y + size.y * 0.5f), ImVec2(c.x - size.x * 0.5f, c.y + size.y * 0.5f) };
		const float cs = std::cos(img.rotation * pi / 180.0f), sn = std::sin(img.rotation * pi / 180.0f);
		bool distorted = false;
		for (int i = 0; i < 4; i++)
		{
			q[i].x += img.corners[i].x * fs.x;
			q[i].y += img.corners[i].y * fs.y;
			distorted |= img.corners[i].x != 0.0f || img.corners[i].y != 0.0f;
			const ImVec2 d(q[i].x - c.x, q[i].y - c.y);
			q[i] = cam.to_screen(ImVec2(c.x + d.x * cs - d.y * sn, c.y + d.x * sn + d.y * cs));	// y down: clockwise
		}

		const ImVec2 uv0(img.crop.x, img.crop.y), uv1(img.crop.x + img.crop.w, img.crop.y + img.crop.h);
		if (!distorted)
		{
			dl->AddImageQuad(tex.ref(), q[0], q[1], q[2], q[3], uv0, ImVec2(uv1.x, uv0.y), uv1, ImVec2(uv0.x, uv1.y));
			return;
		}
		// distorted: a grid of small quads, positions interpolated between the four corners (no seam on a diagonal)
		auto at = [&](float u, float v) {
			return ImVec2((1 - u) * (1 - v) * q[0].x + u * (1 - v) * q[1].x + u * v * q[2].x + (1 - u) * v * q[3].x,
				(1 - u) * (1 - v) * q[0].y + u * (1 - v) * q[1].y + u * v * q[2].y + (1 - u) * v * q[3].y);
		};
		auto uv = [&](float u, float v) { return ImVec2(uv0.x + (uv1.x - uv0.x) * u, uv0.y + (uv1.y - uv0.y) * v); };
		const float step = 1.0f / perspective_grid;
		for (int j = 0; j < perspective_grid; j++)
			for (int i = 0; i < perspective_grid; i++)
			{
				const float u0 = i * step, v0 = j * step, u1 = u0 + step, v1 = v0 + step;
				dl->AddImageQuad(tex.ref(), at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1), uv(u0, v0), uv(u1, v0), uv(u1, v1), uv(u0, v1));
			}
	}
}
