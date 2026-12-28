// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Controls of a panel: a switch, a push button, a slider, a knob and a selector. Each one shows the value of its channel;
// the same geometry gives the value under the mouse (control_value_at), so that what is drawn is what is grabbed.

#include "common/i18n.h"
#include "view/control_icons.h"
#include "view/renderer.h"
#include "devices/media/sound.h"
#include "common/i18n.h"
#include "imgui_internal.h"
#include "model/widgets/audio.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/connection.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <vector>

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
			case Kind::Range:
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
				const float scale = w.kind == Kind::Selector ? 0.62f : w.kind == Kind::Knob ? 0.78f : w.kind == Kind::Lever ? 0.95f : 0.8f;
				s.radius = std::min(W * 0.5f, room * 0.5f) * scale;
				s.label_y = b.y - s.text_px * 0.9f;
				break;
			}
			}
			return s;
		}

		// Radio: where its buttons start, under the label of a row and of a column alike
		float radio_top(const model::ControlWidget& w, ImVec2 a, ImVec2 b)
		{
			return w.label.empty() ? a.y : a.y + std::min(b.y - a.y, b.x - a.x) * 0.22f;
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
		case Kind::Range:
		{
			const float t = s.upright ? (s.from.y - mouse.y) / std::max(s.from.y - s.to.y, 1.0f) : (mouse.x - s.from.x) / std::max(s.to.x - s.from.x, 1.0f);
			return w.clamp(w.at(t));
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
			return w.clamp(w.at(t));
		}
		case Kind::Stepper:
		{
			// the left third lowers, the right third raises, by the step or by 1
			const float f = (mouse.x - a.x) / std::max(b.x - a.x, 1.0f);
			const double by = w.step > 0.0 ? w.step : 1.0;
			return f < 0.36f ? w.clamp(current - by) : f > 0.64f ? w.clamp(current + by) : current;
		}
		case Kind::Radio:
		{
			const bool across = b.x - a.x >= b.y - a.y;
			const float f = across ? (mouse.x - a.x) / std::max(b.x - a.x, 1.0f) : (mouse.y - radio_top(w, a, b)) / std::max(b.y - radio_top(w, a, b), 1.0f);
			return w.clamp(std::floor(std::clamp(f, 0.0f, 0.999f) * w.positions()));
		}
		default:
			return current;
		}
	}

	void Renderer::joystick_square(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2& centre, float& half)
	{
		const float W = b.x - a.x, H = b.y - a.y;
		const float text = std::min(H, W) * 0.12f;
		const float room = H - (w.label.empty() ? text * 1.2f : text * 2.6f);
		half = std::min(W, room) * 0.44f;
		centre = ImVec2(a.x + W * 0.5f, a.y + room * 0.5f + std::min(H, W) * 0.02f);
	}

	namespace
	{
		// The keys of a keypad in reading order, and where its screen and its grid sit
		const int keypad_order[12] = { 7, 8, 9, 4, 5, 6, 1, 2, 3, 10, 0, 11 };
		void keypad_layout(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2& screen0, ImVec2& screen1, ImVec2& grid0, ImVec2& grid1)
		{
			const float W = b.x - a.x, H = b.y - a.y, pad = std::min(W, H) * 0.05f;
			const float label = w.label.empty() ? 0.0f : H * 0.08f;
			screen0 = ImVec2(a.x + pad, a.y + pad + label), screen1 = ImVec2(b.x - pad, a.y + pad + label + H * 0.17f);
			grid0 = ImVec2(a.x + pad, screen1.y + pad), grid1 = ImVec2(b.x - pad, b.y - pad);
		}
	}

	int Renderer::keypad_key(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse)
	{
		ImVec2 s0, s1, g0, g1;
		keypad_layout(w, a, b, s0, s1, g0, g1);
		if (mouse.x < g0.x || mouse.x >= g1.x || mouse.y < g0.y || mouse.y >= g1.y)
			return -1;
		const int col = (int)((mouse.x - g0.x) / (g1.x - g0.x) * 3.0f), row = (int)((mouse.y - g0.y) / (g1.y - g0.y) * 4.0f);
		return keypad_order[std::clamp(row, 0, 3) * 3 + std::clamp(col, 0, 2)];
	}

	namespace
	{
		bool black_key(int note) { const int k = ((note % 12) + 12) % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

		// Piano: the keyboard between a and b under the label; the white keys share its width
		void piano_layout(const model::ControlWidget& w, ImVec2 a, ImVec2 b, int& lo, int& hi, ImVec2& k0, ImVec2& k1, float& white)
		{
			lo = (int)std::lround(std::min(w.min, w.max)), hi = (int)std::lround(std::max(w.min, w.max));
			lo = std::clamp(lo, 0, 127), hi = std::clamp(std::max(hi, lo + 1), 0, 127);
			if (black_key(lo))
				lo--;
			if (black_key(hi))
				hi++;
			int whites = 0;
			for (int n = lo; n <= hi; n++)
				whites += !black_key(n);
			const float H = b.y - a.y, label = w.label.empty() ? 0.0f : H * 0.16f;
			k0 = ImVec2(a.x + H * 0.04f, a.y + H * 0.04f + label), k1 = ImVec2(b.x - H * 0.04f, b.y - H * 0.04f);
			white = (k1.x - k0.x) / std::max(whites, 1);
		}

		// The left edge of a white key, or the middle of a black one, counted in white keys from lo
		float piano_place(int lo, int note)
		{
			int whites = 0;
			for (int n = lo; n < note; n++)
				whites += !black_key(n);
			return (float)whites;
		}

		// Mixer: the strips side by side, each with its name under a fader track
		struct MixerLayout { int strips = 1; float width = 0.0f, top = 0.0f, bottom = 0.0f, pan_y = 0.0f, buttons_y = 0.0f, label_y = 0.0f, text = 0.0f; };
		MixerLayout mixer_layout(const model::ControlWidget& w, ImVec2 a, ImVec2 b)
		{
			MixerLayout m;
			m.strips = (int)w.options.size() + 1;
			m.width = (b.x - a.x) / m.strips;
			const float H = b.y - a.y;
			m.text = std::min(m.width * 0.22f, H * 0.06f);
			const float label = w.label.empty() ? 0.0f : m.text * 1.6f;
			m.top = a.y + label + m.text * 2.4f;
			// under the faders: the pan, then mute and solo, then the name
			m.bottom = b.y - m.text * 5.6f;
			m.pan_y = b.y - m.text * 4.2f;
			m.buttons_y = b.y - m.text * 2.7f;
			m.label_y = b.y - m.text * 1.0f;
			return m;
		}
	}

	int Renderer::piano_key(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse)
	{
		int lo, hi;
		ImVec2 k0, k1;
		float white;
		piano_layout(w, a, b, lo, hi, k0, k1, white);
		if (mouse.x < k0.x || mouse.x >= k1.x || mouse.y < k0.y || mouse.y >= k1.y)
			return -1;
		// the black keys lie over the upper part of the white ones
		if (mouse.y < k0.y + (k1.y - k0.y) * 0.6f)
			for (int n = lo; n <= hi; n++)
				if (black_key(n) && std::fabs(mouse.x - (k0.x + piano_place(lo, n) * white)) < white * 0.3f)
					return n;
		const int index = (int)((mouse.x - k0.x) / white);
		int whites = 0;
		for (int n = lo; n <= hi; n++)
			if (!black_key(n) && whites++ == index)
				return n;
		return -1;
	}

	int Renderer::mixer_strip(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse)
	{
		const MixerLayout m = mixer_layout(w, a, b);
		return std::clamp((int)((mouse.x - a.x) / std::max(m.width, 1.0f)), 0, m.strips - 1);
	}

	int Renderer::mixer_part(const model::ControlWidget& w, ImVec2 a, ImVec2 b, int strip, ImVec2 mouse)
	{
		const MixerLayout m = mixer_layout(w, a, b);
		if (strip >= m.strips - 1)						// the master has a fader only
			return 0;
		if (std::fabs(mouse.y - m.pan_y) < m.text * 0.7f)
			return 3;
		if (std::fabs(mouse.y - m.buttons_y) < m.text * 0.8f)
			return mouse.x < a.x + m.width * (strip + 0.5f) ? 1 : 2;
		return 0;
	}

	double Renderer::mixer_pan_at(const model::ControlWidget& w, ImVec2 a, ImVec2 b, int strip, ImVec2 mouse)
	{
		const MixerLayout m = mixer_layout(w, a, b);
		const double pan = std::clamp((mouse.x - (a.x + m.width * (strip + 0.5f))) / (m.width * 0.32f), -1.0f, 1.0f) * 100.0;
		return std::fabs(pan) < 8.0 ? 0.0 : std::round(pan);		// the centre catches
	}

	double Renderer::mixer_value_at(const model::ControlWidget& w, ImVec2 a, ImVec2 b, ImVec2 mouse)
	{
		const MixerLayout m = mixer_layout(w, a, b);
		const float t = (m.bottom - mouse.y) / std::max(m.bottom - m.top, 1.0f);
		return w.clamp(w.min + (w.max - w.min) * std::clamp(t, 0.0f, 1.0f));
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
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, y), s.text_px, W * 0.92f, dim, 0.5f, 0.5f);
		};

		switch (w.kind)
		{
		case Kind::Switch:
		{
			// a rocker: a pill whose knob goes to the right, in the accent colour, when on
			const bool on = v != 0.0;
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
			const bool on = v != 0.0;
			if (!w.icon.empty())
			{
				// a flat button: its icon, then its label, on a plate
				const bool over = ImGui::IsMouseHoveringRect(a, b);
				const float inset = H * 0.04f, side = H * 0.42f, text = H * 0.42f;
				dl->AddRectFilled(ImVec2(a.x + inset, a.y + inset), ImVec2(b.x - inset, b.y - inset), col(w.accent, on ? 0.75f : over ? 0.4f : 0.2f), H * 0.08f);
				const std::string label = i18n::local(w.label);
				const float wide = label.empty() ? 0.0f : std::min((_fonts.text ? _fonts.text : ImGui::GetFont())->CalcTextSizeA(text, FLT_MAX, 0.0f, label.c_str()).x, W - side - H * 0.6f);
				const float gap = label.empty() ? 0.0f : H * 0.22f, left = a.x + (W - side - gap - wide) * 0.5f;
				draw_icon(dl, w.icon, ImVec2(left + side * 0.5f, a.y + H * 0.5f), side, ink);
				if (!label.empty())
					instrument_text(dl, label, ImVec2(left + side + gap, a.y + H * 0.5f), text, wide + 1.0f, ink, 0.0f, 0.5f);
				break;
			}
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
		case Kind::Range:
		{
			const bool range = w.kind == Kind::Range;
			double top = w.high;
			if (range && !w.channel_y.empty() && channel_value)
				channel_value(w.channel_y, top);
			top = w.clamp(top);
			const float t = (float)w.place(v), u = (float)w.place(top);
			const float th = s.upright ? W * 0.07f : H * 0.08f;
			const ImVec2 knob(s.from.x + (s.to.x - s.from.x) * t, s.from.y + (s.to.y - s.from.y) * t);
			dl->AddLine(s.from, s.to, track, th);
			const ImVec2 upper(s.from.x + (s.to.x - s.from.x) * u, s.from.y + (s.to.y - s.from.y) * u);
			dl->AddLine(range ? knob : s.from, range ? upper : knob, accent, th);
			// the marks of the steps, when they are few
			if (!w.logarithmic() && w.step > 0.0 && std::fabs(w.max - w.min) / w.step <= 20.0)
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
			for (const ImVec2& grip : { knob, range ? upper : knob })
			{
				dl->AddCircleFilled(ImVec2(grip.x, grip.y + kr * 0.1f), kr, IM_COL32(0, 0, 0, 70), 32);
				dl->AddCircleFilled(grip, kr, ink, 32);
				dl->AddCircleFilled(grip, kr * 0.4f, accent, 24);
			}
			const std::string figure = number(v, w.decimals) + (range ? " \xe2\x80\x93 " + number(top, w.decimals) : "") + (w.unit.empty() ? "" : " " + w.unit);
			if (s.upright)
			{
				instrument_text(dl, figure, ImVec2(a.x + W * 0.5f, a.y + H * 0.04f), s.text_px, W * 0.92f, accent, 0.5f, 0.0f);
				label_at(b.y - s.text_px * 0.9f);
			}
			else
			{
				const float y = a.y + H * 0.08f;
				if (!w.label.empty())
					instrument_text(dl, i18n::local(w.label), ImVec2(s.from.x, y), s.text_px, W * 0.55f, dim, 0.0f, 0.0f);
				instrument_text(dl, figure, ImVec2(s.to.x, y), s.text_px, W * 0.4f, accent, 1.0f, 0.0f);
			}
			break;
		}
		case Kind::Knob:
		{
			const float t = (float)w.place(v);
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
		case Kind::Stepper:
		{
			// - the value +: two keys on the sides, the figure in the middle, the label above
			const float top = w.label.empty() ? a.y + H * 0.12f : a.y + H * 0.36f, bottom = b.y - H * 0.12f;
			const float kh = bottom - top, kw = std::min(kh, W * 0.26f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + H * 0.18f), std::min(H * 0.16f, W * 0.1f), W * 0.92f, dim, 0.5f, 0.5f);
			const ImVec2 l0(a.x + W * 0.05f, top), l1(a.x + W * 0.05f + kw, bottom), r0(b.x - W * 0.05f - kw, top), r1(b.x - W * 0.05f, bottom);
			for (const auto& [p, q, sign] : { std::make_tuple(l0, l1, 0), std::make_tuple(r0, r1, 1) })
			{
				dl->AddRectFilled(ImVec2(p.x, p.y + kh * 0.05f), ImVec2(q.x, q.y + kh * 0.05f), IM_COL32(0, 0, 0, 70), kh * 0.2f);
				dl->AddRectFilled(p, q, col(w.accent, 0.3f), kh * 0.2f);
				const ImVec2 c((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f);
				const float d = kw * 0.24f, t = std::max(2.0f, kw * 0.08f);
				dl->AddLine(ImVec2(c.x - d, c.y), ImVec2(c.x + d, c.y), ink, t);
				if (sign)
					dl->AddLine(ImVec2(c.x, c.y - d), ImVec2(c.x, c.y + d), ink, t);
			}
			const std::string figure = number(v, w.decimals) + (w.unit.empty() ? "" : " " + w.unit);
			instrument_text(dl, figure, ImVec2(a.x + W * 0.5f, (top + bottom) * 0.5f), kh * 0.55f, r0.x - l1.x - W * 0.04f, accent, 0.5f, 0.5f);
			break;
		}
		case Kind::Radio:
		{
			if (!w.style.empty())
			{
				// the choice made, on a plate: a list drops from it, or a window opens
				const int at = std::clamp((int)v, 0, std::max((int)w.options.size() - 1, 0));
				const std::string value = w.options.empty() ? std::to_string(at) : i18n::local(w.options[at]);
				const float text = H * 0.42f, pad = H * 0.3f, mark = H * 0.4f;
				const bool over = ImGui::IsMouseHoveringRect(a, b), window = w.style == "window";
				dl->AddRectFilled(a, b, col(w.accent, over ? 0.4f : 0.2f), H * 0.08f);
				float left = a.x + pad;
				if (window)
					draw_icon(dl, w.icon, ImVec2(left + mark * 0.5f, a.y + H * 0.5f), mark, ink), left += mark + pad * 0.6f;
				const float room = b.x - left - (window ? pad : mark + pad);
				std::string shown = w.label.empty() ? value : std::string(i18n::local(w.label)) + " : " + value;
				if ((_fonts.text ? _fonts.text : ImGui::GetFont())->CalcTextSizeA(text, FLT_MAX, 0.0f, shown.c_str()).x > room)
					shown = value;
				instrument_text(dl, shown, ImVec2(left, a.y + H * 0.5f), text, room, ink, 0.0f, 0.5f);
				if (!window)
				{
					const ImVec2 c(b.x - pad - mark * 0.3f, a.y + H * 0.5f);
					dl->AddTriangleFilled(ImVec2(c.x - mark * 0.3f, c.y - mark * 0.15f), ImVec2(c.x + mark * 0.3f, c.y - mark * 0.15f), ImVec2(c.x, c.y + mark * 0.25f), ink);
				}
				break;
			}
			// one key per position, side by side in a wide frame, one under the other in a tall one; the chosen one lit
			const int n = w.positions(), chosen = (int)v;
			const bool across = W >= H;
			const float top = radio_top(w, a, b);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, (a.y + top) * 0.5f), (top - a.y) * 0.6f, W * 0.92f, dim, 0.5f, 0.5f);
			const float gap = std::min(W, H) * 0.04f;
			for (int i = 0; i < n; i++)
			{
				ImVec2 p, q;
				if (across)
					p = ImVec2(a.x + gap + (W - gap) * i / n, top + gap), q = ImVec2(a.x + (W - gap) * (i + 1) / n, b.y - gap);
				else
					p = ImVec2(a.x + gap, top + gap + (b.y - top - gap) * i / n), q = ImVec2(b.x - gap, top + (b.y - top - gap) * (i + 1) / n);
				const bool on = i == chosen;
				const float rr = std::min(q.x - p.x, q.y - p.y) * 0.2f;
				dl->AddRectFilled(p, q, on ? accent : track, rr);
				if (on)
					dl->AddRect(p, q, col(0xFFFFFFFFu, 0.5f), rr, 0, std::max(1.0f, rr * 0.15f));
				const std::string name = i < (int)w.options.size() ? std::string(i18n::local(w.options[i])) : std::to_string(i);
				instrument_text(dl, name, ImVec2((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f), std::min((q.y - p.y) * 0.4f, (q.x - p.x) * 0.3f), (q.x - p.x) * 0.9f,
					on ? col(0x14161CFFu) : ink, 0.5f, 0.5f);
			}
			break;
		}
		case Kind::Stop:
		{
			// an emergency stop: a red mushroom on a yellow plate; struck, it sinks and its plate reads STOP
			const bool struck = v != 0.0;
			const float r = s.radius;
			dl->AddCircleFilled(s.centre, r, IM_COL32(242, 196, 48, 255), 64);
			dl->AddCircle(s.centre, r, IM_COL32(0, 0, 0, 90), 64, std::max(1.0f, r * 0.03f));
			if (struck)
				instrument_text(dl, "STOP", ImVec2(s.centre.x, s.centre.y + r * 0.83f), r * 0.17f, r, IM_COL32(30, 30, 30, 255), 0.5f, 0.5f);
			const float cap = r * (struck ? 0.56f : 0.68f);
			dl->AddCircleFilled(ImVec2(s.centre.x, s.centre.y + r * (struck ? 0.03f : 0.09f)), cap, IM_COL32(0, 0, 0, 90), 48);
			dl->AddCircleFilled(s.centre, cap, struck ? IM_COL32(160, 24, 28, 255) : IM_COL32(220, 38, 42, 255), 48);
			dl->AddCircleFilled(ImVec2(s.centre.x - cap * 0.32f, s.centre.y - cap * 0.32f), cap * 0.25f, IM_COL32(255, 255, 255, struck ? 40 : 100), 24);
			label_at(s.label_y);
			break;
		}
		case Kind::Joystick:
		{
			// a stick over a square: across for channel, upwards for channel_y, the middle of each range at the centre
			ImVec2 c;
			float half = 0.0f;
			joystick_square(w, a, b, c, half);
			double vy = (w.min + w.max) * 0.5;
			if (!w.channel_y.empty() && channel_value)
				channel_value(w.channel_y, vy);
			const float fx = (float)std::clamp((v - w.min) / (w.max - w.min) * 2.0 - 1.0, -1.0, 1.0);
			const float fy = (float)std::clamp((vy - w.min) / (w.max - w.min) * 2.0 - 1.0, -1.0, 1.0);
			dl->AddRectFilled(ImVec2(c.x - half, c.y - half), ImVec2(c.x + half, c.y + half), col(0x14171EFFu), half * 0.2f);
			dl->AddCircle(c, half * 0.92f, dim, 64, std::max(1.0f, half * 0.015f));
			dl->AddLine(ImVec2(c.x - half * 0.92f, c.y), ImVec2(c.x + half * 0.92f, c.y), track, std::max(1.0f, half * 0.01f));
			dl->AddLine(ImVec2(c.x, c.y - half * 0.92f), ImVec2(c.x, c.y + half * 0.92f), track, std::max(1.0f, half * 0.01f));
			const ImVec2 knob(c.x + fx * half * 0.72f, c.y - fy * half * 0.72f);
			dl->AddLine(c, knob, col(0x5A6070FFu), half * 0.14f);
			dl->AddCircleFilled(ImVec2(knob.x, knob.y + half * 0.04f), half * 0.24f, IM_COL32(0, 0, 0, 90), 32);
			dl->AddCircleFilled(knob, half * 0.24f, accent, 32);
			dl->AddCircleFilled(ImVec2(knob.x - half * 0.07f, knob.y - half * 0.07f), half * 0.07f, IM_COL32(255, 255, 255, 90), 16);
			const std::string figure = number(v, w.decimals) + "  " + number(vy, w.decimals) + (w.unit.empty() ? "" : " " + w.unit);
			instrument_text(dl, figure, ImVec2(c.x, c.y + half + s.text_px * 0.7f), s.text_px * 0.9f, W * 0.92f, accent, 0.5f, 0.5f);
			label_at(b.y - s.text_px * 0.7f);
			break;
		}
		case Kind::Keypad:
		{
			// a screen showing what is typed (else the value), then twelve keys: the figures, C and OK
			ImVec2 s0, s1, g0, g1;
			keypad_layout(w, a, b, s0, s1, g0, g1);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, (a.y + s0.y) * 0.5f), (s0.y - a.y) * 0.5f, W * 0.9f, dim, 0.5f, 0.5f);
			dl->AddRectFilled(s0, s1, IM_COL32(176, 196, 170, 255), (s1.y - s0.y) * 0.15f);
			const std::string entry = control_entry ? control_entry(w) : std::string();
			const std::string shown = entry.empty() ? number(v, w.decimals) + (w.unit.empty() ? "" : " " + w.unit) : entry + "_";
			instrument_text(dl, shown, ImVec2(s1.x - (s1.x - s0.x) * 0.05f, (s0.y + s1.y) * 0.5f), (s1.y - s0.y) * 0.6f, (s1.x - s0.x) * 0.9f,
				entry.empty() ? IM_COL32(28, 34, 30, 255) : IM_COL32(28, 34, 30, 170), 1.0f, 0.5f);
			const float kw = (g1.x - g0.x) / 3.0f, kh = (g1.y - g0.y) / 4.0f, gap = std::min(kw, kh) * 0.08f;
			for (int k = 0; k < 12; k++)
			{
				const int key = keypad_order[k];
				const ImVec2 p(g0.x + kw * (k % 3) + gap, g0.y + kh * (k / 3) + gap), q(g0.x + kw * (k % 3 + 1) - gap, g0.y + kh * (k / 3 + 1) - gap);
				const ImU32 face = key == 11 ? col(0x4CC38AFFu) : key == 10 ? col(0xE5484DFFu, 0.8f) : col(0x3A404CFFu);
				dl->AddRectFilled(ImVec2(p.x, p.y + gap * 0.6f), ImVec2(q.x, q.y + gap * 0.6f), IM_COL32(0, 0, 0, 80), gap * 2.0f);
				dl->AddRectFilled(p, q, face, gap * 2.0f);
				const std::string text = key == 11 ? "OK" : key == 10 ? "C" : std::to_string(key);
				instrument_text(dl, text, ImVec2((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f), (q.y - p.y) * 0.5f, (q.x - p.x) * 0.9f, ink, 0.5f, 0.5f);
			}
			break;
		}
		case Kind::Piano:
		{
			// white keys, then the black ones over them; the note held glows in the accent colour
			int lo, hi;
			ImVec2 k0, k1;
			float white;
			piano_layout(w, a, b, lo, hi, k0, k1, white);
			const int held = (int)std::lround(v);
			auto is_held = [&](int note) { return note == held || std::find(w.pressed_notes.begin(), w.pressed_notes.end(), note) != w.pressed_notes.end(); };
			const float kh = k1.y - k0.y, r = std::min(white * 0.12f, kh * 0.04f);
			if (!w.label.empty())
				instrument_text(dl, w.label + (held > 0 ? "   " + std::string("C C#D D#E F F#G G#A A#B ").substr((held % 12) * 2, 2) + std::to_string(held / 12 - 1) : ""),
					ImVec2(a.x + W * 0.5f, (a.y + k0.y) * 0.5f), (k0.y - a.y) * 0.5f, W * 0.9f, dim, 0.5f, 0.5f);
			dl->AddRectFilled(ImVec2(k0.x - 2.0f, k0.y - 2.0f), ImVec2(k1.x + 2.0f, k1.y + 2.0f), IM_COL32(12, 13, 16, 255), r);
			for (int n = lo; n <= hi; n++)
				if (!black_key(n))
				{
					const float x = k0.x + piano_place(lo, n) * white;
					dl->AddRectFilled(ImVec2(x + 1.0f, k0.y), ImVec2(x + white - 1.0f, k1.y), is_held(n) ? accent : IM_COL32(236, 236, 230, 255), r, ImDrawFlags_RoundCornersBottom);
					if (n % 12 == 0 && white > 14.0f)
						instrument_text(dl, "C" + std::to_string(n / 12 - 1), ImVec2(x + white * 0.5f, k1.y - kh * 0.08f), std::min(white * 0.4f, kh * 0.1f), white, IM_COL32(120, 120, 120, 255), 0.5f, 0.5f);
				}
			for (int n = lo; n <= hi; n++)
				if (black_key(n))
				{
					const float x = k0.x + piano_place(lo, n) * white;
					dl->AddRectFilled(ImVec2(x - white * 0.3f, k0.y), ImVec2(x + white * 0.3f, k0.y + kh * 0.6f), is_held(n) ? accent : IM_COL32(28, 28, 32, 255), r * 0.6f, ImDrawFlags_RoundCornersBottom);
					if (!is_held(n))
						dl->AddRectFilled(ImVec2(x - white * 0.22f, k0.y + kh * 0.5f), ImVec2(x + white * 0.22f, k0.y + kh * 0.57f), IM_COL32(70, 70, 78, 255), r * 0.4f);
				}
			break;
		}
		case Kind::Mixer:
		{
			// a strip per channel: its value, a slot with marks, a fader cap and its name; the master last, set apart
			const MixerLayout m = mixer_layout(w, a, b);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + m.text * 0.9f), m.text, W * 0.92f, dim, 0.5f, 0.5f);
			for (int i = 0; i < m.strips; i++)
			{
				const bool master = i == m.strips - 1;
				const std::string& name = master ? w.channel : w.options[i];
				double sv = w.value;
				if (!name.empty() && channel_value)
					channel_value(name, sv);
				sv = w.clamp(sv);
				const float cx = a.x + m.width * (i + 0.5f);
				if (master)
					dl->AddRectFilled(ImVec2(a.x + m.width * i + 2.0f, m.top - m.text * 2.0f), ImVec2(a.x + m.width * (i + 1) - 2.0f, b.y - 2.0f), col(w.accent, 0.08f), m.text * 0.3f);
				const float t = (float)((sv - w.min) / (w.max - w.min));
				const float y = m.bottom - (m.bottom - m.top) * std::clamp(t, 0.0f, 1.0f);
				for (int k = 0; k <= 10; k++)
				{
					const float my = m.bottom - (m.bottom - m.top) * k / 10.0f, len = m.width * (k % 5 == 0 ? 0.2f : 0.12f);
					dl->AddLine(ImVec2(cx - m.width * 0.1f - len, my), ImVec2(cx - m.width * 0.1f, my), dim, 1.0f);
				}
				const float slot = std::max(2.0f, m.width * 0.05f);
				dl->AddRectFilled(ImVec2(cx - slot, m.top), ImVec2(cx + slot, m.bottom), IM_COL32(8, 9, 12, 255), slot);
				dl->AddRectFilled(ImVec2(cx - slot, y), ImVec2(cx + slot, m.bottom), master ? accent : col(w.accent, 0.55f), slot);
				const float cw = m.width * 0.3f, ch = std::max(m.width * 0.16f, 6.0f);
				dl->AddRectFilled(ImVec2(cx - cw, y - ch + 2.0f), ImVec2(cx + cw, y + ch + 2.0f), IM_COL32(0, 0, 0, 90), ch * 0.3f);
				dl->AddRectFilled(ImVec2(cx - cw, y - ch), ImVec2(cx + cw, y + ch), IM_COL32(200, 204, 212, 255), ch * 0.3f);
				dl->AddLine(ImVec2(cx - cw, y), ImVec2(cx + cw, y), master ? accent : IM_COL32(40, 40, 46, 255), std::max(1.5f, ch * 0.18f));
				instrument_text(dl, number(sv, w.decimals), ImVec2(cx, m.top - m.text * 1.2f), m.text, m.width * 0.95f, master ? accent : ink, 0.5f, 0.5f);
				if (!master)
				{
					auto read = [&](const char* suffix) { double value = 0.0; return channel_value && channel_value(name + suffix, value) ? value : 0.0; };
					const float reach = m.width * 0.32f, px = cx + reach * (float)std::clamp(read("_pan") / 100.0, -1.0, 1.0);
					dl->AddLine(ImVec2(cx - reach, m.pan_y), ImVec2(cx + reach, m.pan_y), dim, 1.0f);
					dl->AddLine(ImVec2(cx, m.pan_y - m.text * 0.35f), ImVec2(cx, m.pan_y + m.text * 0.35f), dim, 1.0f);
					dl->AddCircleFilled(ImVec2(px, m.pan_y), m.text * 0.42f, accent);
					const struct { const char* letter; const char* suffix; ImU32 lit; float from, to; } buttons[] = {
						{ "M", "_mute", IM_COL32(230, 85, 80, 255), -0.34f, -0.03f }, { "S", "_solo", IM_COL32(240, 190, 60, 255), 0.03f, 0.34f } };
					for (const auto& button : buttons)
					{
						const bool set = read(button.suffix) != 0.0;
						const ImVec2 p0(cx + m.width * button.from, m.buttons_y - m.text * 0.7f), p1(cx + m.width * button.to, m.buttons_y + m.text * 0.7f);
						dl->AddRectFilled(p0, p1, set ? button.lit : IM_COL32(55, 62, 78, 255), m.text * 0.25f);
						instrument_text(dl, button.letter, ImVec2((p0.x + p1.x) * 0.5f, m.buttons_y), m.text, m.width * 0.28f, set ? IM_COL32(20, 20, 24, 255) : ink, 0.5f, 0.5f);
					}
				}
				instrument_text(dl, master ? std::string("MASTER") : name, ImVec2(cx, m.label_y), m.text * 0.85f, m.width * 0.92f, dim, 0.5f, 0.5f);
			}
			break;
		}
		case Kind::Lever:
		{
			// a toggle switch: a plate, a lever up when on, down when off, ON and OFF written at its ends
			const bool on = v != 0.0;
			const float r = s.radius;
			const ImVec2 c = s.centre;
			dl->AddRectFilled(ImVec2(c.x - r * 0.55f, c.y - r), ImVec2(c.x + r * 0.55f, c.y + r), col(0x3A404CFFu), r * 0.12f);
			dl->AddRect(ImVec2(c.x - r * 0.55f, c.y - r), ImVec2(c.x + r * 0.55f, c.y + r), dim, r * 0.12f, 0, std::max(1.0f, r * 0.02f));
			instrument_text(dl, "ON", ImVec2(c.x, c.y - r * 0.8f), r * 0.17f, r, on ? accent : dim, 0.5f, 0.5f);
			instrument_text(dl, "OFF", ImVec2(c.x, c.y + r * 0.8f), r * 0.17f, r, on ? dim : ink, 0.5f, 0.5f);
			dl->AddCircleFilled(c, r * 0.24f, col(0x1A1D24FFu), 32);
			const ImVec2 end(c.x, c.y + (on ? -r * 0.6f : r * 0.6f));
			dl->AddLine(c, end, IM_COL32(205, 210, 218, 255), std::max(2.0f, r * 0.14f));
			dl->AddCircleFilled(end, r * 0.13f, on ? accent : IM_COL32(205, 210, 218, 255), 24);
			label_at(s.label_y);
			break;
		}
		}
	}
}

