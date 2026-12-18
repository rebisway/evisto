// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Controls of a panel: a switch, a push button, a slider, a knob and a selector. Each one shows the value of its channel;
// the same geometry gives the value under the mouse (control_value_at), so that what is drawn is what is grabbed.

#include "view/renderer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace view
{
	namespace
	{
		using Kind = model::ControlWidget::Kind;
		constexpr float pi = 3.14159265358979f;
		// the knob and the selector turn over 270 degrees, open at the bottom, the minimum at the lower left
		constexpr float start = pi * 0.75f, sweep = pi * 1.5f;

		ImU32 col(uint32_t rgba, float alpha = 1.0f)
		{
			const int a = (int)((rgba & 0xFF) * alpha);
			return IM_COL32((rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF, std::clamp(a, 0, 255));
		}

		// The parts of a control in the rectangle a b of the screen
		struct Shape
		{
			bool upright = false;				// slider: a track from bottom to top
			ImVec2 from, to;					// slider: ends of the track
			ImVec2 centre;						// knob, selector, button: the round part
			float radius = 0.0f;
			float label_y = 0.0f, text_px = 0.0f;
		};

		Shape shape_of(const model::ControlWidget& w, ImVec2 a, ImVec2 b)
		{
			const float W = b.x - a.x, H = b.y - a.y;
			Shape s;
			const bool labelled = !w.label.empty();
			s.text_px = std::min(H, W) * 0.12f;
			switch (w.kind)
			{
			case Kind::Slider:
				s.upright = H > W * 1.4f;
				if (s.upright)
				{
					s.text_px = std::min(W * 0.2f, H * 0.07f);
					s.from = ImVec2(a.x + W * 0.5f, b.y - H * 0.08f - (labelled ? s.text_px * 1.4f : 0.0f));
					s.to = ImVec2(a.x + W * 0.5f, a.y + H * 0.06f + s.text_px * 1.4f);
				}
				else
				{
					s.text_px = std::min(H * 0.24f, W * 0.08f);
					const float y = a.y + H * (labelled ? 0.64f : 0.6f);
					s.from = ImVec2(a.x + W * 0.08f, y);
					s.to = ImVec2(b.x - W * 0.08f, y);
				}
				break;
			default:
			{
				// a round part above its label
				const float room = H - (labelled ? s.text_px * 1.8f : 0.0f);
				s.centre = ImVec2(a.x + W * 0.5f, a.y + room * 0.5f);
				const float scale = w.kind == Kind::Selector ? 0.62f : w.kind == Kind::Knob ? 0.78f : 0.8f;
				s.radius = std::min(W * 0.5f, room * 0.5f) * scale;
				s.label_y = b.y - s.text_px * 0.9f;
				break;
			}
			}
			return s;
		}

		std::string number(double v, int decimals)
		{
			char text[64];
			std::snprintf(text, sizeof(text), "%.*f", decimals, v);
			return text;
		}
	}

	double Renderer::control_value(const model::ControlWidget& w) const
	{
		double v = w.value;
		if (!w.channel.empty() && channel_value)
			channel_value(w.channel, v);
		return w.clamp(v);
	}

	double Renderer::control_value_at(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse, double current)
	{
		const Shape s = shape_of(w, a, b);
		switch (w.kind)
		{
		case Kind::Slider:
		{
			const float t = s.upright ? (s.from.y - mouse.y) / std::max(s.from.y - s.to.y, 1.0f) : (mouse.x - s.from.x) / std::max(s.to.x - s.from.x, 1.0f);
			return w.clamp(w.min + (w.max - w.min) * std::clamp(t, 0.0f, 1.0f));
		}
		case Kind::Knob:
		case Kind::Selector:
		{
			// the angle of the mouse around the centre, from the start of the arc; the gap at the bottom goes to the nearer end
			const float dx = mouse.x - s.centre.x, dy = mouse.y - s.centre.y;
			if (dx * dx + dy * dy < 4.0f)
				return current;
			float ang = std::atan2(dy, dx) - start;
			while (ang < 0.0f)
				ang += 2.0f * pi;
			float t = ang / sweep;
			if (t > 1.0f)
				t = t - 1.0f < (2.0f * pi / sweep - 1.0f) * 0.5f ? 1.0f : 0.0f;
			if (w.kind == Kind::Selector)
				return w.clamp(t * (w.positions() - 1));
			return w.clamp(w.min + (w.max - w.min) * t);
		}
		default:
			return current;
		}
	}

	void Renderer::draw_control(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::ControlWidget& w)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 4.0f || H < 4.0f)
			return;
		const double v = control_value(w);
		const Shape s = shape_of(w, a, b);
		const ImU32 ink = col(w.color), dim = col(w.color, 0.45f), track = col(w.color, 0.16f), accent = col(w.accent);
		if ((w.background & 0xFF) != 0)
			dl->AddRectFilled(a, b, col(w.background), std::min(W, H) * 0.06f);
		auto label_at = [&](float y) {
			if (!w.label.empty())
				instrument_text(dl, w.label, ImVec2(a.x + W * 0.5f, y), s.text_px, W * 0.92f, dim, 0.5f, 0.5f);
		};

		switch (w.kind)
		{
		case Kind::Switch:
		{
			// a rocker: a pill whose knob goes to the right, in the accent colour, when on
			const bool on = v > 0.5;
			const float h = std::min(s.radius * 1.1f, W * 0.32f), len = h * 1.9f;
			const ImVec2 p(s.centre.x - len * 0.5f, s.centre.y - h * 0.5f), q(s.centre.x + len * 0.5f, s.centre.y + h * 0.5f);
			dl->AddRectFilled(p, q, on ? col(w.accent, 0.9f) : track, h * 0.5f);
			const float k = h * 0.5f - h * 0.09f;
			const ImVec2 knob(on ? q.x - h * 0.5f : p.x + h * 0.5f, s.centre.y);
			dl->AddCircleFilled(ImVec2(knob.x, knob.y + h * 0.04f), k, IM_COL32(0, 0, 0, 60), 32);
			dl->AddCircleFilled(knob, k, ink, 32);
			label_at(s.label_y);
			break;
		}
		case Kind::Button:
		{
			// a round push button in its ring: lit and pressed in while its value is 1
			const bool on = v > 0.5;
			const float r = s.radius;
			dl->AddCircleFilled(s.centre, r, track, 48);
			dl->AddCircle(s.centre, r, dim, 48, std::max(1.0f, r * 0.04f));
			if (on)
				for (int i = 3; i >= 1; i--)
					dl->AddCircleFilled(s.centre, r * 0.78f + r * 0.08f * i, col(w.accent, 0.08f), 48);
			const float cap = r * (on ? 0.72f : 0.78f);
			dl->AddCircleFilled(ImVec2(s.centre.x, s.centre.y + (on ? 0.0f : r * 0.05f)), cap, IM_COL32(0, 0, 0, 70), 48);
			dl->AddCircleFilled(s.centre, cap, on ? accent : col(w.accent, 0.35f), 48);
			dl->AddCircleFilled(ImVec2(s.centre.x - cap * 0.3f, s.centre.y - cap * 0.3f), cap * 0.22f, IM_COL32(255, 255, 255, on ? 90 : 40), 24);
			label_at(s.label_y);
			break;
		}
		case Kind::Slider:
		{
			const float t = (float)std::clamp((v - w.min) / (w.max - w.min), 0.0, 1.0);
			const float th = s.upright ? W * 0.07f : H * 0.08f;
			const ImVec2 knob(s.from.x + (s.to.x - s.from.x) * t, s.from.y + (s.to.y - s.from.y) * t);
			dl->AddLine(s.from, s.to, track, th);
			dl->AddLine(s.from, knob, accent, th);
			// the marks of the steps, when they are few
			if (w.step > 0.0 && std::fabs(w.max - w.min) / w.step <= 20.0)
			{
				const int n = (int)std::round(std::fabs(w.max - w.min) / w.step);
				for (int i = 0; i <= n; i++)
				{
					const float f = (float)i / std::max(n, 1);
					const ImVec2 m(s.from.x + (s.to.x - s.from.x) * f, s.from.y + (s.to.y - s.from.y) * f);
					const ImVec2 off = s.upright ? ImVec2(th * 1.6f, 0.0f) : ImVec2(0.0f, th * 1.6f);
					dl->AddLine(ImVec2(m.x + off.x, m.y + off.y), ImVec2(m.x + off.x * 1.6f, m.y + off.y * 1.6f), dim, std::max(1.0f, th * 0.2f));
				}
			}
			const float kr = th * 1.5f;
			dl->AddCircleFilled(ImVec2(knob.x, knob.y + kr * 0.1f), kr, IM_COL32(0, 0, 0, 70), 32);
			dl->AddCircleFilled(knob, kr, ink, 32);
			dl->AddCircleFilled(knob, kr * 0.4f, accent, 24);
			const std::string figure = number(v, w.decimals) + (w.unit.empty() ? "" : " " + w.unit);
			if (s.upright)
			{
				instrument_text(dl, figure, ImVec2(a.x + W * 0.5f, a.y + H * 0.04f), s.text_px, W * 0.92f, accent, 0.5f, 0.0f);
				label_at(b.y - s.text_px * 0.9f);
			}
			else
			{
				const float y = a.y + H * 0.08f;
				if (!w.label.empty())
					instrument_text(dl, w.label, ImVec2(s.from.x, y), s.text_px, W * 0.55f, dim, 0.0f, 0.0f);
				instrument_text(dl, figure, ImVec2(s.to.x, y), s.text_px, W * 0.4f, accent, 1.0f, 0.0f);
			}
			break;
		}
		case Kind::Knob:
		{
			const float t = (float)std::clamp((v - w.min) / (w.max - w.min), 0.0, 1.0);
			const float r = s.radius;
			auto at = [&](float f, float radius) { const float ang = start + sweep * f; return ImVec2(s.centre.x + std::cos(ang) * radius, s.centre.y + std::sin(ang) * radius); };
			// the arc of the value around the cap, the ticks outside it
			const float ring = r * 1.12f;
			dl->PathArcTo(s.centre, ring, start, start + sweep, 64);
			dl->PathStroke(track, ImDrawFlags_None, r * 0.08f);
			if (t > 0.0f)
			{
				dl->PathArcTo(s.centre, ring, start, start + sweep * t, std::max(4, (int)(64 * t)));
				dl->PathStroke(accent, ImDrawFlags_None, r * 0.08f);
			}
			for (int i = 0; i <= 10; i++)
				dl->AddLine(at(i / 10.0f, r * 1.2f), at(i / 10.0f, r * (i % 5 == 0 ? 1.32f : 1.26f)), dim, std::max(1.0f, r * 0.02f));
			dl->AddCircleFilled(ImVec2(s.centre.x, s.centre.y + r * 0.05f), r * 0.9f, IM_COL32(0, 0, 0, 70), 64);
			dl->AddCircleFilled(s.centre, r * 0.9f, col(w.background == 0 ? 0x2A303DFFu : w.background, 1.0f), 64);
			dl->AddCircle(s.centre, r * 0.9f, dim, 64, std::max(1.0f, r * 0.03f));
			dl->AddLine(at(t, r * 0.3f), at(t, r * 0.78f), ink, std::max(2.0f, r * 0.08f));
			const std::string figure = number(v, w.decimals) + (w.unit.empty() ? "" : " " + w.unit);
			instrument_text(dl, figure, ImVec2(s.centre.x, s.centre.y + r * 1.0f), s.text_px, r * 1.4f, accent, 0.5f, 0.5f);
			label_at(s.label_y);
			break;
		}
		case Kind::Selector:
		{
			// a pointer knob and the names of its positions around it; the chosen one in the accent colour
			const int n = w.positions();
			const int chosen = (int)v;
			const float r = s.radius;
			auto at = [&](float f, float radius) { const float ang = start + sweep * f; return ImVec2(s.centre.x + std::cos(ang) * radius, s.centre.y + std::sin(ang) * radius); };
			for (int i = 0; i < n; i++)
			{
				const float f = (float)i / (n - 1);
				const ImU32 c = i == chosen ? accent : dim;
				dl->AddLine(at(f, r * 1.05f), at(f, r * 1.2f), c, std::max(1.0f, r * 0.04f));
				const std::string name = i < (int)w.options.size() ? w.options[i] : std::to_string(i);
				const ImVec2 p = at(f, r * 1.32f);
				const float cs = std::cos(start + sweep * f);
				instrument_text(dl, name, p, s.text_px * 0.9f, r * 1.1f, i == chosen ? accent : ink, cs > 0.3f ? 0.0f : cs < -0.3f ? 1.0f : 0.5f, 0.5f);
			}
			dl->AddCircleFilled(ImVec2(s.centre.x, s.centre.y + r * 0.05f), r * 0.9f, IM_COL32(0, 0, 0, 70), 64);
			dl->AddCircleFilled(s.centre, r * 0.9f, col(w.background == 0 ? 0x2A303DFFu : w.background, 1.0f), 64);
			dl->AddCircle(s.centre, r * 0.9f, dim, 64, std::max(1.0f, r * 0.03f));
			// the bar across the cap, pointed at one end
			const float f = (float)chosen / (n - 1);
			const ImVec2 tip = at(f, r * 0.8f), tail = at(f, -r * 0.55f);
			dl->AddLine(tail, tip, ink, std::max(2.0f, r * 0.22f));
			dl->AddCircleFilled(at(f, r * 0.62f), r * 0.07f, accent, 16);
			label_at(s.label_y);
			break;
		}
		}
	}
}
