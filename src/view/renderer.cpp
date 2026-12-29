// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "data/live.h"
#include "view/renderer.h"
#include "data/summary.h"
#include "view/generative.h"
#include "view/physics_view.h"
#include "common/i18n.h"
#include "view/text_trace.h"
#include "common/qrcode.h"
#include "view/data_view.h"
#include "view/path.h"
#include "view/shapes.h"
#include "view/equation.h"
#include "common/logger.h"
#include "drawing/drawing.h"
#include "imgui_md.h"
#include "imgui_internal.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/project.h"
#include "model/widgets/media.h"
#include "model/widgets/audio.h"
#include "model/widgets/drawing.h"
#include "model/widgets/form.h"
#include "model/widgets/generative.h"
#include "model/widgets/clock.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
#include "model/widgets/connection.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <ctime>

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
	void draw_text(ImDrawList* dl, ImFont* font, float px, const ImVec2& pos, ImU32 col, const char* b, const char* e, const ImVec4& frame)
	{
		// the frame clips the text, with some room on the sides: glyphs overhang their advance a little, and ImGui
		// truncates the position to whole pixels
		const float side = std::max(2.0f, px * 0.15f);
		const ImVec4 clip(frame.x - side, frame.y, frame.z + side, frame.w);
		trace_text(font, px, pos, b, e, clip);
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
			if (w->angle != 0.0f)
				return true;
			const model::Rect& f = w->frame;
			for (const ImVec2 k : { ImVec2(f.x, f.y), ImVec2(f.x + f.w, f.y), ImVec2(f.x + f.w, f.y + f.h), ImVec2(f.x, f.y + f.h) })
				if ((k.x - r) * (k.x - r) + (k.y - r) * (k.y - r) > r * r)
					return true;
		}
		return false;
	}

	// Geometry added to the draw list since `vtx0` turned by `angle` (radians, clockwise) around `c`
	static void turn_vertices(ImDrawList* dl, int vtx0, const ImVec2& c, float angle)
	{
		const float cs = std::cos(angle), sn = std::sin(angle);
		for (int i = vtx0; i < dl->VtxBuffer.Size; i++)
		{
			ImVec2& v = dl->VtxBuffer[i].pos;
			const float x = v.x - c.x, y = v.y - c.y;
			v = ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs);
		}
	}

	// What is drawn in creation mode only, seen through
	static constexpr float unseen_alpha = 0.3f;

	static void fade_vertices(ImDrawList* dl, int vtx0)
	{
		for (int i = vtx0; i < dl->VtxBuffer.Size; i++)
		{
			ImU32& c = dl->VtxBuffer[i].col;
			c = (c & ~IM_COL32_A_MASK) | (ImU32)((c >> IM_COL32_A_SHIFT) * unseen_alpha) << IM_COL32_A_SHIFT;
		}
	}

	// Slide that appears: smaller around its centre `c`, and transparent
	static void shrink_vertices(ImDrawList* dl, int vtx0, const ImVec2& c, float shown)
	{
		for (int i = vtx0; i < dl->VtxBuffer.Size; i++)
		{
			ImDrawVert& v = dl->VtxBuffer[i];
			v.pos = ImVec2(c.x + (v.pos.x - c.x) * shown, c.y + (v.pos.y - c.y) * shown);
			v.col = (v.col & ~IM_COL32_A_MASK) | (ImU32)((v.col >> IM_COL32_A_SHIFT) * shown) << IM_COL32_A_SHIFT;
		}
	}

	// Draws with `draw` and turns the result by `angle` around `c`. The clip rectangles of the draw list stay upright, so the
	// geometry is drawn unclipped (beyond the clipping its own pieces do on the CPU) and then clipped by `clip`, which
	// should hold the turned result.
	template <typename F>
	static void turned(ImDrawList* dl, const ImVec2& c, float angle, const ImVec4& clip, F&& draw)
	{
		dl->PushClipRect(ImVec2(-1e7f, -1e7f), ImVec2(1e7f, 1e7f), false);
		const int vtx0 = dl->VtxBuffer.Size, cmd0 = dl->CmdBuffer.Size - 1;
		TextTrace* trace = TextTrace::current();
		const size_t text0 = trace ? trace->texts.size() : 0;
		draw();
		turn_vertices(dl, vtx0, c, angle);
		if (trace)
			trace->turn(text0, c, angle);
		for (int i = cmd0; i < dl->CmdBuffer.Size; i++)
			dl->CmdBuffer[i].ClipRect = clip;
		dl->PopClipRect();
	}

	Renderer::~Renderer()
	{
		for (auto& m : _markdown)
			for (auto& part : m.second.parts)
				if (part.doc)
					ImGuiMd::DestroyDocument(part.doc);
	}

	// Calls `draw` with a camera that has no angle. When the real one has an angle, what is drawn covers the viewport whatever the
	// angle, and is then turned.
	template <typename F>
	static void upright(ImDrawList* dl, const Camera& cam, F&& draw)
	{
		if (std::fabs(cam.angle()) < 1e-5f)
			return draw(cam);
		const ImVec2 vp = cam.viewport_pos(), vs = cam.viewport_size();
		const ImVec4 clip(std::max(vp.x, dl->GetClipRectMin().x), std::max(vp.y, dl->GetClipRectMin().y),
			std::min(vp.x + vs.x, dl->GetClipRectMax().x), std::min(vp.y + vs.y, dl->GetClipRectMax().y));
		const Camera flat = cam.upright();
		turned(dl, ImVec2(vp.x + vs.x * 0.5f, vp.y + vs.y * 0.5f), cam.angle(), clip, [&] { draw(flat); });
	}

	namespace
	{
		// Adds the time of its scope to `times`, when there is one
		struct Timed
		{
			std::map<const void*, double>* times;
			const void* key;
			std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
			Timed(std::map<const void*, double>* times, const void* key) : times(times), key(key) {}
			~Timed()
			{
				if (!times)
					return;
				const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
				const auto [it, first] = times->emplace(key, ms);
				if (!first)
					it->second = it->second * 0.95 + ms * 0.05;
			}
		};
	}

	void Renderer::draw(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, Textures& textures, uint32_t background,
		bool highlight)
	{
		_highlighting = highlight;
		draw_scene(dl, cam, layout, p, textures, background);
		if (highlight)
			draw_highlight(dl, cam, layout, p, textures);
		// the widgets not drawn for a while (off screen, deleted) give back their parsed text
		static constexpr int keep_ticks = 600;
		if (++_tick % 60 == 0)
		{
			for (auto it = _markdown.begin(); it != _markdown.end(); )
				if (_tick - it->second.tick > keep_ticks)
				{
					for (auto& part : it->second.parts)
						if (part.doc)
							ImGuiMd::DestroyDocument(part.doc);
					it = _markdown.erase(it);
				}
				else
					++it;
			for (auto it = _code.begin(); it != _code.end(); )
				it = _tick - it->second.tick > keep_ticks ? _code.erase(it) : std::next(it);
		}
	}

	void Renderer::draw_scene(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, Textures& textures, uint32_t background)
	{
		if (!bare)
		upright(dl, cam, [&](const Camera& flat) {
			draw_title(dl, flat, layout, p);
			if (!layout.links_over_slides)
				draw_links(dl, flat, layout, p), draw_joins(dl, flat, layout, p);
		});
		for (int i = 0; i < (int)layout.centers.size(); i++)
		{
			_background = to_imgui(background);
			if (p.slides[i].hidden)
				continue;
			const int vtx0 = dl->VtxBuffer.Size;
			upright(dl, layout.seen_from(i, cam), [&](const Camera& flat) { draw_slide(dl, flat, layout, p, i, textures, _background); });
			if (!p.slides[i].visible && !bare)
				fade_vertices(dl, vtx0);
			if (i < (int)layout.shown.size() && layout.shown[i] < 1.0f)
				shrink_vertices(dl, vtx0, cam.to_screen(layout.centers[i]), layout.shown[i]);
		}
		if (layout.links_over_slides && !bare)
			upright(dl, cam, [&](const Camera& flat) { draw_links(dl, flat, layout, p), draw_joins(dl, flat, layout, p); });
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

	// Title of the presentation, made smaller when it is too wide
	void Renderer::draw_title(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p)
	{
		if (p.title.empty() || !_fonts.text)
			return;
		const float room = layout.title_room * p.title_scale;
		const ImVec2 c = layout.title_center;
		const float unit_width = _fonts.text->CalcTextSizeA(100.0f, FLT_MAX, 0.0f, i18n::local(p.title)).x / 100.0f;
		const float size = std::min(layout.title_size * p.title_scale, room / std::max(unit_width, 1e-3f));
		draw_lines(dl, cam, _fonts.text, size, ImVec2(c.x - room * 0.5f, c.y - size * 0.65f), ImVec2(c.x + room * 0.5f, c.y + size * 0.75f),
			themed(p.title_color, default_title, light_title), i18n::local(p.title), false, 1);
	}

	void Renderer::draw_links(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p)
	{
		const float width = p.ring * cam.scale();
		if (width < 0.5f || layout.links.empty())
			return;
		ImU32 col = themed(p.ring_color, default_ring, light_ring);
		col = (col & ~IM_COL32_A_MASK) | (ImU32)((col >> IM_COL32_A_SHIFT) * layout.links_shown) << IM_COL32_A_SHIFT;
		const ImVec2 lo = cam.viewport_pos(), hi(lo.x + cam.viewport_size().x, lo.y + cam.viewport_size().y);
		for (const LinkPiece& piece : layout.links)
		{
			if (!piece.arc)
			{
				const ImVec2 a = cam.to_screen(piece.a), b = cam.to_screen(piece.b);
				if (std::max(a.x, b.x) + width < lo.x || std::min(a.x, b.x) - width > hi.x || std::max(a.y, b.y) + width < lo.y || std::min(a.y, b.y) - width > hi.y)
					continue;
				dl->AddLine(a, b, col, width);
				continue;
			}
			// nothing to draw when the viewport is wholly outside the circle of the arc or inside its hole
			const ImVec2 c = cam.to_screen(piece.c);
			const float r = piece.r * cam.scale();
			const float nx = std::clamp(c.x, lo.x, hi.x) - c.x, ny = std::clamp(c.y, lo.y, hi.y) - c.y;
			const float fx = std::max(std::abs(lo.x - c.x), std::abs(hi.x - c.x)), fy = std::max(std::abs(lo.y - c.y), std::abs(hi.y - c.y));
			if (std::sqrt(nx * nx + ny * ny) > r + width || std::sqrt(fx * fx + fy * fy) < r - width)
				continue;
			const int segments = std::max(4, (int)(circle_segments(r) * std::fabs(piece.a1 - piece.a0) / (2.0f * pi)));
			dl->PathArcTo(c, r, piece.a0, piece.a1, segments);
			dl->PathStroke(col, ImDrawFlags_None, width);
		}
	}

	// The links chosen by the user. Over discs they are cut where they pass another slide, elsewhere the slides cover them
	void Renderer::draw_joins(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p)
	{
		using Head = model::ShapeWidget::Head;
		const ImVec2 lo = cam.viewport_pos(), hi(lo.x + cam.viewport_size().x, lo.y + cam.viewport_size().y);
		const int count = (int)p.slides.size();
		for (const Join& join : layout.joins)
		{
			if (join.from >= count || join.to >= count || join.index >= (int)p.slides[join.from].links.size())
				continue;
			const model::Slide& from = p.slides[join.from];
			const model::Slide& to = p.slides[join.to];
			const model::SlideLink& link = from.links[join.index];
			const float width = link.width * cam.scale();
			if (width < 0.3f || from.hidden || to.hidden)
				continue;
			float alpha = layout.links_shown;
			if (std::max(join.from, join.to) < (int)layout.shown.size())
				alpha *= std::min(layout.shown[join.from], layout.shown[join.to]);
			if (alpha <= 0.0f)
				continue;
			ImU32 color = to_imgui(link.color);
			color = (color & ~IM_COL32_A_MASK) | (ImU32)((color >> IM_COL32_A_SHIFT) * alpha) << IM_COL32_A_SHIFT;
			model::ShapeWidget pen;
			pen.set_kind(model::ShapeWidget::Kind::Line);
			pen.dash = link.dash;
			std::vector<std::vector<ImVec2>> lines = layout.join_path(join, layout.links_over_slides);
			const int vtx0 = dl->VtxBuffer.Size;
			for (size_t i = 0; i < lines.size(); i++)
			{
				ImVec2 a(FLT_MAX, FLT_MAX), b(-FLT_MAX, -FLT_MAX);
				for (ImVec2& q : lines[i])
				{
					q = cam.to_screen(q);
					a = ImVec2(std::min(a.x, q.x), std::min(a.y, q.y)), b = ImVec2(std::max(b.x, q.x), std::max(b.y, q.y));
				}
				const float reach = width * 4.0f + 8.0f;		// of a head
				if (b.x + reach < lo.x || a.x - reach > hi.x || b.y + reach < lo.y || a.y - reach > hi.y)
					continue;
				pen.heads[0] = i == 0 ? link.heads[0] : Head::None;
				pen.heads[1] = i + 1 == lines.size() ? link.heads[1] : Head::None;
				stroke_with_heads(dl, std::move(lines[i]), pen, color, std::max(width, 1.0f));
			}
			if (!from.visible || !to.visible)
				fade_vertices(dl, vtx0);
		}
	}

	void Renderer::draw_slide(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, int index, Textures& textures,
		ImU32 background)
	{
		const Timed timed(timings, &p.slides[index]);
		const ImVec2 a = cam.to_screen(layout.slide_min(index)), b = cam.to_screen(layout.slide_max(index));
		if (outside(a, b, cam.viewport_pos(), cam.viewport_size()))
			return;
		const ImVec2 center = cam.to_screen(layout.centers[index]);
		const float r = layout.diameter * 0.5f * cam.scale();
		const ImU32 color = themed(p.slide_color, default_slide, light_slide);
		const model::SlideShape shape = bare ? model::SlideShape::None : layout.shape_of(index);
		const ImVec2 vp = cam.viewport_pos(), vs = cam.viewport_size();
		if (shape == model::SlideShape::Disc)
			disc(dl, cam, center, r, color);
		else if (shape == model::SlideShape::Square)
			// clamped to the viewport: at a strong zoom the square is far larger than the screen
			dl->AddRectFilled(ImVec2(std::max(a.x, vp.x - 1.0f), std::max(a.y, vp.y - 1.0f)),
				ImVec2(std::min(b.x, vp.x + vs.x + 1.0f), std::min(b.y, vp.y + vs.y + 1.0f)), color);

		// nothing of the slide goes beyond its square; for a disc, mask_outside covers the rest outside it
		// an application tab has no square: its anchored widgets may stand beyond the slide
		dl->PushClipRect(bare ? vp : a, bare ? ImVec2(vp.x + vs.x, vp.y + vs.y) : b, true);
		const model::Slide& slide = p.slides[index];
		// Execution wires use the same edge coordinates as the mouse connectors.
		using Algo = model::AlgorithmWidget;
		auto port = [&](const Algo& node, bool output, int slot) {
			ImVec2 corners[4]; layout.widget_corners(index, node, corners);
			float x, y;
			int side_x, side_y;
			node.flow_port(output, slot, x, y, side_x, side_y);
			const ImVec2 top(corners[0].x+(corners[1].x-corners[0].x)*x,corners[0].y+(corners[1].y-corners[0].y)*x);
			const ImVec2 bottom(corners[3].x+(corners[2].x-corners[3].x)*x,corners[3].y+(corners[2].y-corners[3].y)*x);
			return cam.to_screen(ImVec2(top.x+(bottom.x-top.x)*y,top.y+(bottom.y-top.y)*y));
		};
		for (const auto& source : slide.widgets)
		{
			if (source->type() != model::WidgetType::Algorithm || source->hidden || source->unbuilt) continue;
			const auto& node = static_cast<const Algo&>(*source);
			for (int slot = 0; slot < node.flow_outputs(); ++slot)
			{
				if (node.flow_target(slot).empty()) continue;
				for (const auto& target : slide.widgets)
				{
					if (target.get() == source.get() || target->type() != model::WidgetType::Algorithm || target->hidden || target->unbuilt) continue;
					const auto& next = static_cast<const Algo&>(*target);
					if (node.program != next.program || !node.flow_has(slot, next.name) || !next.flow_input() || !node.accepts_flow(slot,next.kind)) continue;
					const ImVec2 start = port(node,true,slot), tip = port(next,false,0);
					const float scale = cam.scale(), arrow = std::max(4.0f,10.0f*scale), thickness = std::max(1.5f,3.0f*scale);
					const float out_side = node.mirror_ports ? -1.0f : 1.0f, in_side = next.mirror_ports ? 1.0f : -1.0f;
					const ImU32 ink = slot == 1 ? IM_COL32(239,177,82,255) : node.kind == Algo::Kind::LoopEnd ? IM_COL32(179,132,247,255) : IM_COL32(92,192,235,255);
					const float margin = std::max(10.0f,20.0f*scale);
					if (next.grafcet() || node.grafcet())
					{
						const ImU32 black = IM_COL32(150,165,190,255);
						std::vector<ImVec2> line = { start };
						if (next.kind == Algo::Kind::GrafcetAction)
						{
							// from the side of the step to the side of the action which faces it
							const bool before = tip.x < start.x;
							const ImVec2 from(start.x+(before?-0.5f:0.5f)*node.frame.w*scale, start.y-node.frame.h*scale*0.5f);
							const ImVec2 to(before ? tip.x+next.frame.w*scale : tip.x, tip.y);
							const float half = (from.x+to.x)*0.5f;
							const ImVec2 points[] = { from, {half,from.y}, {half,to.y}, to };
							dl->AddPolyline(points,4,black,ImDrawFlags_None,thickness);
							continue;
						}
						else
						{
							// the branches of an AND join on a double bar, close to their transition
							const bool opens = node.kind == Algo::Kind::GrafcetTransition && node.flow_target(0).find(',') != std::string::npos;
							int joined = 0;
							for (const auto& other : slide.widgets)
								if (next.kind == Algo::Kind::GrafcetTransition && other->type() == model::WidgetType::Algorithm)
								{
									const auto& step = static_cast<const Algo&>(*other);
									joined += step.kind == Algo::Kind::GrafcetStep && step.program == next.program && step.flow_has(0, next.name);
								}
							const bool down = tip.y > start.y + margin;
							const float rail = opens ? start.y+margin : joined > 1 ? tip.y-margin : (start.y+tip.y)*0.5f;
							if (down)
								line.insert(line.end(), { {start.x,rail}, {tip.x,rail} });
							else
							{
								// back up: around the boxes, by the left
								const float left = std::min(start.x - node.frame.w*scale*0.5f, tip.x - next.frame.w*scale*0.5f) - margin;
								line.insert(line.end(), { {start.x,start.y+margin}, {left,start.y+margin}, {left,tip.y-margin}, {tip.x,tip.y-margin} });
							}
							if (down && (opens || joined > 1))
								for (const float y : { rail - thickness*1.5f, rail + thickness*1.5f })
									dl->AddLine(ImVec2(std::min(start.x,tip.x)-margin,y), ImVec2(std::max(start.x,tip.x)+margin,y), black, thickness);
							if (!down)
								dl->AddTriangleFilled(tip,ImVec2(tip.x-arrow*0.5f,tip.y-arrow),ImVec2(tip.x+arrow*0.5f,tip.y-arrow),black);
						}
						line.push_back(tip);
						dl->AddPolyline(line.data(),(int)line.size(),black,ImDrawFlags_None,thickness);
						continue;
					}
					if (next.flowchart)
					{
						// arrows of a flowchart: down into the top of the next box, around it to go back up
						float x, y;
						int side_x, side_y;
						node.flow_port(true, slot, x, y, side_x, side_y);
						std::vector<ImVec2> line = { start };
						const float left = std::min(start.x - node.frame.w*scale*0.5f, tip.x - next.frame.w*scale*0.5f) - margin;
						if (side_y > 0 && tip.y > start.y + margin)
							line.insert(line.end(), { {start.x,tip.y-margin}, {tip.x,tip.y-margin} });
						else if (side_y > 0)
							line.insert(line.end(), { {start.x,start.y+margin}, {left,start.y+margin}, {left,tip.y-margin}, {tip.x,tip.y-margin} });
						else if (tip.y > start.y + margin && (tip.x-start.x)*side_x > margin)
							line.push_back({tip.x,start.y});
						else
							line.insert(line.end(), { {start.x+side_x*margin,start.y}, {start.x+side_x*margin,tip.y-margin}, {tip.x,tip.y-margin} });
						line.push_back(tip);
						const ImU32 black = IM_COL32(150,165,190,255);
						dl->AddPolyline(line.data(),(int)line.size(),black,ImDrawFlags_None,thickness);
						dl->AddTriangleFilled(tip,ImVec2(tip.x-arrow*0.5f,tip.y-arrow),ImVec2(tip.x+arrow*0.5f,tip.y-arrow),black);
						continue;
					}
					const bool facing = (tip.x-start.x)*out_side > 0 && (start.x-tip.x)*in_side > 0;
					if (facing)
					{
						const float pull = std::max(margin,std::fabs(tip.x-start.x)*0.5f);
						dl->AddBezierCubic(start,ImVec2(start.x+out_side*pull,start.y),ImVec2(tip.x+in_side*pull,tip.y),tip,ink,thickness);
					}
					else
					{
						const float rail = node.kind == Algo::Kind::LoopEnd ? tip.y-next.frame.h*scale*0.5f-margin : (start.y+tip.y)*0.5f;
						const ImVec2 points[] = {start, {start.x+out_side*margin,start.y}, {start.x+out_side*margin,rail}, {tip.x+in_side*margin,rail}, {tip.x+in_side*margin,tip.y}, tip};
						dl->AddPolyline(points,6,ink,ImDrawFlags_None,thickness);
					}
					dl->AddTriangleFilled(tip,ImVec2(tip.x+in_side*arrow,tip.y-arrow*0.5f),ImVec2(tip.x+in_side*arrow,tip.y+arrow*0.5f),ink);
				}
			}
		}
		const int count = (int)slide.widgets.size();
		const int focus = index == _focus_slide && _focus_widget < count ? _focus_widget : -1;
		for (int k = 0; k < count; k++)
		{
			// in the order of the slide, the focused widget last: it comes in front of the ones it overlaps
			const int n = focus < 0 ? k : k < focus ? k : k + 1 < count ? k + 1 : focus;
			if (_highlighting && index == _hl_slide && n == _hl_widget && _hl_amount > 0.0f)
				continue;										// drawn above the veil by draw_highlight
			const int vtx0 = dl->VtxBuffer.Size;
			draw_placed(dl, cam, layout, p, index, n, textures);
			if (!slide.widgets[n]->visible)
				fade_vertices(dl, vtx0);
		}
		dl->PopClipRect();
		if (shape == model::SlideShape::None)
			return;												// only the widgets
		// the mask has the colour of the background: over a background image it would show, so overflows stay seen
		// and it would hide the slides that pass behind its corners during the opening, or the slide that holds a nested one
		if (shape == model::SlideShape::Disc && !layout.crossing && layout.kind != model::LayoutKind::Nested && p.background_image.empty() && overflows(slide, layout.diameter))
			mask_outside(dl, cam, center, r, background, color);
		// edge of the slide, inside it (thinner than half a pixel: not drawn)
		const float border = p.slide_border * cam.scale();
		if (border >= 0.5f && shape == model::SlideShape::Disc)
			dl->AddCircle(center, r - border * 0.5f, to_imgui(p.slide_border_color), circle_segments(r), border);
		else if (border >= 0.5f)
			dl->AddRect(ImVec2(a.x + border * 0.5f, a.y + border * 0.5f), ImVec2(b.x - border * 0.5f, b.y - border * 0.5f),
				to_imgui(p.slide_border_color), 0.0f, 0, border);

		// number of the slide, discreet, at the bottom of the disc
		if (!p.slide_numbers)
			return;
		char number[16];
		snprintf(number, sizeof(number), "%d", index + 1);
		const ImVec2 sc = layout.centers[index];
		const float ns = layout.diameter * 0.035f, y = sc.y + layout.size(index).y * 0.5f - ns * 2.2f;
		draw_lines(dl, cam, _fonts.text, ns, ImVec2(sc.x - ns * 3.0f, y), ImVec2(sc.x + ns * 3.0f, y + ns * 1.4f),
			IM_COL32(150, 155, 170, 160), number, false, 1);
	}

	Renderer::Place Renderer::place_of(const model::Widget& w) const
	{
		Place place{ w.frame, w.angle };
		if (widget_place)
			widget_place(w, place.frame, place.angle);
		return place;
	}

	void Renderer::draw_placed(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, int index, int n,
		Textures& textures)
	{
		const auto& w = p.slides[index].widgets[n];
		if (w->hidden || w->unbuilt)
			return;
		if (w->appear_progress < 1.0f && w->appear != model::Appear::None)
		{
			// drawn as at rest, then its new vertices faded, moved and scaled
			const int first = dl->VtxBuffer.Size;
			draw_resting(dl, cam, layout, p, index, n, textures);
			appear(dl, first, cam.to_screen(layout.widget_center(index, place_of(*w).frame)),
				ImVec2(w->frame.w * cam.scale(), w->frame.h * cam.scale()), w->appear, w->appear_progress);
			return;
		}
		draw_resting(dl, cam, layout, p, index, n, textures);
	}

	void Renderer::appear(ImDrawList* dl, int first, const ImVec2& center, const ImVec2& size, model::Appear kind, float progress)
	{
		const float e = progress * progress * (3.0f - 2.0f * progress);
		float alpha = e, scale = 1.0f;
		ImVec2 shift(0.0f, 0.0f);
		switch (kind)
		{
		case model::Appear::Rise: shift.y = (1.0f - e) * std::max(size.y * 0.4f, 40.0f); break;
		case model::Appear::Left: shift.x = -(1.0f - e) * std::max(size.x * 0.5f, 60.0f); break;
		case model::Appear::Right: shift.x = (1.0f - e) * std::max(size.x * 0.5f, 60.0f); break;
		case model::Appear::Zoom: scale = 0.4f + 0.6f * e; break;
		case model::Appear::Pop:
			// up to 115 % at two thirds, then back to its size
			scale = progress < 0.66f ? 1.15f * progress / 0.66f : 1.15f - 0.15f * (progress - 0.66f) / 0.34f;
			alpha = std::min(1.0f, progress * 3.0f);
			break;
		default: break;
		}
		for (int i = first; i < dl->VtxBuffer.Size; i++)
		{
			ImDrawVert& v = dl->VtxBuffer[i];
			v.pos = ImVec2(center.x + (v.pos.x - center.x) * scale + shift.x, center.y + (v.pos.y - center.y) * scale + shift.y);
			const ImU32 a = (v.col >> IM_COL32_A_SHIFT) & 0xFF;
			v.col = (v.col & ~IM_COL32_A_MASK) | ((ImU32)(a * alpha + 0.5f) << IM_COL32_A_SHIFT);
		}
	}

	void Renderer::draw_resting(ImDrawList* dl, const Camera& cam, const Layout& layout, const model::Presentation& p, int index, int n,
		Textures& textures)
	{
		const auto& w = p.slides[index].widgets[n];
		const auto [frame, angle] = place_of(*w);
		const ImVec2 lo = layout.widget_min(index, frame), hi = layout.widget_max(index, frame);
		if (angle == 0.0f)
		{
			if (outside(cam.to_screen(lo), cam.to_screen(hi), cam.viewport_pos(), cam.viewport_size()) && w->type() != model::WidgetType::Image)
				return;											// an image may be rotated or distorted beyond its frame
			draw_widget(dl, cam, *w, lo, hi, p, textures);
			return;
		}
		// turned widget: drawn upright around its centre, then turned; clipped by the box of its turned frame
		ImVec2 corners[4];
		layout.widget_corners(index, frame, angle, corners);
		ImVec2 bmin(FLT_MAX, FLT_MAX), bmax(-FLT_MAX, -FLT_MAX);
		for (const ImVec2& q : corners)
		{
			const ImVec2 s = cam.to_screen(q);
			bmin = ImVec2(std::min(bmin.x, s.x), std::min(bmin.y, s.y)), bmax = ImVec2(std::max(bmax.x, s.x), std::max(bmax.y, s.y));
		}
		if (outside(bmin, bmax, cam.viewport_pos(), cam.viewport_size()) && w->type() != model::WidgetType::Image)
			return;
		const ImVec2 cmin = dl->GetClipRectMin(), cmax = dl->GetClipRectMax();
		const ImVec4 clip(std::max(bmin.x, cmin.x), std::max(bmin.y, cmin.y), std::min(bmax.x, cmax.x), std::min(bmax.y, cmax.y));
		turned(dl, cam.to_screen(layout.widget_center(index, frame)), angle * pi / 180.0f,
			w->type() == model::WidgetType::Image ? ImVec4(cmin.x, cmin.y, cmax.x, cmax.y) : clip,
			[&] { draw_widget(dl, cam, *w, lo, hi, p, textures); });
	}

	void Renderer::set_focus(int slide, int widget, bool highlight)
	{
		_focus_slide = slide, _focus_widget = widget;
		// the highlight fades in on the focused widget, and out when the focus goes (or the widget changes)
		const float step = ImGui::GetIO().DeltaTime / highlight_fade;
		const bool wanted = highlight && slide >= 0 && widget >= 0;
		if (wanted && (slide != _hl_slide || widget != _hl_widget))
		{
			if (_hl_amount <= 0.0f)
				_hl_slide = slide, _hl_widget = widget;
			else
				_hl_amount = std::max(0.0f, _hl_amount - step * 2.0f);	// the previous one goes first, quickly
			return;
		}
		_hl_amount = std::clamp(_hl_amount + (wanted ? step : -step), 0.0f, 1.0f);
	}

	static float smooth(float t) { return t * t * (3.0f - 2.0f * t); }

	float Renderer::highlight_zoom(const model::Presentation& p, int slide, int widget) const
	{
		if (_hl_amount <= 0.0f || slide != _hl_slide || widget != _hl_widget || slide < 0 || widget < 0)
			return 1.0f;
		return 1.0f + p.highlight_of(*p.slides[slide].widgets[widget]).zoom * smooth(_hl_amount);
	}

	void Renderer::draw_highlight(ImDrawList* dl, const Camera& base, const Layout& layout, const model::Presentation& p, Textures& textures)
	{
		if (_hl_amount <= 0.0f || _hl_slide < 0 || _hl_slide >= (int)p.slides.size() || _hl_slide >= (int)layout.centers.size()
			|| _hl_widget < 0 || _hl_widget >= (int)p.slides[_hl_slide].widgets.size() || p.slides[_hl_slide].widgets[_hl_widget]->hidden)
			return;
		const float k = smooth(_hl_amount);
		const model::Widget& w = *p.slides[_hl_slide].widgets[_hl_widget];
		const model::Highlight& h = p.highlight_of(w);
		const ImVec2 vp = base.viewport_pos(), vs = base.viewport_size();

		// the rest again, out of focus, over itself
		if (h.blur > 0.0f && blur)
		{
			const TextTracePause pause;
			Picture picture;
			const bool drawn = blur(vs, h.blur * 0.02f * vs.y, [&](ImDrawList* list, float res) {
				const ImVec2 size(vs.x * res, vs.y * res);
				Camera small = base;
				small.set_viewport(ImVec2(0.0f, 0.0f), size);
				View v = base.view();
				v.scale *= res;
				small.set(v);
				list->AddRectFilled(ImVec2(0.0f, 0.0f), size, _background);
				draw_background(list, p, textures, ImVec2(0.0f, 0.0f), size);
				const uint32_t b = _background;
				draw_scene(list, small, layout, p, textures, (b & 0xFF) << 24 | (b >> 8 & 0xFF) << 16 | (b >> 16 & 0xFF) << 8 | b >> 24);
			}, picture);
			if (drawn)
				dl->AddImage(picture.texture, vp, ImVec2(vp.x + vs.x, vp.y + vs.y), picture.uv0, picture.uv1, IM_COL32(255, 255, 255, (int)(255.0f * k + 0.5f)));
		}

		// veil over the rest, of the colour of the background
		const ImU32 bg = _background;
		if (h.dim > 0.0f)
		{
			const float a = std::clamp(h.dim, 0.0f, 1.0f) * k * (float)(bg >> IM_COL32_A_SHIFT & 0xFF);
			dl->AddRectFilled(vp, ImVec2(vp.x + vs.x, vp.y + vs.y), (bg & ~IM_COL32_A_MASK) | ((ImU32)a << IM_COL32_A_SHIFT));
		}

		// from here, as the slide sees it, and from closer, around the widget
		Camera close = layout.seen_from(_hl_slide, base);
		if (h.zoom > 0.0f)
		{
			const ImVec2 at = layout.widget_center(_hl_slide, place_of(w).frame);
			const float f = 1.0f + h.zoom * k;
			View v = close.view();
			v.center = ImVec2(at.x + (v.center.x - at.x) / f, at.y + (v.center.y - at.y) / f);
			v.scale *= f;
			close.set(v);
		}
		upright(dl, close, [&](const Camera& flat) { draw_raised(dl, flat, close.angle(), layout, p, textures, k); });
	}

	void Renderer::draw_raised(ImDrawList* dl, const Camera& cam, float angle, const Layout& layout, const model::Presentation& p, Textures& textures, float k)
	{
		const model::Widget& w = *p.slides[_hl_slide].widgets[_hl_widget];
		const model::Highlight& h = p.highlight_of(w);
		const ImVec2 vp = cam.viewport_pos(), vs = cam.viewport_size();
		// the turned frame, a margin around it (the card), in screen space
		ImVec2 q[4];
		const Place place = place_of(w);
		layout.widget_corners(_hl_slide, place.frame, place.angle, q);
		const ImVec2 c = cam.to_screen(layout.widget_center(_hl_slide, place.frame));
		const float margin = std::min(w.frame.w, w.frame.h) * 0.04f * cam.scale();
		auto grown = [&](const ImVec2 src[4], float by, ImVec2 out[4], const ImVec2& offset) {
			// the same distance beyond the four sides
			ImVec2 s[4];
			for (int i = 0; i < 4; i++)
				s[i] = cam.to_screen(src[i]);
			const float ux = s[1].x - s[0].x, uy = s[1].y - s[0].y, u = by / std::max(std::hypot(ux, uy), 1e-3f);
			const float vx = s[3].x - s[0].x, vy = s[3].y - s[0].y, v = by / std::max(std::hypot(vx, vy), 1e-3f);
			for (int i = 0; i < 4; i++)
			{
				const float a = i == 1 || i == 2 ? u : -u, b = i >= 2 ? v : -v;
				out[i] = ImVec2(s[i].x + ux * a + vx * b + offset.x, s[i].y + uy * a + vy * b + offset.y);
			}
		};
		if (h.shadow > 0.0f)
		{
			// shadow: layers growing and fading, shifted down; then the card, a little lighter than the slide
			const float strength = std::clamp(h.shadow, 0.0f, 1.0f) * k;
			const float blur = std::max(margin * 3.0f, 2.0f);
			const ImVec2 shift(0.0f, blur * 0.5f);
			static constexpr int layers = 10;
			for (int i = layers; i >= 1; i--)
			{
				ImVec2 s[4];
				grown(q, margin + blur * i / layers, s, shift);
				dl->AddConvexPolyFilled(s, 4, IM_COL32(0, 0, 0, (int)(255.0f * strength * 0.9f / layers)));
			}
			ImVec2 card[4];
			grown(q, margin, card, ImVec2(0.0f, 0.0f));
			const ImU32 slide = themed(p.slide_color, default_slide, light_slide);
			const ImVec4 sc = ImGui::ColorConvertU32ToFloat4(slide);
			const float lift = _light ? 1.0f : 0.06f;			// a light card stays white, a dark one is raised a little
			const ImVec4 lifted(std::min(sc.x + lift, 1.0f), std::min(sc.y + lift, 1.0f), std::min(sc.z + lift, 1.0f), k);
			dl->AddConvexPolyFilled(card, 4, ImGui::ColorConvertFloat4ToU32(lifted));
		}

		if (h.glow > 0.0f)
		{
			// glow: bands of the colour around the card, shaded from one edge to the other, more transparent outwards (quadratic falloff)
			const float size = std::max(std::sqrt(w.frame.w * w.frame.h) * h.glow * cam.scale(), 2.0f);
			const ImU32 col = to_imgui(h.glow_color);
			const float base = (float)(col >> IM_COL32_A_SHIFT & 0xFF) * k * 0.85f;
			static constexpr int bands = 8;
			const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
			dl->PrimReserve(bands * 24, (bands + 1) * 4);
			const unsigned int first = dl->_VtxCurrentIdx;
			for (int i = 0; i <= bands; i++)
			{
				const float f = 1.0f - (float)i / bands;
				const ImU32 shade = (col & ~IM_COL32_A_MASK) | ((ImU32)(base * f * f) << IM_COL32_A_SHIFT);
				ImVec2 g[4];
				grown(q, margin + size * i / bands, g, ImVec2(0.0f, 0.0f));
				for (const ImVec2& s : g)
					dl->PrimWriteVtx(s, white, shade);
			}
			for (int i = 0; i < bands; i++)
				for (int j = 0; j < 4; j++)
				{
					const unsigned int a = first + i * 4 + j, b = first + i * 4 + (j + 1) % 4;
					for (unsigned int v : { a, b, b + 4, a, b + 4, a + 4 })
						dl->PrimWriteIdx((ImDrawIdx)v);
				}
			if (h.shadow <= 0.0f)
			{
				// without a card the glow would show through a transparent widget: a card of the slide colour holds it
				ImVec2 card[4];
				grown(q, margin, card, ImVec2(0.0f, 0.0f));
				const ImU32 slide = themed(p.slide_color, default_slide, light_slide);
				dl->AddConvexPolyFilled(card, 4, (slide & ~IM_COL32_A_MASK) | ((ImU32)(255.0f * k) << IM_COL32_A_SHIFT));
			}
		}

		if (TextTrace* trace = TextTrace::current(); trace && (h.shadow > 0.0f || h.glow > 0.0f))
		{
			ImVec2 card[4];
			grown(q, margin, card, ImVec2(0.0f, 0.0f));
			// the texts under it are already where they are seen
			const ImVec2 mid(vp.x + vs.x * 0.5f, vp.y + vs.y * 0.5f);
			const float cs = std::cos(angle), sn = std::sin(angle);
			for (ImVec2& s : card)
				s = ImVec2(mid.x + (s.x - mid.x) * cs - (s.y - mid.y) * sn, mid.y + (s.x - mid.x) * sn + (s.y - mid.y) * cs);
			trace->cover(card);
		}

		// the widget itself, clipped by the viewport only
		dl->PushClipRect(vp, ImVec2(vp.x + vs.x, vp.y + vs.y), true);
		// what it sits on (a paper, a panel: an earlier widget whose frame holds it) goes with it, or dark text on a dark card
		const auto& frames = p.slides[_hl_slide].widgets;
		for (int i = 0; i < _hl_widget; i++)
		{
			const model::Widget& under = *frames[i];
			const auto& u = under.frame;
			if (!under.hidden && u.x <= w.frame.x && u.y <= w.frame.y && u.x + u.w >= w.frame.x + w.frame.w && u.y + u.h >= w.frame.y + w.frame.h)
				draw_placed(dl, cam, layout, p, _hl_slide, i, textures);
		}
		draw_placed(dl, cam, layout, p, _hl_slide, _hl_widget, textures);
		dl->PopClipRect();

		const float frame = h.frame * cam.scale();
		if (frame >= 0.5f)
		{
			ImVec2 f[4];
			grown(q, margin + frame * 0.5f, f, ImVec2(0.0f, 0.0f));
			const ImU32 col = to_imgui(h.frame_color);
			const ImU32 faded = (col & ~IM_COL32_A_MASK) | ((ImU32)((col >> IM_COL32_A_SHIFT & 0xFF) * k) << IM_COL32_A_SHIFT);
			dl->AddPolyline(f, 4, faded, ImDrawFlags_Closed, frame);
		}
	}

	void Renderer::draw_background(ImDrawList* dl, const model::Presentation& p, Textures& textures, const ImVec2& a, const ImVec2& b)
	{
		using Mode = model::BackgroundMode;
		if (p.background_image.empty() || p.background_opacity <= 0.0f)
			return;
		const Texture& tex = textures.get_soon(p.path_of(p.background_image));
		if (!tex.valid())
			return;
		const ImU32 tint = IM_COL32(255, 255, 255, (int)(std::clamp(p.background_opacity, 0.0f, 1.0f) * 255.0f + 0.5f));
		const ImVec2 size(b.x - a.x, b.y - a.y), image((float)tex.width, (float)tex.height);
		dl->PushClipRect(a, b, true);
		switch (p.background_mode)
		{
		case Mode::Stretch:
			dl->AddImage(tex.ref(), a, b, ImVec2(0, 0), ImVec2(1, 1), tint);
			break;
		case Mode::Fill:
		{
			// the smallest scale that covers the rectangle; the image is centred and cropped
			const float k = std::max(size.x / image.x, size.y / image.y);
			const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), h(image.x * k * 0.5f, image.y * k * 0.5f);
			dl->AddImage(tex.ref(), ImVec2(c.x - h.x, c.y - h.y), ImVec2(c.x + h.x, c.y + h.y), ImVec2(0, 0), ImVec2(1, 1), tint);
			break;
		}
		case Mode::Tile:
		{
			// at the size of the image, from the top left corner; at most a few thousand tiles
			const float step = std::max(image.x, image.y) < 8.0f ? 8.0f / std::max(image.x, image.y) : 1.0f;
			const ImVec2 t(image.x * step, image.y * step);
			for (float y = a.y; y < b.y; y += t.y)
				for (float x = a.x; x < b.x; x += t.x)
					dl->AddImage(tex.ref(), ImVec2(x, y), ImVec2(x + t.x, y + t.y), ImVec2(0, 0), ImVec2(1, 1), tint);
			break;
		}
		case Mode::Center:
		{
			const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), h(image.x * 0.5f, image.y * 0.5f);
			dl->AddImage(tex.ref(), ImVec2(c.x - h.x, c.y - h.y), ImVec2(c.x + h.x, c.y + h.y), ImVec2(0, 0), ImVec2(1, 1), tint);
			break;
		}
		}
		dl->PopClipRect();
	}

	void Renderer::draw_widget(ImDrawList* dl, const Camera& cam, const model::Widget& w, const ImVec2& lo, const ImVec2& hi,
		const model::Presentation& p, Textures& textures)
	{
		const Timed timed(timings, &w);
		switch (w.type())
		{
		case model::WidgetType::Text:
			draw_markdown(dl, cam, static_cast<const model::TextWidget&>(w), lo, hi, p, textures);
			break;
		case model::WidgetType::Image:
			draw_image(dl, cam, lo, hi, static_cast<const model::ImageWidget&>(w), p, textures);
			break;
		case model::WidgetType::Code:
			draw_code(dl, cam, static_cast<const model::CodeWidget&>(w), lo, hi);
			break;
		case model::WidgetType::Shape:
			draw_shape(dl, cam, static_cast<const model::ShapeWidget&>(w), lo, hi);
			break;
		case model::WidgetType::Form:
		case model::WidgetType::Script:
		{
			// the panel under the live controls, which the application draws in a window of its own; alone where they
			// are not drawn (export, presenter screen, turned or small widget)
			const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
			const float px = (w.type() == model::WidgetType::Form ? static_cast<const model::FormWidget&>(w).size : static_cast<const model::ScriptWidget&>(w).size) * cam.scale();
			dl->AddRectFilled(a, b, _light ? IM_COL32(228, 232, 240, 255) : IM_COL32(34, 38, 48, 255), px * 0.3f);
			break;
		}
		case model::WidgetType::Gantt:
		case model::WidgetType::Kanban:
		{
			const auto& view=static_cast<const model::ProjectWidget&>(w);
			const ImVec2 a=cam.to_screen(lo), b=cam.to_screen(hi);
			const float px=23.0f*cam.scale();
			dl->AddRectFilled(a,b,_light?IM_COL32(232,237,245,255):IM_COL32(30,37,48,255),px*.3f);
			const ImU32 ink=_light?IM_COL32_BLACK:IM_COL32_WHITE;
			const ImU32 colors[]={IM_COL32(105,119,145,255),IM_COL32(70,151,226,255),IM_COL32(221,164,72,255),IM_COL32(72,174,122,255)};
			if (const auto* project=p.project(view.project_id)) {
				const auto summary=project->summary(view.group);
				instrument_text(dl,project->title,ImVec2((a.x+b.x)*.5f,a.y+px),std::max(px,3.0f),b.x-a.x,ink,.5f,.5f);
				if(view.gantt) {
					const float left=a.x+(b.x-a.x)*.3f, span=std::max(1,summary.last-summary.first);
					const float row=std::max(2.0f,(b.y-a.y-px*2)/std::max(1,std::min(summary.count,12)));
					float y=a.y+px*2;
					for(const auto& t:project->tasks) if(!t.group && !t.archived && project->inside(t,view.group) && y+row<=b.y) {
						instrument_text(dl,t.title,ImVec2(a.x+2,y+row*.5f),std::min(px,row*.65f),left-a.x-4,ink,0,.5f);
						const float x=left+(b.x-left-4)*(t.start-summary.first)/span, width=std::max(2.0f,(b.x-left-4)*(project->finish(t)-t.start)/span);
						dl->AddRectFilled(ImVec2(x,y+row*.2f),ImVec2(x+width,y+row*.8f),colors[t.status],2); y+=row;
					}
				} else {
					const float width=(b.x-a.x)/4;
					const char* labels[]={"PROJECT_TODO","PROJECT_DOING","PROJECT_REVIEW","PROJECT_DONE"};
					for(int state=0;state<4;++state) {
						const float x=a.x+state*width; float y=a.y+px*2;
						instrument_text(dl,project->statuses[state].empty()?i18n::tr(labels[state]):project->statuses[state],ImVec2(x+width*.5f,y),px*.7f,width-2,ink,.5f,.5f); y+=px;
						for(const auto& t:project->tasks) if(!t.group && !t.archived && t.status==state && project->inside(t,view.group) && y+px*1.6f<b.y) {
							dl->AddRectFilled(ImVec2(x+2,y),ImVec2(x+width-2,y+px*1.4f),colors[state],2); instrument_text(dl,t.title,ImVec2(x+width*.5f,y+px*.7f),px*.65f,width-6,IM_COL32_WHITE,.5f,.5f); y+=px*1.6f;
						}
					}
				}
			} else instrument_text(dl,i18n::tr(view.gantt?"PROJECT_GANTT":"PROJECT_KANBAN"),ImVec2((a.x+b.x)*.5f,(a.y+b.y)*.5f),px*1.5f,b.x-a.x,ink,.5f,.5f);
			break;
		}
		case model::WidgetType::Algorithm:
		{
			const auto& node = static_cast<const model::AlgorithmWidget&>(w);
			using Kind = model::AlgorithmWidget::Kind;
			const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
			const float px = std::min((b.x - a.x) / 12.0f, (b.y - a.y) / 4.0f);
			const ImU32 colors[] = { IM_COL32(36, 112, 82, 255), IM_COL32(136, 55, 66, 255), IM_COL32(43, 82, 130, 255), IM_COL32(143, 95, 37, 255), IM_COL32(100, 65, 150, 255), IM_COL32(100, 65, 150, 255), IM_COL32(43, 74, 88, 255), IM_COL32(34, 102, 110, 255), IM_COL32(34, 102, 110, 255), IM_COL32(34, 102, 110, 255), IM_COL32(110, 91, 48, 255), IM_COL32(110, 91, 48, 255), IM_COL32(100, 65, 150, 255), IM_COL32(100, 65, 150, 255), IM_COL32(136, 55, 66, 255), IM_COL32(100, 65, 150, 255), IM_COL32(45, 99, 123, 255), IM_COL32(45, 99, 123, 255), IM_COL32(45, 99, 123, 255) , IM_COL32(43, 110, 130, 255), IM_COL32(120, 90, 50, 255), 0, 0, 0};
			const ImU32 color = colors[(int)node.kind];
			const char* signs[] = { "", "+", "-", "*", "/", "%" };
			if (node.grafcet())
			{
				const ImVec2 mid((a.x+b.x)*0.5f, (a.y+b.y)*0.5f);
				const float stroke = std::max(1.0f, px*0.12f);
				const ImU32 line = IM_COL32(150,165,190,255), green = IM_COL32(126,255,155,255);
				const float size = std::min((b.x-a.x)/8.0f, (b.y-a.y)*0.5f);
				if (node.kind == Kind::GrafcetStep)
				{
					// a square box with its number, doubled when initial, green with its token while active
					dl->AddRectFilled(a, b, node.highlighted ? IM_COL32(36,112,82,255) : IM_COL32(43,49,62,255));
					dl->AddRect(a, b, node.highlighted ? green : line, 0.0f, 0, stroke);
					if (node.operation == 1)
						dl->AddRect(ImVec2(a.x+stroke*3,a.y+stroke*3), ImVec2(b.x-stroke*3,b.y-stroke*3), node.highlighted ? green : line, 0.0f, 0, stroke);
					instrument_text(dl, node.name, ImVec2(mid.x, node.highlighted ? mid.y - size*0.35f : mid.y), size*1.2f, b.x-a.x, IM_COL32_WHITE, 0.5f, 0.5f);
					if (node.highlighted)
						dl->AddCircleFilled(ImVec2(mid.x, mid.y + size*0.75f), size*0.3f, green);
				}
				else if (node.kind == Kind::GrafcetTransition)
				{
					// a short thick bar across the link, the receptivity beside it
					const float half = std::min((b.x-a.x)*0.2f, (b.y-a.y)*0.8f);
					dl->AddLine(ImVec2(mid.x, a.y), ImVec2(mid.x, b.y), line, stroke);
					dl->AddRectFilled(ImVec2(mid.x-half, mid.y-stroke*1.5f), ImVec2(mid.x+half, mid.y+stroke*1.5f), line);
					std::string text = node.left;
					if (std::atof(node.right.c_str()) > 0.0)
						text += "  (" + node.right + " s)";
					instrument_text(dl, text, ImVec2((mid.x+half+b.x)*0.5f, mid.y - size*0.7f), size, b.x-mid.x-half, IM_COL32_WHITE, 0.5f, 0.5f);
				}
				else
				{
					dl->AddRectFilled(a, b, IM_COL32(43,49,62,255));
					dl->AddRect(a, b, line, 0.0f, 0, stroke);
					const std::string text = std::string(node.operation == 1 ? "S  " : node.operation == 2 ? "R  " : "") + (node.output.empty() ? node.name : node.output);
					instrument_text(dl, text, mid, size, b.x-a.x, IM_COL32_WHITE, 0.5f, 0.5f);
				}
				break;
			}
			if (node.flowchart && node.kind != Kind::Controller)
			{
				const char* tests[] = { "==", "!=", "<", "<=", ">", ">=" };
				const std::string left = node.left_channel.empty() ? node.left : "$" + node.left_channel;
				const std::string right = node.right_channel.empty() ? node.right : "$" + node.right_channel;
				const ImVec2 mid((a.x+b.x)*0.5f, (a.y+b.y)*0.5f);
				const float stroke = std::max(1.0f, px*0.1f), skew = (b.y-a.y)*0.35f;
				const ImU32 edge = node.highlighted ? IM_COL32(126,255,155,255) : IM_COL32(255,255,255,150);
				std::string text = i18n::tr(node.kind_key(node.kind));
				float room = (b.x-a.x) - px*2.0f;
				std::vector<ImVec2> shape;
				switch (node.kind)
				{
				case Kind::Condition: case Kind::Loop: case Kind::For: case Kind::Repeat: case Kind::Wait:
					shape = { {mid.x,a.y}, {b.x,mid.y}, {mid.x,b.y}, {a.x,mid.y} };
					text = node.kind == Kind::For ? node.variable + " = " + left + " .. " + right : left + " " + tests[node.operation] + " " + right + " ?";
					room = (b.x-a.x)*0.6f;
					break;
				case Kind::Input: case Kind::Output:
					shape = { {a.x+skew,a.y}, {b.x,a.y}, {b.x-skew,b.y}, {a.x,b.y} };
					text += " : " + (node.kind == Kind::Input ? node.variable : left);
					room -= skew;
					break;
				case Kind::Assign:
					text = node.variable + " = " + left + (node.operation ? std::string(" ") + signs[node.operation] + " " + right : "");
					break;
				case Kind::Call: text = node.otherwise; break;
				case Kind::Function: text = node.name; break;
				case Kind::Delay: text = left + " s"; break;
				default: break;
				}
				const bool terminal = node.kind == Kind::Start || node.kind == Kind::End || node.kind == Kind::Return;
				if (shape.empty())
				{
					const float rounding = terminal ? (b.y-a.y)*0.5f : 0.0f;
					dl->AddRectFilled(a, b, color, rounding);
					dl->AddRect(a, b, edge, rounding, 0, node.highlighted ? stroke*2.5f : stroke);
					if (node.kind == Kind::Call || node.kind == Kind::Function)
						for (const float x : { a.x+px, b.x-px })
							dl->AddLine(ImVec2(x,a.y), ImVec2(x,b.y), edge, stroke);
				}
				else
				{
					dl->AddConvexPolyFilled(shape.data(), (int)shape.size(), color);
					dl->AddPolyline(shape.data(), (int)shape.size(), edge, ImDrawFlags_Closed, node.highlighted ? stroke*2.5f : stroke);
				}
				instrument_text(dl, text, mid, std::min((b.x-a.x)/9.0f, (b.y-a.y)*0.42f), room, IM_COL32_WHITE, 0.5f, 0.5f);
				if (node.breakpoint) dl->AddCircleFilled(ImVec2(b.x-px*0.55f,a.y+px*0.55f),px*0.25f,IM_COL32(255,87,87,255));
				if (node.flow_outputs() == 2 && node.kind != Kind::Call)
				{
					// the answers beside their connectors
					instrument_text(dl, i18n::tr(node.flow_label(0)), ImVec2(mid.x+px*1.6f, b.y+px*0.6f), px*0.8f, px*4.0f, IM_COL32(150,165,190,255), 0.5f, 0.5f);
					instrument_text(dl, i18n::tr(node.flow_label(1)), ImVec2(node.mirror_ports ? a.x-px*1.6f : b.x+px*1.6f, mid.y-px*0.7f), px*0.8f, px*4.0f, IM_COL32(150,165,190,255), 0.5f, 0.5f);
				}
				break;
			}
			dl->AddRectFilled(a, b, color, px * 0.3f);
			if (node.breakpoint) dl->AddCircleFilled(ImVec2(b.x-px*0.55f,a.y+px*0.55f),px*0.25f,IM_COL32(255,87,87,255));
			if (node.highlighted) dl->AddRect(a, b, IM_COL32(126, 255, 155, 255), px * 0.3f, 0, std::max(2.0f, px * 0.12f));
			if (node.kind != Kind::Controller)
			{
				const ImVec2 icon(a.x + px, a.y + px);
				const float radius = px * 0.4f, stroke = std::max(1.0f, px * 0.08f);
				if (node.kind == Kind::Start) dl->AddTriangleFilled(ImVec2(icon.x-radius,icon.y-radius), ImVec2(icon.x-radius,icon.y+radius), ImVec2(icon.x+radius,icon.y), IM_COL32_WHITE);
				else if (node.kind == Kind::End) dl->AddRectFilled(ImVec2(icon.x-radius,icon.y-radius), ImVec2(icon.x+radius,icon.y+radius), IM_COL32_WHITE);
				else if (node.kind == Kind::Assign) instrument_text(dl, "=", icon, px, px, IM_COL32_WHITE, 0.5f, 0.5f);
				else if (node.kind == Kind::Function || node.kind == Kind::Call || node.kind == Kind::Return) instrument_text(dl, "f()", icon, px*0.7f, px*1.5f, IM_COL32_WHITE, 0.5f, 0.5f);
				else if (node.kind == Kind::Delay || node.kind == Kind::Wait) instrument_text(dl, "t", icon, px, px, IM_COL32_WHITE, 0.5f, 0.5f);
				else if (node.kind == Kind::List || node.kind == Kind::Append || node.kind == Kind::ListSet) instrument_text(dl, "[]", icon, px*0.8f, px*1.5f, IM_COL32_WHITE, 0.5f, 0.5f);
				else if (node.kind == Kind::Condition) instrument_text(dl, "?", icon, px, px, IM_COL32_WHITE, 0.5f, 0.5f);
				else
				{
					dl->PathArcTo(icon, radius, 0.2f, 5.5f, 15); dl->PathStroke(IM_COL32_WHITE, 0, stroke);
					dl->AddTriangleFilled(ImVec2(icon.x+radius,icon.y), ImVec2(icon.x+radius*0.1f,icon.y-radius*0.4f), ImVec2(icon.x+radius*1.1f,icon.y-radius*0.9f), IM_COL32_WHITE);
				}
				instrument_text(dl, i18n::tr(node.kind_key(node.kind)), ImVec2((a.x+b.x)*0.5f + px*0.4f, a.y+px), px, b.x-a.x-px*2, IM_COL32_WHITE, 0.5f, 0.5f);
				const auto& arithmetic = signs;
				const char* comparisons[] = { "==", "!=", "<", "<=", ">", ">=" };
				std::string expression;
				const std::string left = node.left_channel.empty() ? node.left : "$" + node.left_channel;
				const std::string right = node.right_channel.empty() ? node.right : "$" + node.right_channel;
				if (node.kind == Kind::Assign) expression = node.variable + " = " + left + (node.operation ? std::string(" ") + arithmetic[node.operation] + " " + right : "");
				else if (node.kind == Kind::Loop || node.kind == Kind::Condition || node.kind == Kind::Repeat || node.kind == Kind::Wait) expression = left + " " + comparisons[node.operation] + " " + right;
				else if (node.kind == Kind::Delay) expression = left + " s";
				else if (node.kind == Kind::For) expression = node.variable + " = " + left + " .. " + right + " (" + node.increment + ")";
				else if (node.kind == Kind::List) expression = node.variable + " = []";
				else if (node.kind == Kind::Append) expression = node.variable + " + [" + left + "]";
				else if (node.kind == Kind::ListSet) expression = node.variable + "[" + left + "] = " + right;
				else if (node.kind == Kind::Call) expression = node.otherwise;
				else if (node.kind == Kind::Function) expression = node.name;
				else if (node.kind == Kind::Input) expression = node.variable + " = " + left;
				else if (node.kind == Kind::Output) expression = (node.output.empty() ? std::string("> ") : node.output + " = ") + left;
				if (!expression.empty())
				{
					dl->AddLine(ImVec2(a.x+px*0.5f,a.y+px*1.65f), ImVec2(b.x-px*0.5f,a.y+px*1.65f), IM_COL32(255,255,255,75), stroke);
					instrument_text(dl, expression, ImVec2((a.x+b.x)*0.5f, a.y+(b.y-a.y)*0.72f), px, b.x-a.x, IM_COL32_WHITE, 0.5f, 0.5f);
				}
			}

			break;
		}
		case model::WidgetType::Audio:
			draw_audio(dl, cam, lo, hi, static_cast<const model::AudioWidget&>(w));
			break;
		case model::WidgetType::Speaker:
			draw_speaker(dl, cam, lo, hi, static_cast<const model::SpeakerWidget&>(w));
			break;
		case model::WidgetType::Media:
			draw_media(dl, cam, lo, hi, static_cast<const model::MediaWidget&>(w));
			break;
		case model::WidgetType::Drawing:
			draw_drawing(dl, cam, lo, hi, static_cast<const model::DrawingWidget&>(w), p);
			break;
		case model::WidgetType::Data:
			draw_data_widget(dl, cam, lo, hi, static_cast<const model::DataWidget&>(w), p);
			break;
		case model::WidgetType::Qr:
			draw_qr(dl, cam, lo, hi, static_cast<const model::QrWidget&>(w));
			break;
		case model::WidgetType::Clock:
			draw_clock(dl, cam, lo, hi, static_cast<const model::ClockWidget&>(w));
			break;
		case model::WidgetType::Generative:
		{
			const auto& g = static_cast<const model::GenerativeWidget&>(w);
			draw_generated(dl, cam.to_screen(lo), cam.to_screen(hi), g, p, textures);
		}
			break;
		case model::WidgetType::Physics:
		{
			const auto& physics = static_cast<const model::PhysicsWidget&>(w);
			const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
			std::string error = draw_physics(dl, a, b, physics, body_places, !shaders_allowed || shaders_allowed());
			if (error.empty() && physics_error)
				error = physics_error(physics);
			if (!error.empty())
				dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(a.x + 6.0f, a.y + 6.0f), IM_COL32(255, 120, 100, 255), error.c_str(), nullptr, std::max(b.x - a.x - 12.0f, 1.0f));
			break;
		}
		case model::WidgetType::Camera:
			draw_camera(dl, cam, lo, hi, static_cast<const model::CameraWidget&>(w));
			break;
		case model::WidgetType::Poll:
			draw_poll(dl, cam, lo, hi, static_cast<const model::PollWidget&>(w));
			break;
		case model::WidgetType::Connection:
			draw_connection(dl, cam, lo, hi, static_cast<const model::ConnectionWidget&>(w));
			break;
		case model::WidgetType::Gear:
			draw_gear(dl, cam, lo, hi, static_cast<const model::GearWidget&>(w));
			break;
		case model::WidgetType::TruthTable:
			draw_truth_table(dl, cam, lo, hi, static_cast<const model::TruthTableWidget&>(w));
			break;
		case model::WidgetType::Block:
			draw_block(dl, cam, lo, hi, static_cast<const model::BlockWidget&>(w));
			break;
		case model::WidgetType::Control:
			draw_control(dl, cam, lo, hi, static_cast<const model::ControlWidget&>(w));
			break;
		case model::WidgetType::Instrument:
			draw_instrument(dl, cam, lo, hi, static_cast<const model::InstrumentWidget&>(w));
			break;
		}
	}

	const Renderer::QrShape& Renderer::qr_shape(const std::string& text, int level)
	{
		const int frame = ImGui::GetFrameCount();
		// a text that changes with its {{values}} would leave a code behind at each change
		if (_qr.size() > 64)
			std::erase_if(_qr, [&](const auto& e) { return e.second.used < frame - 60; });
		const auto [it, added] = _qr.try_emplace((char)('0' + level) + text);
		QrShape& s = it->second;
		s.used = frame;
		if (!added)
			return s;
		qr::Code c = qr::encode(text, (qr::Level)level);
		s.size = c.size;
		for (int y = 0; y < c.size; y++)
			for (int x = 0; x < c.size; x++)
			{
				if (!c.at(x, y))
					continue;
				// as wide as possible, then as high as possible; taken once
				int w = 1, h = 1;
				while (x + w < c.size && c.at(x + w, y))
					w++;
				auto full = [&](int row) {
					for (int i = 0; i < w; i++)
						if (!c.at(x + i, row))
							return false;
					return true;
				};
				while (y + h < c.size && full(y + h))
					h++;
				for (int k = 0; k < h; k++)
					std::fill_n(c.dark.begin() + (size_t)(y + k) * c.size + x, w, (uint8_t)0);
				s.runs.push_back({ (uint8_t)x, (uint8_t)y, (uint8_t)w, (uint8_t)h });
			}
		return s;
	}

	// "1:05", "12:34:56"
	static std::string clock_text(int total, bool hours, bool seconds)
	{
		char text[32];
		const int h = total / 3600, m = total / 60 % 60, s = total % 60;
		if (hours && seconds)
			std::snprintf(text, sizeof(text), "%02d:%02d:%02d", h, m, s);
		else if (hours)
			std::snprintf(text, sizeof(text), "%02d:%02d", h, m);
		else if (h > 0)
			std::snprintf(text, sizeof(text), "%d:%02d:%02d", h, m, s);
		else
			std::snprintf(text, sizeof(text), "%d:%02d", m, s);
		return text;
	}

	Texture Renderer::image_texture(const model::Presentation& p, Textures& textures, const std::string& file)
	{
		Texture texture;
		if (file.empty() || (generated && generated(file, texture)))
			return texture;
		return textures.get_soon(p.path_of(file));
	}

	void Renderer::draw_generated(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& g, const model::Presentation& p, Textures& textures)
	{
		// only the GPU pictures read an image
		const bool reads = g.kind == model::GenerativeWidget::Kind::Shader || g.kind == model::GenerativeWidget::Kind::Solid;
		draw_generative_widget(dl, a, b, g, reads ? (ImTextureID)image_texture(p, textures, g.image).id : ImTextureID());
	}

	// The settings of a generative picture which channels take over, then the picture
	void Renderer::draw_generative_widget(ImDrawList* dl, const ImVec2& lo, const ImVec2& hi, const model::GenerativeWidget& g, ImTextureID image)
	{
		auto number = [&](const std::string& channel, double fixed) {
			double value = 0.0;
			return !channel.empty() && channel_value && channel_value(channel, value) ? value : fixed;
		};
		// "#RRGGBB", or a number that turns the hue of the widget's colour
		auto color = [&](const std::string& channel, uint32_t fixed) {
			if (channel.empty())
				return fixed;
			double hue = 0.0;
			if (channel_value && channel_value(channel, hue))
			{
				float r = ((fixed >> 24) & 0xFF) / 255.0f, green = ((fixed >> 16) & 0xFF) / 255.0f, b = ((fixed >> 8) & 0xFF) / 255.0f, h, s, v;
				ImGui::ColorConvertRGBtoHSV(r, green, b, h, s, v);
				ImGui::ColorConvertHSVtoRGB((float)(hue - std::floor(hue)), std::max(s, 0.5f), std::max(v, 0.5f), r, green, b);
				return ((uint32_t)(r * 255.0f) << 24) | ((uint32_t)(green * 255.0f) << 16) | ((uint32_t)(b * 255.0f) << 8) | (fixed & 0xFF);
			}
			std::string text;
			return fill_text && fill_text("{" + channel + "}", text) ? model::color_from_text(text, fixed) : fixed;
		};
		model::GenerativeWidget live = g;			// the simulation of a reaction is shared with `g`
		live.detail = (int)std::clamp(number(g.channel_detail, g.detail), 1.0, 10.0);
		live.speed = std::clamp(number(g.channel_speed, g.speed), 0.0, 10.0);
		live.seed = (int)std::clamp(number(g.channel_seed, g.seed), -1000000.0, 1000000.0);
		live.color = color(g.channel_color, g.color);
		live.accent = color(g.channel_accent, g.accent);
		live.background = color(g.channel_background, g.background);
		live.amount = std::clamp(number(g.channel_amount, g.amount), 0.0, 1.0);
		live.altitude = std::clamp(number(g.channel_altitude, g.altitude), 0.0, 1.0);
		live.heading = std::clamp(number(g.channel_heading, g.heading), -180.0, 180.0);
		live.fog = std::clamp(number(g.channel_fog, g.fog), 0.0, 1.0);
		live.distance = std::clamp(number(g.channel_distance, g.distance), 1.0, 30.0);
		live.path_at = std::clamp(number(g.channel_path_at, g.path_at), 0.0, 1.0);
		if (shaders_allowed && !shaders_allowed())
			live.code.clear();
		// a change of speed goes on from where the animation is
		const double now = ImGui::GetTime();
		g.phase = g.clock < 0.0 ? now * live.speed : g.phase + std::clamp(now - g.clock, 0.0, 0.25) * live.speed;
		g.clock = now;
		const double range = g.range != 0.0 ? g.range : 1.0;
		const float a = (float)(g.channel_a.empty() ? g.a : number(g.channel_a, g.a * range) / range);
		const float b = (float)(g.channel_b.empty() ? g.b : number(g.channel_b, g.b * range) / range);
		g.measure = draw_generative(dl, lo, hi, live, a, b, g.phase, &g, image);
		g.state = live.state;
		g.data = std::move(live.data);
	}

	void Renderer::draw_clock(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::ClockWidget& w)
	{
		using Kind = model::ClockWidget::Kind;
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
		const float side = std::min(b.x - a.x, b.y - a.y);
		if (side < 2.0f)
			return;
		if ((w.background & 0xFF) != 0)
			dl->AddRectFilled(a, b, to_imgui(w.background), side * 0.08f);
		const ImU32 ink = to_imgui(w.color), accent = to_imgui(w.accent);
		if (!w.active)
		{
			instrument_text(dl, "OFF", c, side * 0.2f, b.x - a.x, ink, 0.5f, 0.5f);
			return;
		}
		if (w.kind == Kind::FrameRate)
		{
			const std::string text = std::to_string((int)(ImGui::GetIO().Framerate + 0.5f)) + " FPS";
			instrument_text(dl, text.c_str(), c, side * 0.55f, (b.x - a.x) * 0.92f, ink, 0.5f, 0.5f);
			return;
		}
		const std::time_t now = std::time(nullptr);
		std::tm local{};
	#ifdef _WIN32
		localtime_s(&local, &now);
	#else
		localtime_r(&now, &local);
	#endif
		if (w.kind == Kind::Analog)
		{
			const float r = side * 0.46f, line = std::max(side * 0.012f, 1.0f);
			dl->AddCircle(c, r, ink, circle_segments(r), line * 1.6f);
			for (int i = 0; i < 60; i++)
			{
				const float angle = i * pi / 30.0f, inner = r * (i % 5 == 0 ? 0.84f : 0.92f);
				const ImVec2 d(std::sin(angle), -std::cos(angle));
				dl->AddLine(ImVec2(c.x + d.x * inner, c.y + d.y * inner), ImVec2(c.x + d.x * r * 0.97f, c.y + d.y * r * 0.97f), ink, i % 5 == 0 ? line * 1.8f : line * 0.7f);
			}
			auto hand = [&](float turns, float length, float width, ImU32 col) {
				const float angle = turns * 2.0f * pi;
				dl->AddLine(c, ImVec2(c.x + std::sin(angle) * r * length, c.y - std::cos(angle) * r * length), col, width);
			};
			const float sec = (float)local.tm_sec, min = local.tm_min + sec / 60.0f, hour = local.tm_hour % 12 + min / 60.0f;
			hand(hour / 12.0f, 0.5f, line * 3.2f, ink);
			hand(min / 60.0f, 0.75f, line * 2.2f, ink);
			if (w.show_seconds)
				hand(sec / 60.0f, 0.85f, line, accent);
			dl->AddCircleFilled(c, line * 2.6f, w.show_seconds ? accent : ink);
			return;
		}
		std::string text;
		ImU32 col = ink;
		float box_w = b.x - a.x, box_h = b.y - a.y;
		if (w.kind == Kind::Digital)
			text = clock_text(local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec, true, w.show_seconds);
		else if (w.kind == Kind::Stopwatch)
			text = clock_text((int)w.elapsed, false, true);
		else
		{
			// the remaining time inside a ring that empties; at the end, the figures blink in the accent colour
			const float left = std::max(w.seconds - w.elapsed, 0.0f);
			text = clock_text((int)std::ceil(left), false, true);
			const float r = side * 0.44f, ring = std::max(side * 0.05f, 1.5f);
			dl->AddCircle(c, r, (ink & ~IM_COL32_A_MASK) | (40u << IM_COL32_A_SHIFT), circle_segments(r), ring);
			const float part = left / std::max(w.seconds, 1.0f);
			if (part > 0.0f)
			{
				dl->PathArcTo(c, r, -pi * 0.5f, -pi * 0.5f + part * 2.0f * pi, circle_segments(r));
				dl->PathStroke(accent, 0, ring);
			}
			else if (std::fmod(ImGui::GetTime(), 1.0) < 0.5)
				col = accent;
			box_w = box_h = r * 1.4f;
		}
		ImFont* font = _fonts.text;
		if (!font)
			return;
		const ImVec2 unit = font->CalcTextSizeA(100.0f, FLT_MAX, 0.0f, text.c_str());
		const float px = std::min(box_h * 0.7f, box_w * 0.92f / std::max(unit.x / 100.0f, 0.01f));
		if (px < 2.0f)
			return;
		const ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text.c_str());
		dl->AddText(font, px, ImVec2(c.x - size.x * 0.5f, c.y - size.y * 0.5f), col, text.c_str());
	}

	void Renderer::draw_qr(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::QrWidget& w)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		std::string filled;
		const QrShape& s = qr_shape(fill_text && fill_text(w.text, filled) ? filled : w.text, w.level);
		if (!s.size)
		{
			const ImU32 c = IM_COL32(150, 155, 170, 120);
			dl->AddRect(a, b, c);
			dl->AddLine(a, b, c);
			dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, a.y), c);
			return;
		}
		const bool paper = (w.background & 0xFF) != 0;
		const float side = std::min(b.x - a.x, b.y - a.y);
		const ImVec2 o((a.x + b.x - side) * 0.5f, (a.y + b.y - side) * 0.5f);
		if (paper)
			dl->AddRectFilled(o, ImVec2(o.x + side, o.y + side), to_imgui(w.background));
		const float margin = paper ? 4.0f : 0.0f, m = side / (s.size + 2.0f * margin);	// 4 modules, as the standard asks
		if (m < 0.2f)
			return;
		const ImU32 ink = to_imgui(w.color);
		for (const QrShape::Run& r : s.runs)
			dl->AddRectFilled(ImVec2(o.x + (margin + r.x) * m, o.y + (margin + r.y) * m), ImVec2(o.x + (margin + r.x + r.w) * m, o.y + (margin + r.y + r.h) * m), ink);
	}

	void Renderer::draw_qr_square(ImDrawList* dl, const std::string& text, const ImVec2& o, float side, ImU32 ink, ImU32 paper)
	{
		const QrShape& s = qr_shape(text, 1);
		dl->AddRectFilled(o, ImVec2(o.x + side, o.y + side), paper, side * 0.04f);
		if (!s.size)
			return;
		const float margin = 4.0f, m = side / (s.size + 2.0f * margin);
		if (m < 0.2f)
			return;
		for (const QrShape::Run& r : s.runs)
			dl->AddRectFilled(ImVec2(o.x + (margin + r.x) * m, o.y + (margin + r.y) * m), ImVec2(o.x + (margin + r.x + r.w) * m, o.y + (margin + r.y + r.h) * m), ink);
	}

	// The question, a bar for each answer with its number, the number of answers, and the QR code of the page on the right
	void Renderer::draw_poll(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::PollWidget& w)
	{
		ImFont* font = _fonts.text;
		if (!font)
			return;
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 8.0f || H < 8.0f)
			return;
		const ImU32 ink = to_imgui(w.color), accent = to_imgui(w.accent);
		const ImU32 track = (accent & ~IM_COL32_A_MASK) | (ImU32)40 << IM_COL32_A_SHIFT;
		auto text = [&](const std::string& t, ImVec2 at, float px, float room, ImU32 col, float align) {
			px = std::min(px, max_glyph_px);
			if (px < 2.0f || t.empty())
				return;
			const float width = font->CalcTextSizeA(px, FLT_MAX, 0.0f, t.c_str()).x;
			if (width > room)
				px *= room / width;							// shrunk rather than cut
			const float x = at.x + (room - std::min(width, room)) * align;
			dl->AddText(font, px, ImVec2(x, at.y), col, t.c_str());
		};
		float right = b.x;
		if (w.show_qr)
		{
			const float side = std::min(H * 0.78f, W * 0.32f);
			const ImVec2 o(b.x - side, a.y + (H - side * 1.12f) * 0.5f);
			const std::string address = vote_address ? vote_address() : std::string();
			draw_qr_square(dl, address.empty() ? std::string("evisto") : address, o, side, IM_COL32(0, 0, 0, 255), IM_COL32_WHITE);
			text(address, ImVec2(o.x, o.y + side * 1.03f), side * 0.08f, side, ink, 0.5f);
			right = o.x - W * 0.04f;
		}
		const float width = right - a.x;
		float y = a.y;
		const float question_h = w.question.empty() ? 0.0f : H * 0.16f;
		if (question_h > 0.0f)
			text(w.question, ImVec2(a.x, y), question_h * 0.62f, width, ink, 0.0f), y += question_h;
		const int n = std::max<int>(1, (int)w.options.size());
		const float footer = H * 0.1f, row = (b.y - y - footer) / n;
		const int total = w.total();
		const int most = std::max(1, w.counts.empty() ? 0 : *std::max_element(w.counts.begin(), w.counts.end()));
		for (int i = 0; i < (int)w.options.size(); i++)
		{
			const float top = y + row * i;
			const float label = std::min(row * 0.4f, H * 0.08f);
			text(w.options[i], ImVec2(a.x, top + row * 0.04f), label, width * 0.98f, ink, 0.0f);
			const float bar_top = top + row * 0.08f + label * 1.05f, bar_h = std::min(row * 0.38f, label * 1.1f);
			dl->AddRectFilled(ImVec2(a.x, bar_top), ImVec2(a.x + width, bar_top + bar_h), track, bar_h * 0.3f);
			if (w.hide_results)
				continue;
			const int c = i < (int)w.counts.size() ? w.counts[i] : 0;
			if (c > 0)
				dl->AddRectFilled(ImVec2(a.x, bar_top), ImVec2(a.x + width * c / most, bar_top + bar_h), accent, bar_h * 0.3f);
			char figure[32];
			std::snprintf(figure, sizeof(figure), "%d%%", total ? (int)std::lround(100.0 * c / total) : 0);
			text(figure, ImVec2(a.x, bar_top + bar_h * 0.1f), bar_h * 0.8f, width - bar_h * 0.3f, ink, 1.0f);
		}
		char count[64];
		std::snprintf(count, sizeof(count), votes_format.c_str(), total);
		text(count, ImVec2(a.x, b.y - footer * 0.85f), footer * 0.6f, width, (ink & ~IM_COL32_A_MASK) | (ImU32)170 << IM_COL32_A_SHIFT, 0.0f);
	}

	// The picture covers the frame, cropped on its longer side; a card with the sign of a camera while there is none
	void Renderer::draw_camera(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::CameraWidget& w)
	{
		const CameraView v = camera_view ? camera_view(w) : CameraView();
		ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float side = std::min(b.x - a.x, b.y - a.y);
		const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
		if (w.circle)
			a = ImVec2(c.x - side * 0.5f, c.y - side * 0.5f), b = ImVec2(c.x + side * 0.5f, c.y + side * 0.5f);
		const float r = w.circle ? side * 0.5f : std::min(w.radius * cam.scale(), side * 0.5f);
		if (v.texture && v.width > 0 && v.height > 0)
		{
			const float frame = (b.x - a.x) / std::max(b.y - a.y, 1e-3f), picture = (float)v.width / v.height;
			float u = 0.5f / w.zoom, t = 0.5f / w.zoom;			// half of the part shown
			if (frame > picture)
				t *= picture / frame;
			else
				u *= frame / picture;
			const bool mirror = w.mirror && w.slide.empty();	// a slide reads the right way round
			if (v.flipped)
				t = -t;
			dl->AddImageRounded(ImTextureRef((ImTextureID)v.texture), a, b, ImVec2(0.5f + (mirror ? u : -u), 0.5f - t), ImVec2(0.5f + (mirror ? -u : u), 0.5f + t), IM_COL32_WHITE, r);
		}
		else
		{
			const ImU32 ink = _light ? IM_COL32(60, 66, 80, 255) : IM_COL32(200, 205, 218, 255);
			dl->AddRectFilled(a, b, _light ? IM_COL32(222, 226, 234, 255) : IM_COL32(34, 38, 48, 255), r);
			if (side > 24.0f)
			{
				const float s = side * 0.09f, y = c.y - side * 0.08f;
				dl->AddRectFilled(ImVec2(c.x - s * 1.5f, y - s), ImVec2(c.x + s * 0.7f, y + s), ink, s * 0.3f);
				dl->AddTriangleFilled(ImVec2(c.x + s * 0.9f, y), ImVec2(c.x + s * 1.7f, y - s * 0.7f), ImVec2(c.x + s * 1.7f, y + s * 0.7f), ink);
				const float px = side * 0.055f;
				if (px >= 5.0f && !v.message.empty() && _fonts.text)
				{
					const float wrap = (b.x - a.x) * 0.8f;
					const ImVec2 size = _fonts.text->CalcTextSizeA(px, FLT_MAX, wrap, v.message.c_str());
					dl->AddText(_fonts.text, px, ImVec2(c.x - size.x * 0.5f, c.y + side * 0.08f), ink, v.message.c_str(), nullptr, wrap);
				}
			}
		}
		const float border = w.border * cam.scale();
		if (border >= 0.5f)
			dl->AddRect(ImVec2(a.x + border * 0.5f, a.y + border * 0.5f), ImVec2(b.x - border * 0.5f, b.y - border * 0.5f), to_imgui(w.border_color),
				std::max(r - border * 0.5f, 0.0f), 0, border);
	}

	// A video: its current frame fitted in the frame; a sound, or a video not loaded yet: a card with a note or a play
	// sign and the name of the file. A thin bar shows the progress; a play sign shows a video paused.
	void Renderer::draw_media(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::MediaWidget& m)
	{
		const MediaView v = media_view ? media_view(m) : MediaView();
		const ImVec2 fa = cam.to_screen(lo), fb = cam.to_screen(hi);
		ImVec2 a = fa, b = fb;
		float inset = 0.0f;							// the bar stays inside the rounded corners of the card
		const ImU32 ink = _light ? IM_COL32(60, 66, 80, 255) : IM_COL32(200, 205, 218, 255);
		if (v.texture && v.width > 0 && v.height > 0)
		{
			// the picture keeps its proportions, centred in the frame
			const float aspect = (float)v.width / (float)v.height, fw = fb.x - fa.x, fh = fb.y - fa.y;
			const ImVec2 size = fw / std::max(fh, 1e-3f) > aspect ? ImVec2(fh * aspect, fh) : ImVec2(fw, fw / aspect);
			const ImVec2 c((fa.x + fb.x) * 0.5f, (fa.y + fb.y) * 0.5f);
			a = ImVec2(c.x - size.x * 0.5f, c.y - size.y * 0.5f), b = ImVec2(c.x + size.x * 0.5f, c.y + size.y * 0.5f);
			dl->AddImage(ImTextureRef((ImTextureID)v.texture), a, b);
		}
		else
		{
			const float r = std::min(fb.x - fa.x, fb.y - fa.y);
			inset = r * 0.05f;
			dl->AddRectFilled(fa, fb, _light ? IM_COL32(222, 226, 234, 255) : IM_COL32(34, 38, 48, 255), r * 0.05f);
			if (r > 24.0f && _fonts.text)
			{
				const bool bad = v.failed || m.file.empty();
				const char* sign = bad ? "!" : "\xE2\x99\xAA";	// note
				const float s = r * 0.35f;
				const ImVec2 ts = _fonts.text->CalcTextSizeA(s, FLT_MAX, 0.0f, sign);
				const ImVec2 c((fa.x + fb.x) * 0.5f, (fa.y + fb.y) * 0.5f);
				dl->AddText(_fonts.text, s, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.6f), bad ? IM_COL32(235, 105, 95, 255) : ink, sign);
				const std::string name = m.file.substr(m.file.find_last_of("/\\") + 1);
				const float ns = r * 0.08f;
				if (ns >= 5.0f && !name.empty())
				{
					const ImVec2 nsz = _fonts.text->CalcTextSizeA(ns, FLT_MAX, 0.0f, name.c_str());
					const ImVec4 clip(fa.x, fa.y, fb.x, fb.y);
					dl->AddText(_fonts.text, ns, ImVec2(c.x - nsz.x * 0.5f, c.y + s * 0.45f), ink, name.c_str(), nullptr, 0.0f, &clip);
				}
			}
		}
		const float h = b.y - a.y, bar = std::max(h * 0.012f, 2.0f);
		if (v.progress >= 0.0f && h > 30.0f)
		{
			const float x0 = a.x + inset, x1 = b.x - inset, y1 = b.y - inset * 0.5f;
			dl->AddRectFilled(ImVec2(x0, y1 - bar), ImVec2(x1, y1), IM_COL32(0, 0, 0, 110));
			dl->AddRectFilled(ImVec2(x0, y1 - bar), ImVec2(x0 + (x1 - x0) * std::clamp(v.progress, 0.0f, 1.0f), y1), IM_COL32(90, 160, 255, 230));
		}
		if (v.texture && !v.playing && h > 40.0f)
		{
			// paused: a play sign in a disc
			const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
			const float rr = std::min(b.x - a.x, h) * 0.09f;
			dl->AddCircleFilled(c, rr, IM_COL32(0, 0, 0, 120));
			dl->AddTriangleFilled(ImVec2(c.x - rr * 0.35f, c.y - rr * 0.5f), ImVec2(c.x - rr * 0.35f, c.y + rr * 0.5f), ImVec2(c.x + rr * 0.55f, c.y),
				IM_COL32(255, 255, 255, 220));
		}
	}

	void Renderer::draw_shape(ImDrawList* dl, const Camera& cam, const model::ShapeWidget& s, const ImVec2& lo, const ImVec2& hi)
	{
		draw_shape(dl, s, cam.to_screen(lo), cam.to_screen(hi), cam.scale());
		if (s.text.empty() || !s.is_closed() || s.text_size <= 0.0f || !_fonts.text)
			return;
		std::string filled;
		const std::string written = i18n::local(s.text);
		const char* text = fill_text && fill_text(written, filled) ? filled.c_str() : written.c_str();
		// centred in its box; a text too high starts at the top of the frame and is cut at its bottom
		const ImVec4 box = shape_text_box(s);
		const float w = hi.x - lo.x, h = hi.y - lo.y, left = lo.x + box.x * w, right = lo.x + box.z * w;
		float size = s.text_size;
		float height = _fonts.text->CalcTextSizeA(size, FLT_MAX, right - left, text).y * line_spacing;
		while (s.text[0] == '@' && height > (box.w - box.y) * h && size > s.text_size * 0.5f)
			size *= 0.93f, height = _fonts.text->CalcTextSizeA(size, FLT_MAX, right - left, text).y * line_spacing;
		const float top = std::max(lo.y + (box.y + box.w) * 0.5f * h - height * 0.5f, lo.y);
		draw_lines(dl, cam, _fonts.text, size, ImVec2(left, top), ImVec2(right, hi.y), themed(s.text_color, default_text, light_text),
			text, true, 1);
	}

	static void fill_shape_contours(ImDrawList* dl, const std::vector<std::vector<ImVec2>>& contours, ImU32 color, bool smooth_edge)
	{
		if (contours.size() == 1)
		{
			fill_path(dl, contours.front(), color, smooth_edge);
			return;
		}
		// Holes are reached by a cut which takes no room.
		drawing::Path path;
		path.even_odd = true;
		for (const auto& contour : contours)
		{
			path.contours.emplace_back();
			for (const ImVec2& point : contour)
				path.contours.back().points.push_back({ point.x, point.y });
		}
		for (const drawing::Outline& outline : drawing::outlines(path))
		{
			std::vector<ImVec2> points;
			for (const drawing::Vec& point : outline.points)
				points.emplace_back((float)point.x, (float)point.y);
			fill_path(dl, std::move(points), color, false);
		}
	}

	void Renderer::draw_shape(ImDrawList* dl, const model::ShapeWidget& s, const ImVec2& a, const ImVec2& b, float scale)
	{
		using Kind = model::ShapeWidget::Kind;
		const float width = s.stroke_width * scale;
		const ImU32 fill = to_imgui(s.fill), stroke = to_imgui(s.stroke);
		const bool has_fill = (s.fill & 0xFF) != 0, has_stroke = width >= 0.3f && (s.stroke & 0xFF) != 0;
		const float w = std::max(width, 1.0f);		// thinner strokes are drawn one pixel wide
		auto outline = [&] {
			// the stroke stays inside the frame
			const float h = has_stroke ? std::min(w, std::min(b.x - a.x, b.y - a.y)) * 0.5f : 0.0f;
			const std::vector<Outline> outlines = shape_outlines(s, ImVec2(a.x + h, a.y + h), ImVec2(b.x - h, b.y - h), scale);
			if (has_fill && !outlines.empty() && outlines.front().closed)
			{
				const bool smooth_edge = !has_stroke || s.dash != model::ShapeWidget::Dash::Solid;
				if (outlines.size() == 1 || !outlines[1].closed)
					fill_path(dl, outlines.front().points, fill, smooth_edge);
				else
					fill_shape_contours(dl, { outlines[0].points, outlines[1].points }, fill, smooth_edge);
			}
			if (has_stroke)
				for (const Outline& o : outlines)
					stroke_path(dl, o.points, o.closed, stroke, w, s.dash);
		};
		const bool solid = s.dash == model::ShapeWidget::Dash::Solid;
		switch (s.kind)
		{
		case Kind::Rectangle:
		{
			if (!solid)
			{
				outline();
				break;
			}
			const float rounding = s.radius * scale;
			if (has_fill)
				dl->AddRectFilled(a, b, fill, rounding);
			if (has_stroke)
			{
				// the outline stays inside the frame
				const float h = w * 0.5f;
				dl->AddRect(ImVec2(a.x + h, a.y + h), ImVec2(b.x - h, b.y - h), stroke, std::max(rounding - h, 0.0f), 0, w);
			}
			break;
		}
		case Kind::Ellipse:
		{
			if (!solid)
			{
				outline();
				break;
			}
			const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), r((b.x - a.x) * 0.5f, (b.y - a.y) * 0.5f);
			const int segments = circle_segments(std::max(r.x, r.y));
			if (has_fill)
				dl->AddEllipseFilled(c, r, fill, 0.0f, segments);
			if (has_stroke)
				dl->AddEllipse(c, ImVec2(std::max(r.x - w * 0.5f, 0.5f), std::max(r.y - w * 0.5f, 0.5f)), stroke, 0.0f, segments, w);
			break;
		}
		case Kind::Line:
		case Kind::Arrow:
		case Kind::DoubleArrow:
		{
			const float y = (a.y + b.y) * 0.5f;
			stroke_with_heads(dl, { ImVec2(a.x, y), ImVec2(b.x, y) }, s, (s.stroke & 0xFF) ? stroke : fill, w);
			break;
		}
		case Kind::Connector:
		case Kind::Freehand:
		{
			if (s.points.size() < 2)
				break;
			std::vector<ImVec2> pts(s.points.size());
			for (size_t i = 0; i < pts.size(); i++)
				pts[i] = ImVec2(a.x + (b.x - a.x) * s.points[i].x, a.y + (b.y - a.y) * s.points[i].y);
			if (!s.is_closed())
			{
				if (has_stroke)
					stroke_with_heads(dl, s.smooth ? smoothed(pts, false) : pts, s, stroke, w);
				break;
			}
			const std::vector<std::vector<ImVec2>> contours = split_contours(pts, s.breaks, s.smooth);
			if (has_fill)
				fill_shape_contours(dl, contours, fill, !has_stroke);
			if (has_stroke)
				for (const auto& c : contours)
					stroke_path(dl, c, true, stroke, w, s.dash);
			break;
		}
		default:
			outline();
			break;
		}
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
						draw_text(dl, font, px, pos, col, ls, le, clip);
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

	// Picture of a Markdown text, looked for in the folder of the presentation; never from the network
	static ImTextureID markdown_image(const char* url, ImVec2* size, void* user)
	{
		const MarkdownImages& m = *(const MarkdownImages*)user;
		if (m.presentation->folder().empty() || std::strstr(url, "://"))
			return 0;
		const Texture& tex = m.textures->get(m.presentation->path_of(url));
		if (!tex.valid())
			return 0;
		*size = ImVec2((float)tex.width, (float)tex.height);
		return (ImTextureID)tex.id;
	}

	void Renderer::draw_markdown(ImDrawList* dl, const Camera& cam, const model::TextWidget& t, const ImVec2& lo, const ImVec2& hi,
		const model::Presentation& p, Textures& textures)
	{
		if (t.markdown.empty() || t.size <= 0.0f)
			return;
		Markdown& m = _markdown[&t];
		std::string filled;
		// "@KEY" alone is a translated text, which may still hold {{names}}
		const std::string written = i18n::local(t.markdown);
		const std::string& source = fill_text && fill_text(written, filled) ? filled : written;
		if (m.parts.empty() || m.text != source)
		{
			for (auto& part : m.parts)
				if (part.doc)
					ImGuiMd::DestroyDocument(part.doc);
			m.parts.clear();
			m.text = source;
			for (const auto& piece : split_formulas(m.text))
			{
				Markdown::Part part;
				if (piece.formula)
					part.formula = piece.text;
				else
				{
					part.doc = ImGuiMd::CreateDocument();
					ImGuiMd::SetText(part.doc, piece.text.data(), piece.text.data() + piece.text.size());
				}
				m.parts.push_back(part);
			}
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
		config.MathCallback = markdown_math;
		MarkdownImages images{ &p, &textures };
		config.ImageCallback = markdown_image;
		config.UserData = &images;
		if (TextTrace::current())
			config.TextCallback = [](const char* b, const char* e, ImFont* font, float px, ImVec2 pos, const ImVec4& clip, void*) { trace_text(font, px, pos, b, e, clip); };

		ImGuiMdCanvas canvas;
		canvas.DrawList = dl;
		canvas.Origin = cam.to_screen(lo);
		canvas.Width = hi.x - lo.x;
		canvas.FontSize = t.size;
		// a translation too long for its frame is written smaller: measured once by passes which show nothing
		if (t.markdown[0] == '@' && (m.fitted.first != source || m.fitted.second.x != hi.x - lo.x || m.fitted.second.y != hi.y - lo.y))
		{
			m.fitted = { source, ImVec2(hi.x - lo.x, hi.y - lo.y) };
			m.fit = 1.0f;
			auto trace = config.TextCallback;
			config.TextCallback = nullptr;
			dl->PushClipRect(ImVec2(0.0f, 0.0f), ImVec2(0.0f, 0.0f), false);
			for (int pass = 0; pass < 6; pass++)
			{
				canvas.FontSize = t.size * m.fit;
				float height = 0.0f;
				for (const auto& part : m.parts)
					height += part.doc ? ImGuiMd::RenderCanvas(part.doc, config, canvas) : equation_size(part.formula, t.size * m.fit).y * 1.06f;
				if (height <= (hi.y - lo.y) * 1.04f || m.fit <= 0.5f)
					break;
				m.fit = std::max(0.5f, m.fit * std::max(0.85f, std::sqrt((hi.y - lo.y) / height)));
			}
			dl->PopClipRect();
			config.TextCallback = trace;
		}
		const float font_size = t.size * (t.markdown[0] == '@' ? m.fit : 1.0f);
		canvas.FontSize = font_size;
		canvas.Zoom = cam.scale();
		canvas.TextColor = text_color;
		// the frame clips the text, with some room on the sides for the glyphs which overhang their advance
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float side = std::max(2.0f, t.size * cam.scale() * 0.15f);
		dl->PushClipRect(ImVec2(a.x - side, a.y), ImVec2(b.x + side, b.y), true);
		// the texts and the formulas one under the other
		for (const auto& part : m.parts)
		{
			if (part.doc)
			{
				canvas.Origin.y += ImGuiMd::RenderCanvas(part.doc, config, canvas) * cam.scale();
				continue;
			}
			const float px = font_size * cam.scale(), width = canvas.Width * cam.scale();
			const ImVec2 size = equation_size(part.formula, px);
			const float fit = std::min(1.0f, width / std::max(size.x, 1.0f)), w = size.x * fit, h = size.y * fit + px * 0.5f;
			const float left = canvas.Origin.x + (width - w) * 0.5f * (float)(int)t.align;
			// the rectangle leaves the margin which draw_equation keeps around a formula
			draw_equation(dl, part.formula, ImVec2(left - w * 0.03f, canvas.Origin.y), ImVec2(left + w * 1.03f, canvas.Origin.y + h * 1.06f), px * fit, text_color);
			canvas.Origin.y += h * 1.06f;
		}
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
						draw_text(dl, font, px, at, col, text + pos, text + end, clip);
					pos = end;
				}
			}
			ls = le + 1;
		}
	}

	// The cropped image is fitted into the frame (aspect kept), its corners moved by the perspective offsets, then rotated
	// around the centre of the frame
	const drawing::Drawing* Renderer::drawing(const std::string& path)
	{
		const auto it = _drawings.find(path);
		if (it != _drawings.end())
			return it->second.get();
		auto d = std::make_unique<drawing::Drawing>();
		std::string error;
		if (!drawing::load(path, *d, error))
		{
			Logger::error("Drawing " + path + ": " + error);
			d.reset();
		}
		return (_drawings[path] = std::move(d)).get();
	}

	static std::string format_key(const data::Format& f)
	{
		return std::string("|") + f.separator + f.decimal + std::to_string(f.header) + '|' + std::to_string(f.units) + '|' + std::to_string(f.day_first) + '|' + f.types;
	}

	const data::Table* Renderer::table(const std::string& path, const data::Format& f)
	{
		const std::string key = path + format_key(f);
		auto it = _tables.find(key);
		if (it != _tables.end())
			return it->second.get();
		auto t = std::make_unique<data::Table>();
		std::string error;
		if (!data::load(path, f, *t, error))
		{
			Logger::error("Data " + path + ": " + error);
			t.reset();
		}
		return (_tables[key] = std::move(t)).get();
	}

	const data::Table* Renderer::table_of(const model::DataWidget& w, const model::Presentation& p)
	{
		const data::Table* source = source_table(w, p);
		if (!source || (w.join.empty() && w.computed.empty() && w.filter.empty() && w.summary.empty()))
			return source;
		const std::string key = (w.text.empty() ? p.path_of(w.file) + w.file : w.text) + format_key(w.format) + '\x1f' + w.join + '\x1f' + w.computed + '\x1f' + w.filter + '\x1f' + w.summary;
		auto it = _tables.find(key);
		if (it != _tables.end())
			return it->second.get();
		auto t = std::make_unique<data::Table>(*source);
		// only a file of the presentation can be joined
		if (data::Join keys; data::parse_join(w.join, keys) && keys.file.find("..") == std::string::npos && keys.file.find(':') == std::string::npos
			&& keys.file.front() != '/' && keys.file.front() != '\\')
		{
			if (const data::Table* other = table(p.path_of(keys.file), data::Format{}))
				data::join(*t, *other, keys);
			else
				t->warning = keys.file;
		}
		else if (!w.join.empty())
			t->warning = w.join;
		data::derive(*t, w.computed, w.filter);
		data::summarize(*t, w.summary);
		return (_tables[key] = std::move(t)).get();
	}

	const data::Table* Renderer::source_table(const model::DataWidget& w, const model::Presentation& p)
	{
		// a table filled by a database connection
		if (w.text.empty() && w.file.rfind(data::live::prefix, 0) == 0)
		{
			const std::string* csv = data::live::find(w.file.substr(std::string(data::live::prefix).size()));
			if (!csv)
				return nullptr;
			const std::string key = "live\x1f" + w.file;
			auto it = _tables.find(key);
			if (it != _tables.end())
				return it->second.get();
			auto t = std::make_unique<data::Table>();
			data::Format format;
			format.separator = ';', format.decimal = '.', format.header = 1, format.units = 0;
			std::string error;
			if (!data::read(*csv, format, *t, error))
				t.reset();				// no row yet
			return (_tables[key] = std::move(t)).get();
		}
		if (w.text.empty())
			return w.file.empty() ? nullptr : table(p.path_of(w.file), w.format);
		const std::string key = w.text + format_key(w.format);
		auto it = _tables.find(key);
		if (it != _tables.end())
			return it->second.get();
		auto t = std::make_unique<data::Table>();
		std::string error;
		if (!data::read(w.text, w.format, *t, error))
		{
			Logger::error("Data of a widget: " + error);
			t.reset();
		}
		return (_tables[key] = std::move(t)).get();
	}

	void Renderer::data_picture(ImDrawList* dl, const model::DataWidget& w, const model::Presentation& p, float scale, float margin)
	{
		if (const data::Table* t = table_of(w, p))
			draw_data(dl, _fonts.text, w, *t, ImVec2(margin, margin), ImVec2(margin + w.frame.w * scale, margin + w.frame.h * scale), scale, themed(w.color, default_text, light_text), _light);
	}

	void Renderer::draw_data_widget(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::DataWidget& w,
		const model::Presentation& p)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const data::Table* t = table_of(w, p);
		if (t)
		{
			draw_data(dl, _fonts.text, w, *t, a, b, cam.scale(), themed(w.color, default_text, light_text), _light);
			return;
		}
		const ImU32 c = IM_COL32(150, 155, 170, 120);
		dl->AddRect(a, b, c);
		dl->AddLine(a, b, c);
		dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, a.y), c);
	}

	// Part of a path at the scale of the screen: the points too close to the previous one are dropped. Long paths are drawn in
	// pieces, the indices of a draw command being 16 bits wide.
	static void stroke_contour(ImDrawList* dl, const std::vector<ImVec2>& points, bool closed, ImU32 color, float width, bool dashed)
	{
		static constexpr size_t piece = 4000;
		if (dashed || points.size() <= piece)
			return stroke_path(dl, points, closed, color, width, dashed ? model::ShapeWidget::Dash::Dashed : model::ShapeWidget::Dash::Solid);
		for (size_t i = 0; i + 1 < points.size(); i += piece - 1)
		{
			std::vector<ImVec2> part(points.begin() + i, points.begin() + std::min(i + piece, points.size()));
			if (closed && i + piece >= points.size())
				part.push_back(points[0]);
			stroke_path(dl, part, false, color, width);
		}
	}

	void Renderer::draw_drawing(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::DrawingWidget& w,
		const model::Presentation& p)
	{
		draw_drawing_in(dl, cam, lo, hi, w, w.file.empty() ? nullptr : drawing(p.path_of(w.file)));
	}

	void Renderer::preview_drawing(ImDrawList* dl, const std::string& path, const ImVec2& a, const ImVec2& b, uint32_t tint)
	{
		Camera cam;										// world = screen: no viewport, centre 0 0, scale 1
		cam.set(View{});
		model::DrawingWidget w;
		w.tint = tint;
		draw_drawing_in(dl, cam, a, b, w, drawing(path));
	}

	void Renderer::draw_drawing_in(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::DrawingWidget& w,
		const drawing::Drawing* d)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		if (!d)
		{
			const ImU32 c = IM_COL32(150, 155, 170, 120);
			dl->AddRect(a, b, c);
			dl->AddLine(a, b, c);
			dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, a.y), c);
			return;
		}
		const double k = std::min((b.x - a.x) / d->width, (b.y - a.y) / d->height);
		const double ox = (a.x + b.x - d->width * k) * 0.5, oy = (a.y + b.y - d->height * k) * 0.5;
		auto place = [&](double x, double y) { return ImVec2((float)(ox + x * k), (float)(oy + y * k)); };
		if (w.background & 0xFF)
			dl->AddRectFilled(place(0.0, 0.0), place(d->width, d->height), to_imgui(w.background));
		auto shown = [&](uint32_t c) {
			if (w.tint & 0xFF)
				return (themed(w.tint, 0xFFFFFFFF, 0x1E2230FF) & ~IM_COL32_A_MASK) | (ImU32)((c & 0xFF) * (w.tint & 0xFF) / 255) << IM_COL32_A_SHIFT;
			// white of a technical drawing: the colour opposed to the background
			return d->technical && c >> 8 == 0xFFFFFF ? themed(c, 0xFFFFFFFF, 0x1E2230FF) : to_imgui(c);
		};
		const ImVec2 clip0 = dl->GetClipRectMin(), clip1 = dl->GetClipRectMax();
		const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
		std::vector<ImVec2> points;
		for (const drawing::Item& item : d->items)
		{
			if (item.is_label)
			{
				const drawing::Label& l = item.label;
				const float px = (float)(l.size * k);
				if (px < 2.0f)
					continue;
				const float glyph = std::min(px, max_glyph_px), f = px / glyph;
				const ImVec2 at = place(l.position.x, l.position.y);
				const float width = _fonts.text->CalcTextSizeA(glyph, FLT_MAX, 0.0f, l.text.c_str()).x;
				const ImVec2 pos(at.x - width * l.anchor * 0.5f, at.y - _fonts.text->GetFontBaked(glyph)->Ascent);
				const int first = dl->VtxBuffer.Size;
				dl->PushClipRect(ImVec2(-1e7f, -1e7f), ImVec2(1e7f, 1e7f), false);
				dl->AddText(_fonts.text, glyph, pos, shown(l.color), l.text.c_str());
				trace_text(_fonts.text, glyph, pos, l.text.c_str(), l.text.c_str() + l.text.size(), dl->_CmdHeader.ClipRect);
				dl->PopClipRect();
				for (int i = first; i < dl->VtxBuffer.Size && f != 1.0f; i++)
				{
					ImVec2& v = dl->VtxBuffer[i].pos;
					v = ImVec2(at.x + (v.x - at.x) * f, at.y + (v.y - at.y) * f);
				}
				if (l.angle != 0.0)
					turn_vertices(dl, first, at, (float)l.angle * pi / 180.0f);
				continue;
			}
			const drawing::Path& path = item.path;
			const float width = (path.stroke & 0xFF) == 0 ? 0.0f : path.width > 0.0 ? (float)(path.width * k) : w.line_width * cam.scale();
			const ImVec2 pa = place(path.lo.x, path.lo.y), pb = place(path.hi.x, path.hi.y);
			const float margin = width * 0.5f + 1.0f;
			if (pb.x + margin < clip0.x || pb.y + margin < clip0.y || pa.x - margin > clip1.x || pa.y - margin > clip1.y)
				continue;
			for (size_t i = 0; i < path.triangles.size();)
			{
				const int n = (int)std::min<size_t>(path.triangles.size() - i, 30000);
				dl->PrimReserve(n, n);
				const unsigned base = dl->_VtxCurrentIdx;
				for (int j = 0; j < n; j++, i++)
				{
					const drawing::Vertex& v = path.triangles[i];
					dl->PrimWriteVtx(place(v.x, v.y), uv, shown(v.color));
					dl->PrimWriteIdx((ImDrawIdx)(base + j));
				}
			}
			// the edge of the fill is softened by a thin line of its colour, unless a stroke covers it
			const bool soften = !path.triangles.empty() && width < 1.5f && (path.fill.color & 0xFF) > 250;
			if (width <= 0.0f && !soften)
				continue;
			for (const drawing::Contour& c : path.contours)
			{
				points.clear();
				for (size_t i = 0; i < c.points.size(); i++)
				{
					const ImVec2 q = place(c.points[i].x, c.points[i].y);
					if (points.empty() || i + 1 == c.points.size() || std::hypot(q.x - points.back().x, q.y - points.back().y) > 0.7f)
						points.push_back(q);
				}
				if (soften && path.fill.kind == drawing::Paint::Kind::Solid)
					stroke_contour(dl, points, true, shown(path.fill.color), 1.0f, false);
				else if (soften)
					for (size_t i = 0; i < points.size(); i++)
					{
						const ImVec2 q = points[i], r = points[(i + 1) % points.size()];
						dl->AddLine(q, r, shown(path.fill.at({ ((q.x + r.x) * 0.5 - ox) / k, ((q.y + r.y) * 0.5 - oy) / k })), 1.0f);
					}
				if (width <= 0.0f)
					continue;
				// a line thinner than a pixel fades
				ImU32 color = shown(path.stroke);
				if (width < 1.0f)
					color = (color & ~IM_COL32_A_MASK) | (ImU32)((color >> IM_COL32_A_SHIFT & 0xFF) * std::max(width, 0.3f)) << IM_COL32_A_SHIFT;
				stroke_contour(dl, points, c.closed, color, std::max(width, 1.0f), path.dashed && width > 0.3f);
			}
		}
	}

	namespace
	{
		// The outline of a mask in the unit square of the image, clockwise; `aspect` is its width over its height
		std::vector<ImVec2> mask_outline(model::ImageWidget::Mask mask, float aspect)
		{
			using Mask = model::ImageWidget::Mask;
			constexpr float turn = 6.28318530718f;
			std::vector<ImVec2> points;
			auto around = [&](int count, auto radius) {
				for (int i = 0; i < count; i++)
				{
					const float a = turn * i / count - turn * 0.25f, r = 0.5f * radius(i);
					points.push_back(ImVec2(0.5f + r * std::cos(a), 0.5f + r * std::sin(a)));
				}
			};
			if (mask == Mask::Rounded)
			{
				// corners of the same radius on both axes: an eighth of the smaller side
				const float rx = 0.125f * std::min(1.0f, 1.0f / aspect), ry = 0.125f * std::min(1.0f, aspect);
				const float cx[4] = { 1.0f - rx, 1.0f - rx, rx, rx }, cy[4] = { ry, 1.0f - ry, 1.0f - ry, ry };
				for (int corner = 0; corner < 4; corner++)
					for (int i = 0; i <= 10; i++)
					{
						const float a = turn * (corner - 1 + i / 10.0f) * 0.25f;
						points.push_back(ImVec2(cx[corner] + rx * std::cos(a), cy[corner] + ry * std::sin(a)));
					}
			}
			else if (mask == Mask::Hexagon)
				around(6, [](int) { return 1.0f; });
			else if (mask == Mask::Star)
				around(10, [](int i) { return i % 2 ? 0.42f : 1.0f; });
			else
				around(96, [](int) { return 1.0f; });
			return points;
		}

		// The image cut to a mask: rings from the centre to the outline, so that a perspective bends inside too, then one
		// more which fades out. `at` and `uv` give the screen and texture points of the unit square; no texture: a flat fill.
		template <typename At, typename Uv>
		void draw_mask(ImDrawList* dl, model::ImageWidget::Mask mask, float aspect, const At& at, const Uv& uv, ImU32 color, const ImTextureRef* texture)
		{
			const std::vector<ImVec2> outline = mask_outline(mask, aspect);
			const bool fade = mask == model::ImageWidget::Mask::Fade;
			constexpr int rings = 8;
			const int n = (int)outline.size();
			const ImVec2 white = ImGui::GetDrawListSharedData()->TexUvWhitePixel, centre = at(0.5f, 0.5f);
			if (texture)
				dl->PushTexture(*texture);
			// ring 0 is the centre, ring `rings` the outline, the last one a pixel further, transparent
			dl->PrimReserve((rings + 1) * n * 6, (rings + 2) * n);
			const ImDrawIdx first = (ImDrawIdx)dl->_VtxCurrentIdx;
			for (int ring = 0; ring <= rings + 1; ring++)
			{
				const float f = std::min((float)ring / rings, 1.0f);
				const float solid = !fade ? 1.0f : std::clamp((1.0f - f) * 2.0f, 0.0f, 1.0f);
				const ImU32 a = (ImU32)(((color >> IM_COL32_A_SHIFT) & 0xFF) * (ring > rings ? 0.0f : solid));
				for (const ImVec2& point : outline)
				{
					const float u = 0.5f + (point.x - 0.5f) * f, v = 0.5f + (point.y - 0.5f) * f;
					ImVec2 position = at(u, v);
					if (ring > rings)
					{
						const float dx = position.x - centre.x, dy = position.y - centre.y, length = std::max(std::sqrt(dx * dx + dy * dy), 1.0f);
						position.x += dx / length, position.y += dy / length;
					}
					dl->PrimWriteVtx(position, texture ? uv(u, v) : white, (color & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT));
				}
			}
			for (int ring = 0; ring <= rings; ring++)
				for (int i = 0; i < n; i++)
				{
					const int next = (i + 1) % n;
					const ImDrawIdx a = (ImDrawIdx)(first + ring * n + i), b = (ImDrawIdx)(first + ring * n + next);
					const ImDrawIdx c = (ImDrawIdx)(a + n), d = (ImDrawIdx)(b + n);
					for (const ImDrawIdx index : { a, c, d, a, d, b })
						dl->PrimWriteIdx(index);
				}
			if (texture)
				dl->PopTexture();
		}
	}

	void Renderer::draw_image(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::ImageWidget& img,
		const model::Presentation& p, Textures& textures)
	{
		const Texture tex = image_texture(p, textures, img.file);
		const ImVec2 fs(hi.x - lo.x, hi.y - lo.y);
		if (!tex.valid())
		{
			// placeholder: the frame, crossed
			const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
			const ImU32 c = IM_COL32(150, 155, 170, 120);
			dl->AddRect(a, b, c);
			if (!tex.waiting)
			{
				dl->AddLine(a, b, c);
				dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, a.y), c);
			}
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

		const int alpha = (int)(img.opacity * 255.0f + 0.5f);
		auto faded = [&](ImU32 color) { return (color & ~IM_COL32_A_MASK) | ((((color >> IM_COL32_A_SHIFT) & 0xFF) * alpha / 255) << IM_COL32_A_SHIFT); };
		const bool masked = img.mask != model::ImageWidget::Mask::None;
		if (img.background & 0xFF && !masked)
			dl->AddQuadFilled(q[0], q[1], q[2], q[3], faded(to_imgui(img.background)));
		const ImVec2 uv0(img.crop.x, img.crop.y), uv1(img.crop.x + img.crop.w, img.crop.y + img.crop.h);
		const ImU32 tint = faded(IM_COL32_WHITE);
		if (!distorted && !masked)
		{
			dl->AddImageQuad(tex.ref(), q[0], q[1], q[2], q[3], uv0, ImVec2(uv1.x, uv0.y), uv1, ImVec2(uv0.x, uv1.y), tint);
			return;
		}
		// distorted: a grid of small quads, positions interpolated between the four corners (no seam on a diagonal)
		auto at = [&](float u, float v) {
			return ImVec2((1 - u) * (1 - v) * q[0].x + u * (1 - v) * q[1].x + u * v * q[2].x + (1 - u) * v * q[3].x,
				(1 - u) * (1 - v) * q[0].y + u * (1 - v) * q[1].y + u * v * q[2].y + (1 - u) * v * q[3].y);
		};
		auto uv = [&](float u, float v) { return ImVec2(uv0.x + (uv1.x - uv0.x) * u, uv0.y + (uv1.y - uv0.y) * v); };
		if (masked)
		{
			if (img.background & 0xFF)
				draw_mask(dl, img.mask, size.x / std::max(size.y, 1e-3f), at, uv, faded(to_imgui(img.background)), nullptr);
			const ImTextureRef texture = tex.ref();
			draw_mask(dl, img.mask, size.x / std::max(size.y, 1e-3f), at, uv, tint, &texture);
			return;
		}
		const float step = 1.0f / perspective_grid;
		for (int j = 0; j < perspective_grid; j++)
			for (int i = 0; i < perspective_grid; i++)
			{
				const float u0 = i * step, v0 = j * step, u1 = u0 + step, v1 = v0 + step;
				dl->AddImageQuad(tex.ref(), at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1), uv(u0, v0), uv(u1, v0), uv(u1, v1), uv(u0, v1), tint);
			}
	}
}