namespace view
{
	// The symbol of a block: its operation, as written on the diagrams of automation
	static std::string block_symbol(const model::BlockWidget& b)
	{
		using Kind = model::BlockWidget::Kind;
		static const char* waves[] = { "SIN", "SQR", "TRI", "SAW", "RND" };
		static const char* math[] = { "+", "\xe2\x88\x92", "\xc3\x97", "\xc3\xb7", "MIN", "MAX", "ABS" };
		static const char* timers[] = { "TON", "PULSE", "BLINK" };
		static const char* watches[] = { "RUN", "START" };
		const int op = std::max(b.op, 0);
		if (b.lab())
			return b.lab_info().symbol;
		switch (b.kind)
		{
		case Kind::Generator: return waves[std::min(op, 4)];
		case Kind::Compare: return ">";
		case Kind::Logic: return model::logic_names[op < (int)std::size(model::logic_names) ? op : 0];
		case Kind::Math: return math[std::min(op, 6)];
		case Kind::Timer: return timers[std::min(op, 2)];
		case Kind::Smooth: return "LAG";
		case Kind::Integrator: return "\xe2\x88\xab";
		case Kind::Counter: return "COUNT";
		case Kind::Pid: return "PID";
		case Kind::Formula: return "f(x)";
		case Kind::Pendulum: return "PENDULUM";
		case Kind::Spring: return "SPRING";
		case Kind::Relay: return op == 1 ? "RELAY NC" : "RELAY NO";
		case Kind::FlipFlop: return model::BlockWidget::flip_names[std::min(op, 3)];
		case Kind::ShiftRegister: return TR("BLOCK_SHIFT_REGISTER");
		case Kind::BinaryCounter: return TR("BLOCK_BINARY_COUNTER");
		case Kind::Stopwatch: return watches[std::min(op, 1)];
		case Kind::Saturation: return "SAT";
		case Kind::DeadZone: return "DEAD";
		case Kind::Ramp: return "RAMP";
		case Kind::Derivative: return "d/dt";
		case Kind::Average: return "AVG";
		case Kind::Extremum: return op == 1 ? "LOW" : "PEAK";
		case Kind::Edge: return op == 1 ? "FALL" : op == 2 ? "EDGE" : "RISE";
		case Kind::Debounce: return "STABLE";
		case Kind::Delay: return "DELAY";
		case Kind::Rms: return "RMS";
		case Kind::SampleHold: return "S/H";
		case Kind::Multiplexer: return "MUX";
		case Kind::Interpolation: return "TABLE";
		case Kind::Window: return op == 1 ? "W.MIN" : op == 2 ? "W.GAP" : "W.MAX";
		case Kind::Noise: return "NOISE";
		case Kind::Collect: return op == 1 ? "PACK" : "HIST";
		case Kind::Convert: return "CONV";
		case Kind::Adder: return "ADD";
		case Kind::Comparator: return "CMP";
		case Kind::Register: return "REG";
		case Kind::Ram: return "RAM";
		case Kind::Rom: return "ROM";
		case Kind::Alu: return "ALU";
		case Kind::Encoder: return "ENC";
		case Kind::Decoder: return "DEC";
		case Kind::BusMerge: return "BUS IN";
		case Kind::BusSplit: return "BUS OUT";
		case Kind::Quartz: return "XTAL";
		case Kind::Schedule: return "SCHED";
		case Kind::Transfer: return "H(s)";
		case Kind::Envelope: return "ADSR";
		case Kind::StateMachine: return "FSM";
		case Kind::PresetCounter: return op == 1 ? "DOWN" : "UP";
		case Kind::Quality: return op == 1 ? "AGE" : op == 2 ? "TIME" : "QUAL";
		case Kind::Array: return op == 1 ? "LEN" : op == 2 ? "SUM" : op == 3 ? "MEAN" : op == 4 ? "MIN" : op == 5 ? "MAX" : "[B]";
		}
		return "";
	}

