// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Measuring instruments: a dial with a needle, a digital display, a thermometer, a bar graph, a ring, a LED and a multimeter.
// Each one shows the value of a channel; the needles and the bars move towards a new value instead of jumping to it.

#include "view/renderer.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace view
{
	namespace
	{
		constexpr float pi = 3.14159265358979f;
		constexpr float glyph_cap = 512.0f;			// larger text is not baked sharper
		constexpr uint32_t off_led = 0x2A2F3AFFu;

		ImU32 col(uint32_t rgba, float alpha = 1.0f)
		{
			const int a = (int)((rgba & 0xFF) * alpha);
			return IM_COL32((rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF, std::clamp(a, 0, 255));
		}

		std::string number(double v, int decimals)
		{
			char text[64];
			std::snprintf(text, sizeof(text), "%.*f", decimals, v);
			std::string s = text;
			if (s == "-0" || s.rfind("-0.", 0) == 0 && s.find_first_not_of("-0.") == std::string::npos)
				s.erase(0, 1);							// no "-0.0" for a value that rounds to zero
			return s;
		}

		// Value of a tick of the scale, without the decimals it does not need
		std::string tick_text(double v)
		{
			const double r = std::round(v);
			return number(v, std::fabs(v - r) < 1e-9 ? 0 : std::fabs(v * 10 - std::round(v * 10)) < 1e-9 ? 1 : 2);
		}

		// A round step for about `count` intervals between min and max: 1, 2 or 5 times a power of ten
		double nice_step(double range, int count)
		{
			const double raw = std::fabs(range) / std::max(count, 1);
			const double p = std::pow(10.0, std::floor(std::log10(std::max(raw, 1e-12))));
			for (double m : { 1.0, 2.0, 5.0, 10.0 })
				if (raw <= m * p * 1.0001)
					return m * p;
			return 10.0 * p;
		}
	}

	// A text of `px` pixels, shrunk to fit `room`, placed by its centre (align 0.5) or its left edge (0) at `at`
	void Renderer::instrument_text(ImDrawList* dl, const std::string& text, ImVec2 at, float px, float room, ImU32 color, float align_x, float align_y)
	{
		ImFont* font = _fonts.text;
		if (!font || text.empty())
			return;
		px = std::min(px, glyph_cap);
		if (px < 2.0f)
			return;
		ImVec2 size = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text.c_str());
		if (room > 0.0f && size.x > room)
		{
			px *= room / size.x;
			if (px < 2.0f)
				return;
			size = font->CalcTextSizeA(px, FLT_MAX, 0.0f, text.c_str());
		}
		dl->AddText(font, px, ImVec2(at.x - size.x * align_x, at.y - size.y * align_y), color, text.c_str());
	}

	void Renderer::draw_instrument(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::InstrumentWidget& w)
	{
		using Kind = model::InstrumentWidget::Kind;
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 4.0f || H < 4.0f)
			return;

		// the value: the one of the channel, else the fixed one; the needle and the bars move towards it
		double raw = 0.0;
		const bool present = !w.channel.empty() && channel_value && channel_value(w.channel, raw);
		const double target = w.shown(raw, present);
		const auto found = _instrument_eased.find(&w);
		double& eased = found != _instrument_eased.end() ? found->second : (_instrument_eased[&w] = target);
		if (!std::isfinite(eased))
			eased = target;
		else
			eased += (target - eased) * std::min(1.0, (double)ImGui::GetIO().DeltaTime * 8.0);
		if (std::fabs(target - eased) < std::fabs(w.max - w.min) * 1e-4)
			eased = target;
		const double v = eased;
		const double span = w.max - w.min;
		const float t = (float)std::clamp((v - w.min) / span, 0.0, 1.0);

		const ImU32 ink = col(w.color), dim = col(w.color, 0.45f), accent = col(w.zone_color(target));
		const std::string figure = number(target, w.decimals);
		const float rounding = std::min(W, H) * 0.06f;
		if ((w.background & 0xFF) != 0 && w.kind != Kind::Meter)
			dl->AddRectFilled(a, b, col(w.background), rounding);

		// zone of a scale between two values, as fractions of it
		auto zone = [&](double from, double to) { return std::make_pair((float)std::clamp((from - w.min) / span, 0.0, 1.0), (float)std::clamp((to - w.min) / span, 0.0, 1.0)); };
		std::vector<std::tuple<float, float, ImU32>> zones;
		{
			const bool low = w.use_warn && w.use_alarm && w.alarm < w.warn;
			if (w.use_warn)
			{
				const auto [f, g] = low ? zone(w.use_alarm ? w.alarm : w.min, w.warn) : zone(w.warn, w.use_alarm ? w.alarm : w.max);
				zones.push_back({ f, g, col(0xF2A93BFFu) });
			}
			if (w.use_alarm)
			{
				const auto [f, g] = low ? zone(w.min, w.alarm) : zone(w.alarm, w.max);
				zones.push_back({ f, g, col(0xE5484DFFu) });
			}
		}

		switch (w.kind)
		{
		case Kind::Dial:
		case Kind::Ring:
		{
			// an arc of 270 degrees open at the bottom, the minimum at the lower left
			const bool ring = w.kind == Kind::Ring;
			const ImVec2 c((a.x + b.x) * 0.5f, a.y + H * (ring ? 0.5f : 0.54f));
			const float r = std::min(W * 0.5f, H * (ring ? 0.5f : 0.52f)) * 0.86f;
			const float start = pi * 0.75f, sweep = pi * 1.5f;
			auto at = [&](float f, float radius) { const float ang = start + sweep * f; return ImVec2(c.x + std::cos(ang) * radius, c.y + std::sin(ang) * radius); };
			auto arc = [&](float f, float g, float radius, ImU32 color, float thickness) {
				if (g <= f)
					return;
				dl->PathArcTo(c, radius, start + sweep * f, start + sweep * g, std::max(8, (int)((g - f) * 64)));
				dl->PathStroke(color, ImDrawFlags_None, thickness);
			};
			if (ring)
			{
				const float thick = r * 0.2f;
				arc(0.0f, 1.0f, r - thick * 0.5f, col(w.color, 0.12f), thick);
				for (const auto& [f, g, c2] : zones)
					arc(f, g, r + thick * 0.15f, c2, thick * 0.18f);
				arc(0.0f, t, r - thick * 0.5f, accent, thick);
				instrument_text(dl, figure, ImVec2(c.x, c.y), r * 0.5f, r * 1.2f, ink, 0.5f, 0.5f);
				instrument_text(dl, w.unit, ImVec2(c.x, c.y + r * 0.32f), r * 0.2f, r, dim, 0.5f, 0.5f);
				instrument_text(dl, w.label, ImVec2(c.x, c.y + r * 0.78f), r * 0.17f, r * 1.2f, dim, 0.5f, 0.5f);
				break;
			}
			// the zones along the rim, the ticks and their values, then the needle
			for (const auto& [f, g, c2] : zones)
				arc(f, g, r * 0.93f, c2, r * 0.08f);
			arc(0.0f, 1.0f, r, dim, std::max(1.0f, r * 0.015f));
			const double step = nice_step(span, 8), first = std::ceil(w.min / step - 1e-9) * step;
			for (double m = first; m <= w.max + step * 1e-6; m += step)
			{
				const float f = (float)((m - w.min) / span);
				dl->AddLine(at(f, r), at(f, r * 0.86f), ink, std::max(1.0f, r * 0.02f));
				instrument_text(dl, tick_text(m), at(f, r * 0.72f), r * 0.13f, r * 0.4f, ink, 0.5f, 0.5f);
				for (int k = 1; k < 5; k++)
				{
					const float g = (float)((m + step * k / 5.0 - w.min) / span);
					if (g <= 1.0f)
						dl->AddLine(at(g, r), at(g, r * 0.93f), dim, std::max(1.0f, r * 0.01f));
				}
			}
			instrument_text(dl, w.label, ImVec2(c.x, c.y + r * 0.32f), r * 0.14f, r * 0.9f, dim, 0.5f, 0.5f);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(c.x, c.y + r * 0.6f), r * 0.2f, r * 1.0f, accent, 0.5f, 0.5f);
			const ImVec2 tip = at(t, r * 0.9f), tail = at(t, -r * 0.12f);
			dl->AddLine(tail, tip, accent, std::max(1.5f, r * 0.03f));
			dl->AddCircleFilled(c, r * 0.07f, accent);
			dl->AddCircleFilled(c, r * 0.03f, col(w.background & 0xFF ? w.background : 0x1C2230FFu));
			break;
		}
		case Kind::Digital:
		{
			// the figures in the colour of the zone, the unit after them, the label above
			const float label_h = w.label.empty() ? 0.0f : H * 0.22f;
			if (label_h > 0.0f)
				instrument_text(dl, w.label, ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.7f, W * 0.9f, dim, 0.5f, 0.5f);
			// the figures and the unit side by side, centred together
			const float mid = a.y + label_h + (H - label_h) * 0.5f, px = (H - label_h) * 0.72f;
			ImFont* font = _fonts.text;
			if (!font)
				break;
			const float fig_w = font->CalcTextSizeA(std::min(px, glyph_cap), FLT_MAX, 0.0f, figure.c_str()).x * (px / std::min(px, glyph_cap));
			const float unit_w = w.unit.empty() ? 0.0f : font->CalcTextSizeA(std::min(px * 0.4f, glyph_cap), FLT_MAX, 0.0f, w.unit.c_str()).x + px * 0.15f;
			const float k = std::min(1.0f, W * 0.9f / std::max(fig_w + unit_w, 1.0f));
			const float left = a.x + (W - (fig_w + unit_w) * k) * 0.5f;
			instrument_text(dl, figure, ImVec2(left, mid), px * k, 0.0f, accent, 0.0f, 0.5f);
			if (!w.unit.empty())
				instrument_text(dl, w.unit, ImVec2(left + (fig_w + px * 0.15f) * k, mid + px * 0.18f * k), px * 0.4f * k, 0.0f, dim, 0.0f, 0.5f);
			break;
		}
		case Kind::Thermometer:
		{
			// a tube and its bulb, the scale on the right, the value above
			const float top = a.y + H * (w.label.empty() ? 0.14f : 0.2f), bottom = b.y - H * 0.04f;
			const float bulb = std::min(W * 0.17f, H * 0.11f), tube = bulb * 0.5f;
			const float x = a.x + W * 0.36f, bulb_y = bottom - bulb;
			const float y0 = bulb_y - bulb * 0.6f, y1 = top + tube;		// the scale: min at y0, max at y1
			dl->AddRectFilled(ImVec2(x - tube, top), ImVec2(x + tube, bulb_y), col(w.color, 0.12f), tube);
			dl->AddCircleFilled(ImVec2(x, bulb_y), bulb, accent);
			const float level = y0 + (y1 - y0) * t;
			dl->AddRectFilled(ImVec2(x - tube * 0.55f, level), ImVec2(x + tube * 0.55f, bulb_y), accent, tube * 0.55f);
			for (const auto& [f, g, c2] : zones)
				dl->AddRectFilled(ImVec2(x + tube * 1.3f, y0 + (y1 - y0) * g), ImVec2(x + tube * 1.6f, y0 + (y1 - y0) * f), c2);
			const double step = nice_step(span, 5), first = std::ceil(w.min / step - 1e-9) * step;
			for (double m = first; m <= w.max + step * 1e-6; m += step)
			{
				const float y = y0 + (y1 - y0) * (float)((m - w.min) / span);
				dl->AddLine(ImVec2(x + tube * 1.7f, y), ImVec2(x + tube * 2.6f, y), ink, std::max(1.0f, tube * 0.12f));
				instrument_text(dl, tick_text(m), ImVec2(x + tube * 3.0f, y), tube * 1.3f, b.x - x - tube * 3.2f, ink, 0.0f, 0.5f);
			}
			if (!w.label.empty())
				instrument_text(dl, w.label, ImVec2(a.x + W * 0.5f, a.y + H * 0.05f), H * 0.055f, W * 0.95f, dim, 0.5f, 0.5f);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(a.x + W * 0.5f, a.y + H * (w.label.empty() ? 0.06f : 0.12f)), H * 0.07f, W * 0.95f, accent, 0.5f, 0.5f);
			break;
		}
		case Kind::Bar:
		{
			// horizontal in a wide frame, vertical in a tall one
			const bool across = W >= H;
			const float text_h = across ? std::min(H * 0.3f, W * 0.12f) : std::min(W * 0.16f, H * 0.08f);
			if (across)
			{
				const float y = a.y + H * 0.42f, h = H * 0.26f;
				const ImVec2 p(a.x + W * 0.03f, y), q(b.x - W * 0.03f, y + h);
				dl->AddRectFilled(p, q, col(w.color, 0.12f), h * 0.3f);
				for (const auto& [f, g, c2] : zones)
					dl->AddRectFilled(ImVec2(p.x + (q.x - p.x) * f, q.y + h * 0.12f), ImVec2(p.x + (q.x - p.x) * g, q.y + h * 0.28f), c2);
				if (t > 0.0f)
					dl->AddRectFilled(p, ImVec2(p.x + (q.x - p.x) * t, q.y), accent, h * 0.3f);
				instrument_text(dl, w.label, ImVec2(p.x, a.y + H * 0.2f), text_h * 0.6f, W * 0.6f, dim, 0.0f, 0.5f);
				instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(q.x, a.y + H * 0.2f), text_h * 0.7f, W * 0.4f, accent, 1.0f, 0.5f);
				instrument_text(dl, tick_text(w.min), ImVec2(p.x, q.y + h * 0.35f), text_h * 0.45f, W * 0.3f, dim, 0.0f, 0.0f);
				instrument_text(dl, tick_text(w.max), ImVec2(q.x, q.y + h * 0.35f), text_h * 0.45f, W * 0.3f, dim, 1.0f, 0.0f);
			}
			else
			{
				const float x = a.x + W * 0.3f, ww = W * 0.4f;
				const ImVec2 p(x, a.y + H * 0.14f), q(x + ww, b.y - H * 0.1f);
				dl->AddRectFilled(p, q, col(w.color, 0.12f), ww * 0.2f);
				for (const auto& [f, g, c2] : zones)
					dl->AddRectFilled(ImVec2(q.x + ww * 0.08f, q.y - (q.y - p.y) * g), ImVec2(q.x + ww * 0.2f, q.y - (q.y - p.y) * f), c2);
				if (t > 0.0f)
					dl->AddRectFilled(ImVec2(p.x, q.y - (q.y - p.y) * t), q, accent, ww * 0.2f);
				instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(a.x + W * 0.5f, a.y + H * 0.07f), text_h, W * 0.95f, accent, 0.5f, 0.5f);
				instrument_text(dl, w.label, ImVec2(a.x + W * 0.5f, b.y - H * 0.05f), text_h * 0.8f, W * 0.95f, dim, 0.5f, 0.5f);
			}
			break;
		}
		case Kind::Led:
		{
			// a lamp, lit above the threshold, with a halo
			const bool on = target > w.threshold;
			const float label_h = w.label.empty() ? 0.0f : H * 0.22f;
			const ImVec2 c(a.x + W * 0.5f, a.y + (H - label_h) * 0.5f);
			const float r = std::min(W, H - label_h) * 0.34f;
			if (on)
				for (int k = 6; k >= 1; k--)
					dl->AddCircleFilled(c, r * (1.0f + k * 0.08f), col(w.accent, 0.05f));
			dl->AddCircleFilled(c, r, on ? col(w.accent) : col(off_led));
			dl->AddCircle(c, r, col(w.color, 0.35f), 0, std::max(1.0f, r * 0.06f));
			dl->AddCircleFilled(ImVec2(c.x - r * 0.3f, c.y - r * 0.3f), r * 0.22f, IM_COL32(255, 255, 255, on ? 110 : 30));
			if (label_h > 0.0f)
				instrument_text(dl, w.label, ImVec2(c.x, b.y - label_h * 0.5f), label_h * 0.65f, W * 0.95f, ink, 0.5f, 0.5f);
			break;
		}
		case Kind::Meter:
		{
			// a multimeter: a case, a screen with the figures and a bar graph under them, the label at the bottom
			dl->AddRectFilled(a, b, col((w.background & 0xFF) ? w.background : 0x30343CFFu), rounding * 1.5f);
			dl->AddRect(a, b, col(w.accent, 0.8f), rounding * 1.5f, 0, std::max(1.0f, std::min(W, H) * 0.02f));
			const ImVec2 p(a.x + W * 0.08f, a.y + H * 0.08f), q(b.x - W * 0.08f, a.y + H * 0.64f);
			dl->AddRectFilled(p, q, IM_COL32(176, 196, 170, 255), rounding * 0.6f);
			const ImU32 lcd = IM_COL32(28, 34, 30, 255);
			const float sw = q.x - p.x, sh = q.y - p.y;
			// the figures aligned on the right as on a real screen, the unit under them
			instrument_text(dl, figure, ImVec2(q.x - sw * 0.06f, p.y + sh * 0.4f), sh * 0.48f, sw * 0.86f, lcd, 1.0f, 0.5f);
			instrument_text(dl, w.unit, ImVec2(q.x - sw * 0.06f, p.y + sh * 0.66f), sh * 0.15f, sw * 0.5f, lcd, 1.0f, 0.5f);
			const float by = p.y + sh * 0.8f, bh = sh * 0.08f;
			for (int k = 0; k < 40; k++)
			{
				const float x0 = p.x + sw * 0.05f + sw * 0.9f * k / 40.0f;
				if ((k + 0.5f) / 40.0f <= t)
					dl->AddRectFilled(ImVec2(x0, by), ImVec2(x0 + sw * 0.9f / 40.0f * 0.7f, by + bh), lcd);
			}
			if (target > w.max || target < w.min)
				instrument_text(dl, "OL", ImVec2(p.x + sw * 0.05f, p.y + sh * 0.12f), sh * 0.2f, sw * 0.3f, lcd, 0.0f, 0.0f);
			instrument_text(dl, w.label, ImVec2(a.x + W * 0.5f, a.y + H * 0.8f), H * 0.11f, W * 0.84f, col(0xEBEBF0FFu), 0.5f, 0.5f);
			// the zone colour as a small lamp beside the label
			if (w.use_warn || w.use_alarm)
				dl->AddCircleFilled(ImVec2(b.x - W * 0.1f, a.y + H * 0.8f), std::min(W, H) * 0.035f, accent);
			break;
		}
		}
	}
}