	void Renderer::draw_audio(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::AudioWidget& audio)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 8.0f || H < 8.0f) return;
		using K = model::AudioWidget::Kind;
		const auto take = audio.kind == K::Recorder ? media::sound::recording(&audio) : media::audio::RecordingInfo{};
		const auto input = audio.kind == K::AudioInput ? media::sound::input_info(&audio) : media::sound::InputInfo{};
		const ImU32 color = take.recording ? IM_COL32(240, 85, 85, 255) : audio.active ? IM_COL32(92, 207, 183, 255) : IM_COL32(115, 124, 137, 255);
		const float px = std::min(W * 0.1f, H * 0.11f);
		dl->AddRectFilled(a, b, IM_COL32(24, 28, 38, 235), 5.0f);
		dl->AddRect(a, b, color, 5.0f, 0, std::max(1.0f, W * 0.005f));
		instrument_text(dl, TR(model::AudioWidget::keys[(int)audio.kind]), ImVec2(a.x + W * 0.5f, a.y + H * 0.12f), px, W * 0.9f, color, 0.5f, 0.5f);
		for (int i = 0; i < audio.input_count(); i++)
			instrument_text(dl, audio.input_name(i), ImVec2(a.x + W * (audio.mirror_ports ? 0.96f : 0.04f), a.y + H * (i + 1.0f) / (audio.input_count() + 1)), px, W * 0.24f, color, audio.mirror_ports ? 1.0f : 0.0f, 0.5f);
		const char* symbols[] = { "PLAY", "POLY", "Hz", "GAIN", "CLIP", "ECHO", "DELAY", "REV", "CHORUS", "EQ", "REC", "IN", "FILT", "COMP", "GATE", "TREM", "FLNG", "WAH", "BITS", "CAB", "SAT", "PHAS", "S", "IR", "SMPL", "SF2" };
		char duration[32];
		std::snprintf(duration, sizeof(duration), "%s %d:%02d", take.recording ? "REC" : "WAV", (int)take.seconds / 60, (int)take.seconds % 60);
		// a player which has sounded shows its waveform, the part played lit
		std::vector<float> peaks;
		float played = 0.0f;
		if (audio.kind == K::Player && media::sound::waveform(&audio, peaks, played))
		{
			const float left = a.x + W * 0.18f, width = W * 0.64f, middle = a.y + H * 0.48f, half = H * 0.24f, step = width / peaks.size();
			for (size_t i = 0; i < peaks.size(); i++)
			{
				const float h = std::max(half * peaks[i], 1.0f), x = left + step * i;
				dl->AddRectFilled(ImVec2(x, middle - h), ImVec2(x + std::max(step * 0.7f, 1.0f), middle + h), (float)i / peaks.size() < played ? color : IM_COL32(92, 100, 118, 255));
			}
			dl->AddLine(ImVec2(left + width * played, middle - half), ImVec2(left + width * played, middle + half), IM_COL32(255, 255, 255, 200), std::max(1.0f, W * 0.004f));
		}
		else
		instrument_text(dl, audio.kind == K::Recorder ? duration : audio.kind == K::AudioInput && !input.running ? "OFF" : symbols[(int)audio.kind], ImVec2(a.x + W * 0.5f, a.y + H * 0.53f), px * 1.6f, W * 0.46f, color, 0.5f, 0.5f);
		instrument_text(dl, "OUT", ImVec2(a.x + W * (audio.mirror_ports ? 0.04f : 0.96f), a.y + H * 0.5f), px, W * 0.23f, color, audio.mirror_ports ? 0.0f : 1.0f, 0.5f);
		const float level = std::clamp(media::sound::audio_level(audio.audio_out), 0.0f, 1.0f);
		dl->AddRectFilled(ImVec2(a.x + W * 0.30f, a.y + H * 0.78f), ImVec2(a.x + W * 0.70f, a.y + H * 0.88f), IM_COL32(55, 62, 78, 255), 2.0f);
		dl->AddRectFilled(ImVec2(a.x + W * 0.30f, a.y + H * 0.78f), ImVec2(a.x + W * (0.30f + 0.40f * level), a.y + H * 0.88f), color, 2.0f);
	}

	void Renderer::draw_speaker(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::SpeakerWidget& speaker)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 8.0f || H < 8.0f) return;
		const ImU32 color = speaker.sounding ? IM_COL32(255, 200, 74, 255) : IM_COL32(170, 182, 199, 255);
		const float r = std::min(W, H) * 0.2f, px = std::min(W * 0.11f, H * 0.11f);
		const ImVec2 c(a.x + W * 0.57f, a.y + H * 0.5f);
		auto p = [&](float x, float y) { return ImVec2(c.x + r * x, c.y + r * y); };
		dl->AddRectFilled(a, b, IM_COL32(24, 28, 38, 235), r * 0.5f);
		dl->AddRect(a, b, color, r * 0.5f, 0, std::max(1.0f, r * 0.05f));
		dl->AddRectFilled(p(-1, -0.38f), p(-0.55f, 0.38f), color);
		dl->AddQuadFilled(p(-0.55f, -0.38f), p(0.15f, -0.95f), p(0.15f, 0.95f), p(-0.55f, 0.38f), color);
		for (int i = 1; i <= 2; i++)
		{
			dl->PathArcTo(p(0.12f,0), r * i * 0.52f, -pi * 0.32f, pi * 0.32f, 20);
			dl->PathStroke(color, ImDrawFlags_None, std::max(1.0f, r * 0.07f));
		}
		for (int i = 0; i < speaker.input_count(); i++)
		{
			const char* name = i == 0 ? (speaker.source == model::SpeakerWidget::Source::Bus ? "IN" : "EN") : i == speaker.input_count() - 1 ? "VOL" : speaker.source == model::SpeakerWidget::Source::Midi ? "NOTE" : "Hz";
			instrument_text(dl, name, ImVec2(a.x + W * (speaker.mirror_ports ? 0.95f : 0.05f), a.y + H * (i + 1.0f) / (speaker.input_count() + 1)), px, W * 0.23f, color, speaker.mirror_ports ? 1.0f : 0.0f, 0.5f);
		}
		if (speaker.source == model::SpeakerWidget::Source::Bus) instrument_text(dl, "OUT", ImVec2(a.x + W * (speaker.mirror_ports ? 0.04f : 0.96f), c.y), px, W * 0.24f, color, speaker.mirror_ports ? 0.0f : 1.0f, 0.5f);
		instrument_text(dl, TR("WIDGET_SPEAKER"), ImVec2((a.x + b.x) * 0.5f, a.y + H * 0.12f), px, W * 0.9f, color, 0.5f, 0.5f);
	}

	void Renderer::draw_truth_table(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::TruthTableWidget& table)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 8.0f || H < 8.0f) return;
		const int ni = (int)table.inputs.size(), no = (int)table.outputs.size(), count = table.row_count();
		const float title = std::min(H * 0.18f, W * 0.12f), cell = (H - title) / (count + 1), col = W / (ni + no);
		const float px = std::min(cell * 0.72f, col * 0.55f);
		dl->AddRectFilled(a, b, IM_COL32(24, 28, 38, 255), 3.0f);
		dl->AddRectFilled(a, ImVec2(b.x, a.y + title), IM_COL32(49, 63, 88, 255), 3.0f);
		const char* key = model::TruthTableWidget::operation_keys[table.op];
		instrument_text(dl, table.op < 8 ? key : TR(key), ImVec2((a.x + b.x) * 0.5f, a.y + title * 0.5f), title * 0.65f, W * 0.92f, IM_COL32_WHITE, 0.5f, 0.5f);
		for (int row = -1; row < count; row++)
		{
			const float top = a.y + title + (row + 1) * cell;
			const bool selected = row >= 0 && row == table.active_row;
			if (selected || row == -1 || row % 2 == 0)
				dl->AddRectFilled(ImVec2(a.x, top), ImVec2(b.x, top + cell), selected ? IM_COL32(43, 107, 138, 255) : IM_COL32(54, 60, 73, 255));
			const int bits = row >= 0 ? table.result(row) : 0;
			if (px >= 3.0f)
				for (int i = 0; i < ni + no; i++)
				{
					const std::string text = row == -1 ? (i < ni ? table.input_name(i) : table.output_name(i - ni)) : std::to_string(i < ni ? (row >> (ni - i - 1)) & 1 : (bits >> (i - ni)) & 1);
					instrument_text(dl, text, ImVec2(a.x + (i + 0.5f) * col, top + cell * 0.5f), px, col * 0.92f, i < ni ? IM_COL32(235, 235, 240, 255) : IM_COL32(153, 222, 169, 255), 0.5f, 0.5f);
				}
		}
		dl->AddLine(ImVec2(a.x + ni * col, a.y + title), ImVec2(a.x + ni * col, b.y), IM_COL32(145, 160, 185, 255), 1.5f);
		dl->AddRect(a, b, IM_COL32(110, 125, 150, 255), 3.0f);
	}

	// Standard logic gate outlines, with input and output terminals.
	static void draw_logic_gate(ImDrawList* dl, ImVec2 c, float r, int op, ImU32 color)
	{
		const float width = std::max(1.0f, r * 0.1f);
		auto p = [&](float x, float y) { return ImVec2(c.x + x * r, c.y + y * r); };
		const bool inverted = op == 3 || (op >= 4 && op <= 6);
		const int shape = op >= 4 && op <= 6 ? op - 4 : op;
		if (op == 3 || op == 7)
		{
			dl->AddTriangle(p(-1, -1), p(-1, 1), p(inverted ? 0.6f : 1.0f, 0), color, width);
			if (inverted) dl->AddCircle(p(0.8f, 0), r * 0.2f, color, 16, width);
			dl->AddLine(p(-1.4f, 0), p(-1, 0), color, width);
		}
		else
		{
			float input = -1.0f;
			if (shape == 1 || shape == 2)
			{
				// OR has a curved input side; XOR adds a second curve behind it.
				dl->PathLineTo(p(-1, -1));
				dl->PathBezierCubicCurveTo(p(-0.2f, -1), p(0.45f, -0.8f), p(1, 0));
				dl->PathBezierCubicCurveTo(p(0.45f, 0.8f), p(-0.2f, 1), p(-1, 1));
				dl->PathBezierCubicCurveTo(p(-0.25f, 0.4f), p(-0.25f, -0.4f), p(-1, -1));
				dl->PathStroke(color, ImDrawFlags_Closed, width);
				input = -0.58f;
				if (shape == 2)
				{
					dl->PathLineTo(p(-1.22f, -1));
					dl->PathBezierCubicCurveTo(p(-0.47f, -0.4f), p(-0.47f, 0.4f), p(-1.22f, 1));
					dl->PathStroke(color, ImDrawFlags_None, width);
					input -= 0.22f;
				}
			}
			else
			{
				dl->PathLineTo(p(-1, -1));
				dl->PathArcTo(c, r, -pi * 0.5f, pi * 0.5f, 24);
				dl->PathLineTo(p(-1, 1));
				dl->PathStroke(color, ImDrawFlags_Closed, width);
			}
			dl->AddLine(p(-1.4f, -0.5f), p(input, -0.5f), color, width);
			dl->AddLine(p(-1.4f, 0.5f), p(input, 0.5f), color, width);
		}
		if (inverted && op != 3) dl->AddCircle(p(1.2f, 0), r * 0.2f, color, 16, width);
		else dl->AddLine(p(1, 0), p(1.4f, 0), color, width);
	}

	// Operation symbols and characteristic traces for the other block families.
	void Renderer::draw_block_symbol(ImDrawList* dl, const model::BlockWidget& w, ImVec2 c, float r, ImU32 color)
	{
		using Kind = model::BlockWidget::Kind;
		const float width = std::max(1.0f, r * 0.1f);
		auto p = [&](float x, float y) { return ImVec2(c.x + x * r, c.y + y * r); };
		auto trace = [&](std::initializer_list<ImVec2> points) {
			dl->AddPolyline(points.begin(), (int)points.size(), color, ImDrawFlags_None, width);
		};
		switch (w.kind)
		{
		case Kind::Logic:
			draw_logic_gate(dl, c, r, w.op, color);
			break;
		case Kind::Generator:
			switch (w.op)
			{
			case 1: trace({ p(-1.3f, 0.7f), p(-1.3f, -0.7f), p(0, -0.7f), p(0, 0.7f), p(1.3f, 0.7f), p(1.3f, -0.7f) }); break;
			case 2: trace({ p(-1.3f, 0.7f), p(0, -0.7f), p(1.3f, 0.7f) }); break;
			case 3: trace({ p(-1.3f, 0.7f), p(0, -0.7f), p(0, 0.7f), p(1.3f, -0.7f) }); break;
			case 4: trace({ p(-1.3f, 0.3f), p(-0.65f, 0.3f), p(-0.65f, -0.8f), p(0, -0.8f), p(0, 0.7f), p(0.65f, 0.7f), p(0.65f, -0.2f), p(1.3f, -0.2f) }); break;
			default:
				for (int i = 0; i <= 32; i++)
					dl->PathLineTo(p(-1.3f + 2.6f * i / 32.0f, -0.8f * std::sin(2.0f * pi * i / 32.0f)));
				dl->PathStroke(color, ImDrawFlags_None, width);
				break;
			}
			break;
		case Kind::Timer:
			// Input above, timed output below.
			trace({ p(-1.3f, -0.2f), p(-0.9f, -0.2f), p(-0.9f, -0.9f), p(1.3f, -0.9f) });
			if (w.op == 1)
				trace({ p(-1.3f, 0.9f), p(-0.9f, 0.9f), p(-0.9f, 0.2f), p(0.2f, 0.2f), p(0.2f, 0.9f), p(1.3f, 0.9f) });
			else if (w.op == 2)
				trace({ p(-1.3f, 0.9f), p(-0.9f, 0.9f), p(-0.9f, 0.2f), p(-0.35f, 0.2f), p(-0.35f, 0.9f), p(0.2f, 0.9f), p(0.2f, 0.2f), p(0.75f, 0.2f), p(0.75f, 0.9f), p(1.3f, 0.9f) });
			else
				trace({ p(-1.3f, 0.9f), p(0, 0.9f), p(0, 0.2f), p(1.3f, 0.2f) });
			break;
		case Kind::Smooth:
			for (int i = 0; i <= 32; i++)
				dl->PathLineTo(p(-1.3f + 2.6f * i / 32.0f, -0.8f + 1.6f * std::exp(-4.0f * i / 32.0f)));
			dl->PathStroke(color, ImDrawFlags_None, width);
			break;
		case Kind::Pendulum:
			trace({ p(-0.7f, -0.9f), p(0.7f, -0.9f) });
			trace({ p(0, -0.9f), p(0.65f, 0.55f) });
			dl->AddCircleFilled(p(0.65f, 0.55f), r * 0.32f, color, 24);
			break;
		case Kind::Spring:
			trace({ p(-0.7f, -0.9f), p(0.7f, -0.9f) });
			trace({ p(0, -0.9f), p(0, -0.7f), p(-0.45f, -0.55f), p(0.45f, -0.35f), p(-0.45f, -0.15f), p(0.45f, 0.05f), p(0, 0.2f), p(0, 0.4f) });
			dl->AddRect(p(-0.5f, 0.4f), p(0.5f, 0.95f), color, 0, 0, width);
			break;
		case Kind::Relay:
		{
			// Coil and contact, normally open or normally closed.
			double enable = w.inputs[1].value;
			if (!w.inputs[1].channel.empty() && channel_value)
				channel_value(w.inputs[1].channel, enable);
			const bool closed = w.active && ((enable != 0.0) != (w.op == 1));
			trace({ p(-1.3f, -0.15f), p(-0.8f, -0.15f) });
			trace({ p(0.8f, -0.15f), p(1.3f, -0.15f) });
			dl->AddCircleFilled(p(-0.8f, -0.15f), r * 0.1f, color, 16);
			dl->AddCircleFilled(p(0.8f, -0.15f), r * 0.1f, color, 16);
			trace({ p(-0.8f, -0.15f), p(0.75f, closed ? -0.15f : -0.85f) });
			dl->AddRect(p(-0.55f, 0.45f), p(0.55f, 0.9f), color, 0, 0, width);
			trace({ p(0, 0.45f), p(0, 0.05f) });
			break;
		}
		case Kind::Adder:
		case Kind::Comparator:
		case Kind::Register:
		case Kind::Ram:
		case Kind::Rom:
		case Kind::Alu:
		case Kind::Encoder:
		case Kind::Decoder:
		case Kind::BusMerge:
		case Kind::BusSplit:
		case Kind::StateMachine:
		case Kind::Schedule:
		case Kind::Transfer:
		case Kind::Envelope:
		case Kind::Quartz:
		case Kind::PresetCounter:
		case Kind::FlipFlop:
			dl->AddRect(p(-0.9f, -0.85f), p(0.9f, 0.85f), color, 0, 0, width);
			if (w.clock_input() >= 0)
				trace({ p(-0.9f, -0.24f), p(-0.58f, 0), p(-0.9f, 0.24f) });
			instrument_text(dl, block_symbol(w), c, r * 0.85f, r * 1.3f, color, 0.5f, 0.5f);
			break;
		case Kind::Stopwatch:
			dl->AddCircle(c, r * 0.75f, color, 32, width);
			trace({ p(-0.25f, -0.98f), p(0.25f, -0.98f) });
			trace({ p(0, -0.98f), p(0, -0.75f) });
			trace({ p(0, -0.48f), c, p(0.35f, 0.15f) });
			if (w.op == 1)
			{
				trace({ p(1.0f, -0.3f), p(1.0f, 0.3f) });
				trace({ p(1.25f, -0.3f), p(1.25f, 0.3f) });
			}
			break;
		default:
		{
			std::string symbol = block_symbol(w);
			if (w.kind == Kind::Math && w.op == 6) symbol = "|x|";
			else if (w.kind == Kind::Counter) symbol = "n+1";
			else if (w.kind == Kind::Pid) symbol = "P+I+D";
			instrument_text(dl, symbol, c, r * 1.5f, r * 2.8f, color, 0.5f, 0.5f);
			break;
		}
		}
	}

	void Renderer::draw_block(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::BlockWidget& w)
	{
		const bool shown = w.visible;
		if (!show_blocks && !shown)
			return;
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 4.0f || H < 4.0f)
			return;
		const ImU32 ink = IM_COL32(235, 235, 240, 255), dim = IM_COL32(235, 235, 240, 120);
		const ImU32 accent = col(w.accent, w.active ? 1.0f : 0.35f);
		const float r = std::min(W, H) * 0.08f;
		// a box with a band at the top for its symbol, dashed in the creation mode when the talk does not show it
		dl->AddRectFilled(a, b, IM_COL32(24, 28, 38, 235), r);
		const float band = H * 0.3f;
		dl->AddRectFilled(a, ImVec2(b.x, a.y + band), col(w.accent, 0.25f), r, ImDrawFlags_RoundCornersTop);
		dl->AddRect(a, b, shown ? accent : col(w.accent, 0.6f), r, 0, std::max(1.0f, std::min(W, H) * 0.02f));
		const std::string title = block_symbol(w) + (w.label.empty() ? "" : "  " + w.label);
		instrument_text(dl, title, ImVec2(a.x + W * 0.5f, a.y + band * 0.5f), band * 0.6f, W * 0.9f, accent, 0.5f, 0.5f);

		// the inputs on the left, at the heights of their ports; the value on the right
		const int n = w.input_count();
		const bool flip = w.kind == model::BlockWidget::Kind::FlipFlop;
		const float px = w.sequential() ? std::min(H * 0.12f, W * 0.105f) : std::min(H * 0.2f, W * 0.14f);
		if (!w.lab() && !w.fanned() && !w.gathers() && !(w.arithmetic() && w.output_count() > 1))
		{
			const int first = dl->VtxBuffer.Size;
			draw_block_symbol(dl, w, ImVec2(a.x + W * 0.5f, a.y + band + (H - band) * 0.5f), std::min(W * 0.16f, (H - band) * 0.4f), accent);
			if (w.mirror_ports && w.kind == model::BlockWidget::Kind::Logic)
				for (int i = first; i < dl->VtxBuffer.Size; i++) dl->VtxBuffer[i].pos.x = a.x + b.x - dl->VtxBuffer[i].pos.x;
		}
		// many inputs take smaller names
		const float in_px = std::min(px, (H - band) * 0.75f / (n + 1));
		for (int i = 0; i < n; i++)
			instrument_text(dl, w.kind == model::BlockWidget::Kind::Relay ? TR(i == 0 ? "RELAY_SIGNAL" : "RELAY_TRIGGER") : w.input_name(i), ImVec2(a.x + W * (w.mirror_ports ? 0.94f : 0.06f), a.y + band + (H - band) * (i + 1.0f) / (n + 1.0f)), in_px, W * 0.20f, dim, w.mirror_ports ? 1.0f : 0.0f, 0.5f);
		const double v = block_value ? block_value(w) : 0.0;
		if (w.fanned())
		{
			const int bits = (int)w.bit_outputs.size(), columns = std::min(bits, 8), rows = (bits + columns - 1) / columns;
			const float cell = std::min(W * 0.44f / columns, (H - band) * 0.6f / rows);
			const unsigned value = (unsigned)v;
			for (int i = 0; i < bits; i++)
			{
				const bool high = (value >> (bits - 1 - i)) & 1u;
				const ImVec2 at(a.x + W * 0.5f + ((i % columns) - (columns - 1) * 0.5f) * cell, a.y + band + (H - band) * 0.5f + ((i / columns) - (rows - 1) * 0.5f) * cell);
				dl->AddRectFilled(ImVec2(at.x - cell * 0.46f, at.y - cell * 0.46f), ImVec2(at.x + cell * 0.46f, at.y + cell * 0.46f), high ? accent : IM_COL32(55, 62, 78, 255), 2.0f);
				instrument_text(dl, high ? "1" : "0", at, cell * 0.7f, cell * 0.9f, high ? IM_COL32(24, 28, 38, 255) : ink, 0.5f, 0.5f);
			}
			const float out_px = std::min(px, (H - band) * 0.75f / (w.output_count() + 1));
			for (int i = 0; i < w.output_count(); i++)
			{
				const unsigned n = i == 0 ? value : (value >> (i - 1)) & 1u;
				instrument_text(dl, w.output_name(i) + " = " + std::to_string(n), ImVec2(a.x + W * (w.mirror_ports ? 0.06f : 0.94f), a.y + band + (H - band) * (i + 1.0f) / (w.output_count() + 1)), out_px, W * 0.23f, n ? accent : dim, w.mirror_ports ? 0.0f : 1.0f, 0.5f);
			}
			return;
		}
		if (flip)
		{
			for (int i = 0; i < 2; i++)
			{
				const bool high = i == 0 ? v != 0.0 : w.active && v == 0.0;
				const std::string text = std::string(i == 0 ? "Q = " : "Q\xcc\x85 = ") + (high ? "1" : "0");
				instrument_text(dl, text, ImVec2(a.x + W * (w.mirror_ports ? 0.06f : 0.94f), a.y + band + (H - band) * (i + 1.0f) / 3.0f), px, W * 0.28f, high ? accent : dim, w.mirror_ports ? 0.0f : 1.0f, 0.5f);
			}
			return;
		}
		if (w.lab())
		{
			// each output with the value of its channel
			const float out_px = std::min(px, (H - band) * 0.75f / (w.output_count() + 1));
			for (int i = 0; i < w.output_count(); i++)
			{
				double value = i == 0 ? v : 0.0;
				if (!w.output_channel(i).empty() && channel_value)
					channel_value(w.output_channel(i), value);
				char text[48];
				std::snprintf(text, sizeof(text), "%s = %.4g", w.output_name(i).c_str(), value);
				if ((w.kind == model::BlockWidget::Kind::TriState || w.kind == model::BlockWidget::Kind::BusResolve) && v < 0.0)
					std::snprintf(text, sizeof(text), "%s = %s", w.output_name(i).c_str(), v < -1.5 ? "X" : "Z");
				instrument_text(dl, text, ImVec2(a.x + W * (w.mirror_ports ? 0.06f : 0.94f), a.y + band + (H - band) * (i + 1.0f) / (w.output_count() + 1)), out_px, W * 0.5f, ink, w.mirror_ports ? 0.0f : 1.0f, 0.5f);
			}
			return;
		}
		if (w.arithmetic() && w.output_count() > 1)
		{
			for (int i = 0; i < w.output_count(); i++)
			{
				char number[32];
				const bool based = w.kind == model::BlockWidget::Kind::PresetCounter && i == 0;
				std::snprintf(number, sizeof(number), based && w.base == 8 ? "0o%llo" : based && w.base == 16 ? "0x%llX" : "%llu", (unsigned long long)w.output_value(i, v));
				const std::string text = w.output_name(i) + " = " + number;
				instrument_text(dl, text, ImVec2(a.x + W * (w.mirror_ports ? 0.06f : 0.94f), a.y + band + (H - band) * (i + 1.0f) / (w.output_count() + 1)), px, W * 0.28f, ink, w.mirror_ports ? 0.0f : 1.0f, 0.5f);
			}
			return;
		}
		char figure[32];
		std::snprintf(figure, sizeof(figure), std::fabs(v) >= 100.0 || v == std::floor(v) ? "%.0f" : "%.2f", v);
		const float out_y = a.y + band + (H - band) * 0.5f;
		const bool relay = w.kind == model::BlockWidget::Kind::Relay;
		if (relay)
			instrument_text(dl, TR("PROP_BLOCK_OUTPUT"), ImVec2(a.x + W * (w.mirror_ports ? 0.06f : 0.94f), out_y - px * 0.7f), px * 0.75f, W * 0.20f, dim, w.mirror_ports ? 0.0f : 1.0f, 0.5f);
		instrument_text(dl, figure, ImVec2(a.x + W * (w.mirror_ports ? 0.06f : 0.94f), out_y + (relay ? px * 0.25f : 0.0f)), px * 1.3f, W * 0.20f, ink, w.mirror_ports ? 0.0f : 1.0f, 0.5f);
	}
}

namespace view
{
	void Renderer::draw_gear(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::GearWidget& w)
	{
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float R = std::min(b.x - a.x, b.y - a.y) * 0.5f;
		if (R < 2.0f)
			return;
		const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
		std::vector<float> xy;
		float root = 0.0f;
		if (!w.outline(xy, root))
		{
			dl->AddCircle(c, R, col(w.edge), 48, 2.0f);		// dimensions that give no gear: its outline only
			return;
		}
		const float turn = (float)(gear_angle ? gear_angle(w) : 0.0);
		const float cs = std::cos(turn), sn = std::sin(turn);
		const int n = (int)xy.size() / 2;
		std::vector<ImVec2> points(n);
		for (int i = 0; i < n; i++)
			points[i] = ImVec2(c.x + (xy[2 * i] * cs - xy[2 * i + 1] * sn) * R, c.y + (xy[2 * i] * sn + xy[2 * i + 1] * cs) * R);

		// the body: a fan from the centre (the outline is seen whole from it), without smoothing between its triangles
		const ImVec2 uv = dl->_Data->TexUvWhitePixel;
		const ImU32 body = col(w.color);
		auto fan = [&](const std::vector<ImVec2>& ring, ImVec2 centre, ImU32 color) {
			const int m = (int)ring.size();
			dl->PrimReserve(m * 3, m + 1);
			const ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
			dl->PrimWriteVtx(centre, uv, color);
			for (int i = 0; i < m; i++)
				dl->PrimWriteVtx(ring[i], uv, color);
			for (int i = 0; i < m; i++)
			{
				dl->PrimWriteIdx(base);
				dl->PrimWriteIdx((ImDrawIdx)(base + 1 + i));
				dl->PrimWriteIdx((ImDrawIdx)(base + 1 + (i + 1) % m));
			}
		};
		fan(points, c, body);
		dl->AddPolyline(points.data(), n, col(w.edge), ImDrawFlags_Closed, std::max(1.0f, R * 0.012f));

		// the windows between the spokes, then the bore
		const float bore = (float)w.hub * R;
		if (w.spokes > 0)
		{
			const float r1 = std::max(bore * 1.9f, R * 0.22f), r2 = root * R * 0.82f;
			if (r2 > r1 * 1.15f)
			{
				const float pitch = 2.0f * pi / w.spokes, web = std::min(R * 0.07f, r1 * 0.6f);
				for (int k = 0; k < w.spokes; k++)
				{
					// a window of the ring between two spokes of constant width
					const float mid = turn + pitch * (k + 0.5f);
					std::vector<ImVec2> ring;
					const int steps = 16;
					const float in = std::asin(std::min(1.0f, web / r1)), out = std::asin(std::min(1.0f, web / r2));
					for (int i = 0; i <= steps; i++)
					{
						const float t = mid - pitch * 0.5f + out + (pitch - 2.0f * out) * i / steps;
						ring.push_back(ImVec2(c.x + std::cos(t) * r2, c.y + std::sin(t) * r2));
					}
					for (int i = steps; i >= 0; i--)
					{
						const float t = mid - pitch * 0.5f + in + (pitch - 2.0f * in) * i / steps;
						ring.push_back(ImVec2(c.x + std::cos(t) * r1, c.y + std::sin(t) * r1));
					}
					if (pitch - 2.0f * in <= 0.0f)
						continue;
					const float cm = (r1 + r2) * 0.5f;
					fan(ring, ImVec2(c.x + std::cos(mid) * cm, c.y + std::sin(mid) * cm), col(w.hole));
					dl->AddPolyline(ring.data(), (int)ring.size(), col(w.edge), ImDrawFlags_Closed, std::max(1.0f, R * 0.01f));
				}
			}
		}
		if (bore > 1.0f)
		{
			dl->AddCircleFilled(c, bore, col(w.hole), 32);
			dl->AddCircle(c, bore, col(w.edge), 32, std::max(1.0f, R * 0.012f));
			// a mark on the bore shows the turning of a gear seen from far
			dl->AddCircleFilled(ImVec2(c.x + std::cos(turn) * bore * 1.45f, c.y + std::sin(turn) * bore * 1.45f), bore * 0.18f, col(w.edge), 16);
		}
	}
}

namespace view
{
	// A card of the connection: the broker, a light for its state, then each row with its value
	void Renderer::draw_connection(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::ConnectionWidget& w)
	{
		if (!show_blocks && !w.visible)
			return;
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 8.0f || H < 8.0f)
			return;
		const int state = connection_state ? connection_state(w) : 0;
		const ImU32 light = state == 2 ? IM_COL32(76, 195, 138, 255) : state == 3 ? IM_COL32(229, 72, 77, 255) : state == 1 ? IM_COL32(242, 169, 59, 255) : IM_COL32(120, 125, 135, 255);
		const float r = std::min(W, H) * 0.06f;
		dl->AddRectFilled(a, b, IM_COL32(24, 28, 38, 235), r);
		dl->AddRect(a, b, light, r, 0, std::max(1.0f, std::min(W, H) * 0.015f));
		const int lines = std::max((int)w.rows.size(), 1) + 1;
		const float line = std::min(H / (lines + 0.6f), W * 0.09f);
		const float px = line * 0.7f;
		float y = a.y + line * 0.8f;
		dl->AddCircleFilled(ImVec2(a.x + line * 0.6f, y), line * 0.22f, light, 20);
		using P = model::ConnectionWidget::Protocol;
		const std::string name = w.protocol == P::Gamepad ? "#" + std::to_string(w.device + 1) : w.protocol == P::Midi ? (w.midi_in.empty() ? w.midi_out : w.midi_in) : w.protocol == P::Hid ? w.hid_device : w.protocol == P::Ble ? w.ble_device : w.protocol == P::Serial || w.protocol == P::ModbusRtu || w.protocol == P::SerialBinary ? w.serial_port : w.protocol == P::File ? w.file : w.protocol == P::Database ? w.file + (std::any_of(w.rows.begin(), w.rows.end(), [](const auto& r) { return r.send; }) ? " \xe2\x9c\x8e" : "") : w.broker();
		static const char* names[] = { "MQTT  ", "USB  ", "MIDI  ", "SERIAL  ", "MODBUS  ", "HTTP  " };
		const std::string title = (w.protocol == P::File ? "FILE  " : w.protocol == P::Database ? "DB  " : names[std::clamp((int)w.protocol, 0, 5)]) + (w.label.empty() ? name : w.label) + (state < 0 ? "  \xe2\x80\x94  ?" : "");
		instrument_text(dl, title, ImVec2(a.x + line * 1.1f, y), px, W - line * 1.6f, IM_COL32(235, 235, 240, 255), 0.0f, 0.5f);
		if (w.protocol == P::File)
		{
			// the rows on one line, then the content: the last lines of a log, the first of the other files
			std::string joined;
			for (const auto& row : w.rows)
				joined += (joined.empty() ? "" : "   ") + std::string(row.send ? "\xe2\x86\x92 " : "\xe2\x86\x90 ") + row.channel;
			const float small = std::min(H * 0.07f, W * 0.045f);
			y = a.y + line * 0.8f + small * 1.6f;
			instrument_text(dl, joined, ImVec2(a.x + small, y), small * 0.85f, W - small * 2.0f, IM_COL32(200, 220, 255, 255), 0.0f, 0.5f);
			const std::string content = file_text ? file_text(w) : std::string();
			std::vector<std::string> texts;
			for (size_t from = 0; from < content.size();)
			{
				const size_t to = std::min(content.find('\n', from), content.size());
				texts.push_back(content.substr(from, to - from - (to > from && content[to - 1] == '\r')));
				from = to + 1;
			}
			const int room = std::max((int)((b.y - y - small) / (small * 1.2f)), 0);
			const int first = w.file_mode == model::ConnectionWidget::FileMode::Log ? std::max((int)texts.size() - room, 0) : 0;
			for (int i = 0; i < room && first + i < (int)texts.size(); i++)
				instrument_text(dl, texts[first + i], ImVec2(a.x + small, y + small * 1.2f * (i + 1)), small, W - small * 2.0f, IM_COL32(235, 235, 240, 255), 0.0f, 0.5f);
			return;
		}
		for (const auto& row : w.rows)
		{
			y += line;
			double v = 0.0;
			const bool known = !row.channel.empty() && channel_value && channel_value(row.channel, v);
			char value[32];
			std::snprintf(value, sizeof(value), known ? "%.4g" : "\xe2\x80\x94", v);
			const std::string text = std::string(row.send ? "\xe2\x86\x92 " : "\xe2\x86\x90 ") + row.topic;
			instrument_text(dl, text, ImVec2(a.x + line * 0.5f, y), px * 0.85f, W * 0.62f, IM_COL32(235, 235, 240, 140), 0.0f, 0.5f);
			instrument_text(dl, row.channel + " = " + value, ImVec2(b.x - line * 0.5f, y), px * 0.85f, W * 0.36f, IM_COL32(200, 220, 255, 255), 1.0f, 0.5f);
		}
	}
}
