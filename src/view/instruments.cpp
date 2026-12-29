// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Measuring instruments: a dial with a needle, a digital display, a thermometer, a bar graph, a ring, a LED and a multimeter.
// Each one shows the value of a channel; the needles and the bars move towards a new value instead of jumping to it.

#include "common/i18n.h"
#include "view/renderer.h"
#include "view/equation.h"
#include <ctime>
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <complex>
#include <cstring>
#include <numbers>
#include <cstdio>
#include <ctime>
#include "model/formula.h"
#include "model/widgets/instrument.h"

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

		// Level of 48 bands spaced by octaves from 40 Hz to 16 kHz, 0 (-80 dB or less) to 1: a Hann window then a radix-2
		// FFT of `wave`, whose size is a power of two
		std::array<float, 48> spectrum(const std::vector<float>& wave)
		{
			const size_t n = wave.size();
			std::vector<std::complex<float>> f(n);
			for (size_t i = 0; i < n; i++)
				f[i] = wave[i] * (float)(0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / n));
			for (size_t i = 1, j = 0; i < n; i++)
			{
				size_t bit = n >> 1;
				for (; j & bit; bit >>= 1)
					j ^= bit;
				j ^= bit;
				if (i < j)
					std::swap(f[i], f[j]);
			}
			for (size_t length = 2; length <= n; length <<= 1)
			{
				const std::complex<float> turn = std::polar(1.0f, (float)(-2.0 * std::numbers::pi / length));
				for (size_t start = 0; start < n; start += length)
				{
					std::complex<float> angle(1.0f, 0.0f);
					for (size_t k = 0; k < length / 2; k++, angle *= turn)
					{
						const std::complex<float> u = f[start + k], v = f[start + k + length / 2] * angle;
						f[start + k] = u + v, f[start + k + length / 2] = u - v;
					}
				}
			}
			std::array<float, 48> levels{};
			const double bin = 44100.0 / (double)n;
			for (int i = 0; i < 48; i++)
			{
				const size_t from = std::max((size_t)(40.0 * std::pow(400.0, (double)i / 48) / bin), (size_t)1);
				const size_t to = std::clamp((size_t)(40.0 * std::pow(400.0, (double)(i + 1) / 48) / bin), from + 1, n / 2);
				float most = 0.0f;
				for (size_t k = from; k < to; k++)
					most = std::max(most, std::abs(f[k]) * 4.0f / (float)n);
				levels[i] = most > 1e-6f ? (float)std::clamp((20.0 * std::log10(most) + 80.0) / 80.0, 0.0, 1.0) : 0.0f;
			}
			return levels;
		}

		// Value of a tick of the scale, without the decimals it does not need
		std::string tick_text(double v)
		{
			const double r = std::round(v);
			return number(v, std::fabs(v - r) < 1e-9 ? 0 : std::fabs(v * 10 - std::round(v * 10)) < 1e-9 ? 1 : 2);
		}

		// A round step for about `count` intervals between min and max: 1, 2 or 5 times a power of ten
		// One character of a seven-segment display in the box p (top left) of size w h; `lit`, `unlit` the colours.
		// The segments a to g go clockwise from the top, g in the middle; a dot is drawn after the character when `dot`
		void seven_segments(ImDrawList* dl, char c, ImVec2 p, float w, float h, ImU32 lit, ImU32 unlit, bool dot)
		{
			static const unsigned char digits[] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
			unsigned char on = 0;
			if (c >= '0' && c <= '9')
				on = digits[c - '0'];
			else if (c == '-')
				on = 0x40;
			else if (c == 'E')
				on = 0x79;
			else if (c == 'r')
				on = 0x50;
			const float t = w * 0.18f, sk = w * 0.12f;	// thickness, and the slant of an italic display
			auto skew = [&](ImVec2 q) { return ImVec2(q.x + sk * (1.0f - (q.y - p.y) / h), q.y); };
			auto seg = [&](int i, ImVec2 s, ImVec2 e) {
				// a long hexagon from s to e
				const bool across = std::fabs(e.x - s.x) > std::fabs(e.y - s.y);
				const ImVec2 d = across ? ImVec2(t * 0.5f, 0.0f) : ImVec2(0.0f, t * 0.5f), n = across ? ImVec2(0.0f, t * 0.5f) : ImVec2(t * 0.5f, 0.0f);
				const ImVec2 pts[6] = { skew(ImVec2(s.x + d.x * 0.2f, s.y + d.y * 0.2f)), skew(ImVec2(s.x + d.x + n.x, s.y + d.y + n.y)), skew(ImVec2(e.x - d.x + n.x, e.y - d.y + n.y)),
					skew(ImVec2(e.x - d.x * 0.2f, e.y - d.y * 0.2f)), skew(ImVec2(e.x - d.x - n.x, e.y - d.y - n.y)), skew(ImVec2(s.x + d.x - n.x, s.y + d.y - n.y)) };
				dl->AddConvexPolyFilled(pts, 6, (on >> i) & 1 ? lit : unlit);
			};
			const float x0 = p.x + t * 0.5f, x1 = p.x + w - t * 0.5f, y0 = p.y + t * 0.5f, ym = p.y + h * 0.5f, y1 = p.y + h - t * 0.5f;
			seg(0, ImVec2(x0, y0), ImVec2(x1, y0));
			seg(1, ImVec2(x1, y0), ImVec2(x1, ym));
			seg(2, ImVec2(x1, ym), ImVec2(x1, y1));
			seg(3, ImVec2(x0, y1), ImVec2(x1, y1));
			seg(4, ImVec2(x0, ym), ImVec2(x0, y1));
			seg(5, ImVec2(x0, y0), ImVec2(x0, ym));
			seg(6, ImVec2(x0, ym), ImVec2(x1, ym));
			dl->AddCircleFilled(ImVec2(p.x + w + t * 0.9f, y1), t * 0.6f, dot ? lit : unlit, 12);
		}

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
		// also refuses a size which is not a number: Dear ImGui crashes on it
		if (!(px >= 2.0f))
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

	void Renderer::sample_instruments(const model::Presentation& presentation, const std::function<bool(const model::Widget&)>& active)
	{
		using Kind = model::InstrumentWidget::Kind;
		for (const auto& slide : presentation.slides)
			for (const auto& widget : slide.widgets)
			{
				if (widget->type() != model::WidgetType::Instrument || !active(*widget))
					continue;
				const auto& w = static_cast<const model::InstrumentWidget&>(*widget);
				if (w.kind != Kind::Trend && w.kind != Kind::Xy && w.kind != Kind::Alarms && w.kind != Kind::Chronogram && w.kind != Kind::Kpi)
					continue;
				if (w.kind == Kind::Chronogram)
				{
					// one value per channel every 50 ms, side by side in one list; the last 15 seconds
					std::vector<float>& history = _instrument_trend[&w];
					double& last = _instrument_trend_time[&w];
					const size_t lanes = w.options.size();
					const double now = ImGui::GetTime();
					if (lanes == 0 || (!history.empty() && now - last < 0.05))
						continue;
					if (history.size() % lanes != 0)
						history.clear();		// the list of channels has changed
					for (const std::string& name : w.options)
					{
						double value = 0.0;
						if (channel_value)
							channel_value(name, value);
						history.push_back((float)value);
					}
					if (history.size() > 300 * lanes)
						history.erase(history.begin(), history.begin() + (history.size() - 300 * lanes));
					last = now;
					continue;
				}
				double raw = 0.0;
				const bool present = !w.channel.empty() && channel_value && channel_value(w.channel, raw);
				const double target = w.shown(raw, present);
				double other = 0.0;
				const bool has_other = !w.channel_y.empty() && channel_value && channel_value(w.channel_y, other);
				if (w.kind == Kind::Trend || w.kind == Kind::Kpi)
				{
					// one value each tenth of a second, the last 30 seconds
					std::vector<float>& history = _instrument_trend[&w];
					double& last = _instrument_trend_time[&w];
					const double now = ImGui::GetTime();
					if (history.empty() || now - last >= 0.1)
					{
						history.push_back((float)target);
						if (history.size() > 300)
							history.erase(history.begin(), history.begin() + (history.size() - 300));
						last = now;
					}
				}
				else if (w.kind == Kind::Xy)
				{
					const double span = w.max - w.min, up = has_other ? other * w.scale + w.offset : w.value;
					std::vector<ImVec2>& trail = _instrument_xy[&w];
					trail.push_back(ImVec2((float)std::clamp((target - w.min) / span, 0.0, 1.0), (float)std::clamp((up - w.min) / span, 0.0, 1.0)));
					if (trail.size() > 240)
						trail.erase(trail.begin(), trail.begin() + (trail.size() - 240));
				}
				else
				{
					AlarmLog& log = _instrument_alarms[&w];
					const uint32_t zone = w.zone_color(target);
					const int level = !present ? 0 : zone == 0xE5484DFFu ? 2 : zone == 0xF2A93BFFu ? 1 : 0;
					if (level > log.level)
					{
						const std::time_t now = std::time(nullptr);
						char when[16];
						std::strftime(when, sizeof(when), "%H:%M:%S", std::localtime(&now));
						log.entries.push_back({ when, level, target, false });
						if (log.entries.size() > 100)
							log.entries.erase(log.entries.begin());
					}
					log.level = level;
					const bool acking = has_other && other != 0.0;
					if (acking && !log.ack)
						for (Alarm& e : log.entries)
							e.acknowledged = true;
					log.ack = acking;
				}
			}
	}

	namespace
	{
		// The number after "key=" in the dimensions of a mechanism
		double parameter(const std::string& text, const char* key, double fallback)
		{
			const std::string find = std::string(key) + "=";
			for (size_t at = text.find(find); at != std::string::npos; at = text.find(find, at + 1))
				if (at == 0 || text[at - 1] == ' ')
					return std::strtod(text.c_str() + at + find.size(), nullptr);
			return fallback;
		}
	}

	void Renderer::draw_instrument(ImDrawList* dl, const Camera& cam, const ImVec2& lo, const ImVec2& hi, const model::InstrumentWidget& w)
	{
		using Kind = model::InstrumentWidget::Kind;
		const ImVec2 a = cam.to_screen(lo), b = cam.to_screen(hi);
		const float W = b.x - a.x, H = b.y - a.y;
		if (W < 4.0f || H < 4.0f)
			return;

		if (!w.active)
		{
			if (w.background & 0xFF)
				dl->AddRectFilled(a, b, col(w.background), std::min(W, H) * 0.06f);
			instrument_text(dl, "OFF", ImVec2(a.x + W * 0.5f, a.y + H * 0.5f), std::min(W, H) * 0.2f, W * 0.9f, col(w.color, 0.45f), 0.5f, 0.5f);
			return;
		}
		// the value: the one of the channel, else the fixed one; the needle and the bars move towards it
		double raw = 0.0;
		const bool present = !w.channel.empty() && channel_value && channel_value(w.channel, raw);
		double target = w.shown(raw, present);
		if (w.kind == Kind::Vu && !w.bus.empty())
		{
			// the peak of the bus, -60 to 0 dBFS over the scale
			std::vector<float> wave;
			float peak = 0.0f;
			if (audio_samples && audio_samples(w.bus, wave))
				for (const float s : wave)
					peak = std::max(peak, std::fabs(s));
			const double db = peak > 1e-3f ? 20.0 * std::log10((double)peak) : -60.0;
			target = w.min + (w.max - w.min) * std::clamp((db + 60.0) / 60.0, 0.0, 1.0);
		}
		const auto found = _instrument_eased.find(&w);
		double& eased = found != _instrument_eased.end() ? found->second : (_instrument_eased[&w] = target);
		if (!std::isfinite(eased))
			eased = target;
		else if (w.kind == Kind::Belt)
			eased += std::remainder(target - eased, 360.0);		// the turns add up, the driven pulley does not jump
		else
			eased += (target - eased) * std::min(1.0, (double)ImGui::GetIO().DeltaTime * 8.0);
		if (w.kind != Kind::Belt && std::fabs(target - eased) < std::fabs(w.max - w.min) * 1e-4)
			eased = target;
		// an angle may jump from 180 to -180: no easing for the mechanisms it turns
		const double v = w.kind == Kind::Crank || w.kind == Kind::Cam ? target : eased;
		const double span = w.max - w.min;
		const float t = (float)std::clamp((v - w.min) / span, 0.0, 1.0);

		const ImU32 ink = col(w.color), dim = col(w.color, 0.45f), accent = col(w.zone_color(target));
		const std::string figure = number(target, w.decimals);
		const float rounding = std::min(W, H) * 0.06f;
		if ((w.background & 0xFF) != 0 && w.kind != Kind::Meter)	// the panel meter draws its light face over it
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
				instrument_text(dl, i18n::local(w.label), ImVec2(c.x, c.y + r * 0.78f), r * 0.17f, r * 1.2f, dim, 0.5f, 0.5f);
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
			instrument_text(dl, i18n::local(w.label), ImVec2(c.x, c.y + r * 0.32f), r * 0.14f, r * 0.9f, dim, 0.5f, 0.5f);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(c.x, c.y + r * 0.6f), r * 0.2f, r * 1.0f, accent, 0.5f, 0.5f);
			const ImVec2 tip = at(t, r * 0.9f), tail = at(t, -r * 0.12f);
			dl->AddLine(tail, tip, accent, std::max(1.5f, r * 0.03f));
			dl->AddCircleFilled(c, r * 0.07f, accent);
			dl->AddCircleFilled(c, r * 0.03f, col(w.background & 0xFF ? w.background : 0x1C2230FFu));
			break;
		}
		case Kind::Vector:
		{
			const float label_h = w.label.empty() ? 0.0f : H * 0.14f;
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.75f, W * 0.9f, dim, 0.5f, 0.5f);
			std::vector<double> items;
			if (!channel_vector || !channel_vector(w.channel, items) || items.empty())
				break;
			// the scale holds min and max, widened to what the array reaches
			double low = std::min(w.min, 0.0), high = w.max;
			for (double& item : items)
				item = item * w.scale + w.offset, low = std::min(low, item), high = std::max(high, item);
			const float top = a.y + label_h + H * 0.04f, bottom = b.y - H * 0.04f, width = W * 0.92f / items.size();
			auto level = [&](double value) { return bottom - (bottom - top) * (float)((value - low) / (high - low)); };
			const float zero = level(0.0);
			for (size_t i = 0; i < items.size(); i++)
			{
				const float x = a.x + W * 0.04f + width * (float)i, y = level(items[i]);
				dl->AddRectFilled(ImVec2(x + width * 0.1f, std::min(y, zero)), ImVec2(x + width * 0.9f, std::max(std::max(y, zero), std::min(y, zero) + 1.0f)), col(w.zone_color(items[i])));
			}
			break;
		}
		case Kind::Analyzer:
		{
			std::vector<float> wave;
			if (!audio_samples || w.bus.empty() || !audio_samples(w.bus, wave) || wave.empty())
				wave.assign(2048, 0.0f);
			const size_t n = wave.size();				// a power of two
			float peak = 0.0f;
			double sum = 0.0;
			for (const float s : wave)
				peak = std::max(peak, std::fabs(s)), sum += (double)s * s;
			const double now = ImGui::GetTime();
			if (peak >= 0.999f)
				_analyzer_clip[&w] = now;
			const auto clip = _analyzer_clip.find(&w);
			const bool clipped = clip != _analyzer_clip.end() && now - clip->second < 2.0;
			const float label_h = w.label.empty() ? 0.0f : H * 0.12f;
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.75f, W * 0.9f, dim, 0.5f, 0.5f);

			// peak and RMS from -60 dB to 0, then the clipping light
			auto decibels = [](double v) { return v > 1e-6 ? 20.0 * std::log10(v) : -120.0; };
			const float row = (H - label_h) * 0.11f;
			const double levels[2] = { decibels(peak), decibels(std::sqrt(sum / (double)n)) };
			for (int i = 0; i < 2; i++)
			{
				const float y = a.y + label_h + row * (i + 0.7f), left = a.x + W * 0.18f, right = a.x + W * 0.76f;
				instrument_text(dl, i == 0 ? "PEAK" : "RMS", ImVec2(a.x + W * 0.04f, y), row * 0.6f, W * 0.12f, ink, 0.0f, 0.5f);
				dl->AddRectFilled(ImVec2(left, y - row * 0.3f), ImVec2(right, y + row * 0.3f), col(w.color, 0.12f));
				const float filled = (float)std::clamp((levels[i] + 60.0) / 60.0, 0.0, 1.0);
				dl->AddRectFilled(ImVec2(left, y - row * 0.3f), ImVec2(left + (right - left) * filled, y + row * 0.3f), col(levels[i] > -3.0 ? 0xF0504BFFu : w.accent));
				char text[24];
				std::snprintf(text, sizeof text, levels[i] > -100.0 ? "%.1f dB" : "- dB", levels[i]);
				instrument_text(dl, text, ImVec2(a.x + W * 0.96f, y), row * 0.6f, W * 0.18f, ink, 1.0f, 0.5f);
			}
			instrument_text(dl, "CLIP", ImVec2(a.x + W * 0.96f, a.y + label_h + row * 2.7f), row * 0.6f, W * 0.2f, clipped ? col(0xF0504BFFu) : col(w.color, 0.2f), 1.0f, 0.5f);

			const auto levels_of = spectrum(wave);
			const float top = a.y + label_h + row * 3.2f, bottom = b.y - H * 0.04f, width = W * 0.92f / levels_of.size();
			for (size_t i = 0; i < levels_of.size(); i++)
			{
				const float height = (bottom - top) * levels_of[i];
				const float x = a.x + W * 0.04f + width * i;
				dl->AddRectFilled(ImVec2(x + width * 0.1f, bottom - std::max(height, 1.0f)), ImVec2(x + width * 0.9f, bottom), accent);
			}
			break;
		}
		case Kind::Scope:
		{
			std::vector<float> wave;
			if (!audio_samples || w.bus.empty() || !audio_samples(w.bus, wave) || wave.empty())
				wave.assign(2048, 0.0f);
			const float label_h = w.label.empty() ? 0.0f : H * 0.12f;
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.75f, W * 0.9f, dim, 0.5f, 0.5f);
			const float left = a.x + W * 0.04f, right = a.x + W * 0.96f, top = a.y + label_h + H * 0.04f, bottom = b.y - H * 0.04f;
			const float middle = (top + bottom) * 0.5f, half = (bottom - top) * 0.5f;
			for (int i = 0; i <= 8; i++)
				dl->AddLine(ImVec2(left + (right - left) * i / 8.0f, top), ImVec2(left + (right - left) * i / 8.0f, bottom), col(w.color, 0.1f));
			for (int i = 0; i <= 4; i++)
				dl->AddLine(ImVec2(left, top + half * i * 0.5f), ImVec2(right, top + half * i * 0.5f), col(w.color, i == 2 ? 0.3f : 0.1f));
			// the trace starts on a rising edge, so a steady sound stands still
			const size_t shown = wave.size() / 2;
			size_t start = 0;
			for (size_t i = 1; i + shown <= wave.size(); i++)
				if (wave[i - 1] <= 0.0f && wave[i] > 0.0f) { start = i; break; }
			std::vector<ImVec2> points(shown);
			for (size_t i = 0; i < shown; i++)
				points[i] = ImVec2(left + (right - left) * i / (shown - 1), middle - half * std::clamp((float)(wave[start + i] * w.scale), -1.0f, 1.0f));
			dl->AddPolyline(points.data(), (int)points.size(), accent, ImDrawFlags_None, std::max(1.0f, H * 0.008f));
			char text[24];
			std::snprintf(text, sizeof text, "%.0f ms", shown / 44.1);
			instrument_text(dl, text, ImVec2(right, bottom - H * 0.05f), H * 0.07f, W * 0.3f, dim, 1.0f, 0.5f);
			break;
		}
		case Kind::Spectrogram:
		{
			const float label_h = w.label.empty() ? 0.0f : H * 0.12f;
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.75f, W * 0.9f, dim, 0.5f, 0.5f);
			constexpr size_t kept = 120;
			History& history = _spectrograms[&w];
			const double now = ImGui::GetTime();
			// 20 columns a second, however often the widget is drawn
			if (now - history.time >= 0.05 || history.columns.empty())
			{
				history.time = now;
				std::vector<float> wave;
				std::array<uint8_t, 48> column{};
				if (audio_samples && !w.bus.empty() && audio_samples(w.bus, wave) && !wave.empty())
				{
					const auto levels = spectrum(wave);
					for (size_t i = 0; i < column.size(); i++)
						column[i] = (uint8_t)(levels[i] * 255.0f);
				}
				history.columns.push_back(column);
				if (history.columns.size() > kept)
					history.columns.pop_front();
			}
			// time runs to the right, the frequencies go up, the level lights the accent colour up to white
			const float left = a.x + W * 0.04f, right = a.x + W * 0.96f, top = a.y + label_h + H * 0.04f, bottom = b.y - H * 0.04f;
			const float cw = (right - left) / kept, ch = (bottom - top) / 48.0f;
			dl->AddRectFilled(ImVec2(left, top), ImVec2(right, bottom), col(w.color, 0.06f));
			for (size_t x = 0; x < history.columns.size(); x++)
			{
				const float at = right - cw * (float)(history.columns.size() - x);
				for (int i = 0; i < 48; i++)
				{
					// the faintest third stays dark, so the tones stand out of the leakage around them
					const float level = std::max(history.columns[x][i] / 255.0f * 1.5f - 0.5f, 0.0f);
					if (level < 0.05f)
						continue;
					const float white = std::max(level * 2.0f - 1.0f, 0.0f);
					auto mix = [&](int shift) { const float c = (float)((w.accent >> shift) & 0xFF); return (int)(c + (255.0f - c) * white); };
					dl->AddRectFilled(ImVec2(at, bottom - ch * (i + 1)), ImVec2(at + cw, bottom - ch * i),
						IM_COL32(mix(24), mix(16), mix(8), (int)(255.0f * std::min(level * 1.6f, 1.0f))));
				}
			}
			break;
		}
		case Kind::Table:
		{
			const float label_h = w.label.empty() ? 0.0f : std::min(H * 0.16f, W * 0.1f);
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.7f, W * 0.9f, dim, 0.5f, 0.5f);
			const int count = (int)w.options.size();
			if (count == 0)
				break;
			// the rows share the height, up to a readable size
			const float row_h = std::min((H - label_h) * 0.96f / count, H * 0.16f);
			for (int i = 0; i < count; i++)
			{
				const float y = a.y + label_h + (H - label_h) * 0.02f + row_h * (i + 0.5f);
				if (i % 2 == 0)
					dl->AddRectFilled(ImVec2(a.x + W * 0.02f, y - row_h * 0.5f), ImVec2(a.x + W * 0.98f, y + row_h * 0.5f), col(w.color, 0.07f));
				double shown = 0.0;
				const bool known = channel_value && channel_value(w.options[i], shown);
				shown = shown * w.scale + w.offset;
				std::string text = known ? number(shown, w.decimals) : "-";
				if (known && !w.unit.empty())
					text += " " + w.unit;
				instrument_text(dl, w.options[i], ImVec2(a.x + W * 0.06f, y), row_h * 0.55f, W * 0.55f, ink, 0.0f, 0.5f);
				instrument_text(dl, text, ImVec2(a.x + W * 0.94f, y), row_h * 0.55f, W * 0.3f, col(known ? w.zone_color(shown) : w.color), 1.0f, 0.5f);
			}
			break;
		}
		case Kind::Formatted:
		case Kind::Positions:
		{
			const float label_h = w.label.empty() ? 0.0f : H * 0.22f;
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.7f, W * 0.9f, dim, 0.5f, 0.5f);
			const float mid = a.y + label_h + (H - label_h) * 0.5f;
			if (w.kind == Kind::Formatted)
			{
				std::string text = w.format;
				const long long whole = std::llround(std::clamp(v, -9.0e15, 9.0e15));
				auto put = [&](const char* mark, const std::string& by) {
					for (size_t at = 0; (at = text.find(mark, at)) != std::string::npos; at += by.size())
						text.replace(at, std::strlen(mark), by);
				};
				char hex[32], time[32];
				std::snprintf(hex, sizeof hex, "%llX", (unsigned long long)whole);
				std::string bits;
				for (unsigned long long rest = (unsigned long long)whole; rest != 0 || bits.empty(); rest >>= 1)
					bits.insert(bits.begin(), (char)('0' + (rest & 1)));
				const long long seconds = whole < 0 ? -whole : whole;
				if (seconds >= 3600)
					std::snprintf(time, sizeof time, "%lld:%02lld:%02lld", seconds / 3600, seconds / 60 % 60, seconds % 60);
				else
					std::snprintf(time, sizeof time, "%02lld:%02lld", seconds / 60, seconds % 60);
				put("{}", figure);
				put("{x}", hex);
				put("{b}", bits);
				put("{t}", (whole < 0 ? "-" : "") + std::string(time));
				instrument_text(dl, text, ImVec2(a.x + W * 0.5f, mid), (H - label_h) * 0.5f, W * 0.92f, accent, 0.5f, 0.5f);
				break;
			}
			const int count = (int)w.options.size();
			if (count == 0)
				break;
			// side by side when the widget is wide, else one under another
			const bool across = W >= H - label_h;
			const float cell_w = across ? W * 0.94f / count : W * 0.9f, cell_h = across ? (H - label_h) * 0.55f : (H - label_h) * 0.94f / count;
			const int at = v >= -0.5 && v < count - 0.5 ? (int)std::llround(v) : -1;
			for (int i = 0; i < count; i++)
			{
				const ImVec2 c = across ? ImVec2(a.x + W * 0.03f + cell_w * (i + 0.5f), mid) : ImVec2(a.x + W * 0.5f, a.y + label_h + (H - label_h) * 0.03f + cell_h * (i + 0.5f));
				const ImVec2 half(cell_w * 0.46f, cell_h * 0.44f);
				dl->AddRectFilled(ImVec2(c.x - half.x, c.y - half.y), ImVec2(c.x + half.x, c.y + half.y), i == at ? col(w.accent) : col(w.color, 0.1f), half.y * 0.5f);
				instrument_text(dl, w.options[i], c, cell_h * 0.42f, cell_w * 0.85f, i == at ? col(0x10131AFFu) : dim, 0.5f, 0.5f);
			}
			break;
		}
		case Kind::Digital:
		{
			// a low and wide display holds on one line: its label, then the figures and the unit
			if (W > H * 3.0f && !w.label.empty())
			{
				const float text = H * 0.45f, pad = H * 0.35f;
				const std::string shown = w.unit.empty() ? figure : figure + " " + w.unit;
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + pad, a.y + H * 0.5f), text, W * 0.65f, dim, 0.0f, 0.5f);
				instrument_text(dl, shown, ImVec2(b.x - pad, a.y + H * 0.5f), text, W * 0.3f, accent, 1.0f, 0.5f);
				break;
			}
			// the figures in the colour of the zone, the unit after them, the label above
			const float label_h = w.label.empty() ? 0.0f : H * 0.22f;
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.7f, W * 0.9f, dim, 0.5f, 0.5f);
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
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + H * 0.05f), H * 0.055f, W * 0.95f, dim, 0.5f, 0.5f);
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
				instrument_text(dl, i18n::local(w.label), ImVec2(p.x, a.y + H * 0.2f), text_h * 0.6f, W * 0.6f, dim, 0.0f, 0.5f);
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
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, b.y - H * 0.05f), text_h * 0.8f, W * 0.95f, dim, 0.5f, 0.5f);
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
				instrument_text(dl, i18n::local(w.label), ImVec2(c.x, b.y - label_h * 0.5f), label_h * 0.65f, W * 0.95f, ink, 0.5f, 0.5f);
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
			instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + H * 0.8f), H * 0.11f, W * 0.84f, col(0xEBEBF0FFu), 0.5f, 0.5f);
			// the zone colour as a small lamp beside the label
			if (w.use_warn || w.use_alarm)
				dl->AddCircleFilled(ImVec2(b.x - W * 0.1f, a.y + H * 0.8f), std::min(W, H) * 0.035f, accent);
			break;
		}
		case Kind::Panel:
		{
			// a panel meter: a light face in its case, a scale of 100 degrees over a pivot near the bottom, the unit in large
			const ImVec2 p(a.x + W * 0.05f, a.y + H * 0.05f), q(b.x - W * 0.05f, b.y - H * 0.05f);
			const float fw = q.x - p.x, fh = q.y - p.y;
			dl->AddRectFilled(p, q, IM_COL32(242, 238, 224, 255), rounding * 0.5f);
			const ImU32 face_ink = IM_COL32(30, 32, 36, 255), face_dim = IM_COL32(30, 32, 36, 140);
			const ImVec2 c(p.x + fw * 0.5f, q.y - fh * 0.1f);
			const float r = std::min(fw * 0.5f, fh * 0.62f);
			const float half = pi * 50.0f / 180.0f, start = -pi * 0.5f - half, sweep = half * 2.0f;
			auto at = [&](float f, float radius) { const float ang = start + sweep * f; return ImVec2(c.x + std::cos(ang) * radius, c.y + std::sin(ang) * radius); };
			for (const auto& [f, g, c2] : zones)
				if (g > f)
				{
					dl->PathArcTo(c, r * 0.95f, start + sweep * f, start + sweep * g, 24);
					dl->PathStroke(c2, ImDrawFlags_None, r * 0.05f);
				}
			dl->PathArcTo(c, r, start, start + sweep, 48);
			dl->PathStroke(face_ink, ImDrawFlags_None, std::max(1.0f, r * 0.012f));
			const double step = nice_step(span, 5), first = std::ceil(w.min / step - 1e-9) * step;
			for (double m = first; m <= w.max + step * 1e-6; m += step)
			{
				const float f = (float)((m - w.min) / span);
				dl->AddLine(at(f, r), at(f, r * 1.09f), face_ink, std::max(1.0f, r * 0.014f));
				instrument_text(dl, tick_text(m), at(f, r * 1.19f), r * 0.1f, r * 0.3f, face_ink, 0.5f, 0.5f);
				for (int k = 1; k < 10; k++)
				{
					const float g = (float)((m + step * k / 10.0 - w.min) / span);
					if (g <= 1.0f)
						dl->AddLine(at(g, r), at(g, r * (k == 5 ? 1.06f : 1.035f)), face_ink, std::max(1.0f, r * 0.007f));
				}
			}
			instrument_text(dl, w.unit, ImVec2(c.x, c.y - r * 0.42f), r * 0.28f, fw * 0.5f, face_ink, 0.5f, 0.5f);
			instrument_text(dl, i18n::local(w.label), ImVec2(p.x + fw * 0.06f, q.y - fh * 0.08f), r * 0.1f, fw * 0.4f, face_dim, 0.0f, 0.5f);
			dl->AddLine(c, at(t, r * 1.05f), col(w.accent), std::max(1.5f, r * 0.018f));
			dl->AddCircleFilled(c, r * 0.06f, face_ink);
			break;
		}
		case Kind::Tank:
		{
			// a vessel whose liquid rises with the value, a wave on its surface, the scale on its left
			const float top = a.y + H * (w.label.empty() ? 0.16f : 0.22f), bottom = b.y - H * 0.05f;
			const ImVec2 p(a.x + W * 0.3f, top), q(b.x - W * 0.1f, bottom);
			const float vr = (q.x - p.x) * 0.08f;
			dl->AddRectFilled(p, q, col(w.color, 0.1f), vr);
			const float level = q.y - (q.y - p.y) * t;
			if (t > 0.0f)
			{
				// the surface: a slow wave
				const double time = ImGui::GetTime();
				dl->PathLineTo(ImVec2(p.x, q.y - vr));
				for (int k = 0; k <= 24; k++)
				{
					const float x = p.x + (q.x - p.x) * k / 24.0f;
					dl->PathLineTo(ImVec2(x, std::min(q.y - vr, level + std::sin((float)time * 2.0f + k * 0.6f) * H * 0.008f)));
				}
				dl->PathLineTo(ImVec2(q.x, q.y - vr));
				dl->PathFillConvex(accent);
				dl->AddRectFilled(ImVec2(p.x, std::max(level, q.y - vr * 2.0f)), q, accent, vr, ImDrawFlags_RoundCornersBottom);
			}
			dl->AddRect(p, q, col(w.color, 0.5f), vr, 0, std::max(1.0f, W * 0.012f));
			for (const auto& [f, g, c2] : zones)
				dl->AddRectFilled(ImVec2(p.x - W * 0.05f, q.y - (q.y - p.y) * g), ImVec2(p.x - W * 0.025f, q.y - (q.y - p.y) * f), c2);
			const double step = nice_step(span, 5), first = std::ceil(w.min / step - 1e-9) * step;
			for (double m = first; m <= w.max + step * 1e-6; m += step)
			{
				const float y = q.y - (q.y - p.y) * (float)((m - w.min) / span);
				dl->AddLine(ImVec2(p.x - W * 0.02f, y), ImVec2(p.x, y), ink, std::max(1.0f, W * 0.008f));
				instrument_text(dl, tick_text(m), ImVec2(p.x - W * 0.07f, y), std::min(W * 0.08f, H * 0.05f), W * 0.2f, ink, 1.0f, 0.5f);
			}
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + H * 0.05f), H * 0.055f, W * 0.95f, dim, 0.5f, 0.5f);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(a.x + W * 0.5f, a.y + H * (w.label.empty() ? 0.07f : 0.13f)), H * 0.07f, W * 0.95f, accent, 0.5f, 0.5f);
			break;
		}
		case Kind::Trend:
		{
			// a recorder: one value each tenth of a second, the last 30 seconds from left to right
			const std::vector<float>& history = _instrument_trend[&w];
			const float head = std::min(H * 0.18f, W * 0.08f);
			const ImVec2 p(a.x + W * 0.04f, a.y + head * 1.4f), q(b.x - W * 0.04f, b.y - H * 0.06f);
			instrument_text(dl, i18n::local(w.label), ImVec2(p.x, a.y + head * 0.7f), head * 0.6f, W * 0.55f, dim, 0.0f, 0.5f);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(q.x, a.y + head * 0.7f), head * 0.8f, W * 0.45f, accent, 1.0f, 0.5f);
			const float gh = q.y - p.y, gw = q.x - p.x;
			for (const auto& [f, g, c2] : zones)
				dl->AddRectFilled(ImVec2(p.x, q.y - gh * g), ImVec2(q.x, q.y - gh * f), (c2 & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 40));
			for (int k = 0; k <= 4; k++)
				dl->AddLine(ImVec2(p.x, p.y + gh * k / 4.0f), ImVec2(q.x, p.y + gh * k / 4.0f), col(w.color, 0.12f), 1.0f);
			for (int k = 0; k <= 6; k++)
				dl->AddLine(ImVec2(p.x + gw * k / 6.0f, p.y), ImVec2(p.x + gw * k / 6.0f, q.y), col(w.color, 0.08f), 1.0f);
			instrument_text(dl, tick_text(w.max), ImVec2(p.x + W * 0.01f, p.y), head * 0.45f, W * 0.3f, dim, 0.0f, 0.0f);
			instrument_text(dl, tick_text(w.min), ImVec2(p.x + W * 0.01f, q.y), head * 0.45f, W * 0.3f, dim, 0.0f, 1.0f);
			const int n = (int)history.size();
			std::vector<ImVec2> points;
			for (int k = 0; k < n; k++)
			{
				const float f = (float)std::clamp((history[k] - w.min) / span, 0.0, 1.0);
				points.push_back(ImVec2(q.x - gw * (n - 1 - k) / 299.0f, q.y - gh * f));
			}
			if (points.size() > 1)
				dl->AddPolyline(points.data(), (int)points.size(), accent, ImDrawFlags_None, std::max(1.5f, H * 0.012f));
			if (!points.empty())
				dl->AddCircleFilled(points.back(), std::max(2.0f, H * 0.018f), accent);
			break;
		}
		case Kind::Chronogram:
		{
			// a lane per channel, its steps from left to right; each lane takes the scale of its own values, at least 0 to 1
			const std::vector<float>& history = _instrument_trend[&w];
			const int lanes = (int)w.options.size();
			const float head = w.label.empty() ? H * 0.02f : std::min(H * 0.14f, W * 0.07f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.04f, a.y + head * 0.7f), head * 0.6f, W * 0.9f, dim, 0.0f, 0.5f);
			if (lanes == 0 || history.size() % (size_t)lanes != 0)
				break;
			const int n = (int)history.size() / lanes;
			const float x0 = a.x + W * 0.18f, x1 = b.x - W * 0.09f, top = a.y + head * 1.3f;
			const float lane_h = (b.y - H * 0.04f - top) / lanes, px = std::min(lane_h * 0.45f, W * 0.045f);
			for (int k = 0; k <= 6; k++)
				dl->AddLine(ImVec2(x0 + (x1 - x0) * k / 6.0f, top), ImVec2(x0 + (x1 - x0) * k / 6.0f, top + lane_h * lanes), col(w.color, 0.08f), 1.0f);
			for (int i = 0; i < lanes; i++)
			{
				const float y = top + lane_h * i, low_y = y + lane_h * 0.82f, high_y = y + lane_h * 0.18f;
				float low = 0.0f, high = 1.0f;
				for (int k = 0; k < n; k++)
					low = std::min(low, history[k * lanes + i]), high = std::max(high, history[k * lanes + i]);
				instrument_text(dl, w.options[i], ImVec2(a.x + W * 0.02f, y + lane_h * 0.5f), px, W * 0.15f, dim, 0.0f, 0.5f);
				dl->AddLine(ImVec2(x0, low_y), ImVec2(x1, low_y), col(w.color, 0.12f), 1.0f);
				std::vector<ImVec2> points;
				for (int k = 0; k < n; k++)
				{
					const float x = x1 - (x1 - x0) * (n - 1 - k) / 299.0f;
					const float level = low_y - (low_y - high_y) * (history[k * lanes + i] - low) / (high - low);
					if (!points.empty() && points.back().y != level)
						points.push_back(ImVec2(x, points.back().y));		// a step, not a slope
					points.push_back(ImVec2(x, level));
				}
				if (points.size() > 1)
					dl->AddPolyline(points.data(), (int)points.size(), accent, ImDrawFlags_None, std::max(1.0f, lane_h * 0.04f));
				if (n > 0)
				{
					char now[24];
					std::snprintf(now, sizeof(now), "%g", history[(n - 1) * lanes + i]);
					instrument_text(dl, now, ImVec2(b.x - W * 0.02f, y + lane_h * 0.5f), px, W * 0.07f, accent, 1.0f, 0.5f);
				}
			}
			break;
		}
		case Kind::Kpi:
		{
			// the figure, its gap to the target, and its course over the last 30 seconds
			instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + H * 0.11f), H * 0.11f, W * 0.9f, dim, 0.5f, 0.5f);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(a.x + W * 0.5f, a.y + H * 0.36f), H * 0.27f, W * 0.9f, ink, 0.5f, 0.5f);
			double goal = w.threshold;
			if (!w.channel_y.empty() && channel_value)
				channel_value(w.channel_y, goal);
			const bool reached = target >= goal;
			const ImU32 tone = col(reached ? 0x3FBF7FFFu : 0xE5484DFFu);
			if (goal != 0.0)
			{
				char gap[32];
				std::snprintf(gap, sizeof(gap), "%+.1f %%", (target - goal) / std::fabs(goal) * 100.0);
				instrument_text(dl, gap, ImVec2(a.x + W * 0.5f, a.y + H * 0.58f), H * 0.12f, W * 0.9f, tone, 0.5f, 0.5f);
			}
			const std::vector<float>& history = _instrument_trend[&w];
			if (history.size() > 1)
			{
				float low = history[0], high = history[0];
				for (float value : history)
					low = std::min(low, value), high = std::max(high, value);
				const float x0 = a.x + W * 0.06f, x1 = b.x - W * 0.06f, y0 = a.y + H * 0.68f, y1 = b.y - H * 0.07f;
				std::vector<ImVec2> points;
				for (size_t k = 0; k < history.size(); k++)
				{
					const float level = high > low ? (history[k] - low) / (high - low) : 0.5f;
					points.push_back(ImVec2(x0 + (x1 - x0) * k / (history.size() - 1), y1 - (y1 - y0) * level));
				}
				dl->AddPolyline(points.data(), (int)points.size(), tone, ImDrawFlags_None, std::max(1.0f, H * 0.012f));
			}
			break;
		}
		case Kind::AlarmMap:
		{
			// a tile per channel: red from the alarm, orange from the warning, else green; without limits, red when not 0
			const int n = (int)w.options.size();
			const float head = w.label.empty() ? 0.0f : H * 0.12f;
			if (head > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + head * 0.6f), head * 0.65f, W * 0.95f, dim, 0.5f, 0.5f);
			if (n == 0)
				break;
			const int columns = std::max(1, (int)std::ceil(std::sqrt(n * W / std::max(H - head, 1.0f) * 0.6f)));
			const int rows = (n + columns - 1) / columns;
			const float cw = W / columns, ch = (H - head) / rows;
			for (int i = 0; i < n; i++)
			{
				double value = 0.0;
				const bool present = channel_value && channel_value(w.options[i], value);
				const bool limits = w.use_warn || w.use_alarm;
				const uint32_t state = !present ? 0x55607AFFu : (w.use_alarm && value >= w.alarm) || (!limits && value != 0.0) ? 0xE5484DFFu : w.use_warn && value >= w.warn ? 0xF2A93BFFu : 0x2F9E6AFFu;
				const ImVec2 p(a.x + (i % columns) * cw + cw * 0.04f, a.y + head + (i / columns) * ch + ch * 0.05f), q(p.x + cw * 0.92f, p.y + ch * 0.9f);
				dl->AddRectFilled(p, q, col(state), std::min(cw, ch) * 0.08f);
				char figure_[32];
				std::snprintf(figure_, sizeof(figure_), "%.6g", value);
				instrument_text(dl, w.options[i], ImVec2((p.x + q.x) * 0.5f, p.y + ch * 0.3f), ch * 0.22f, cw * 0.85f, IM_COL32_WHITE, 0.5f, 0.5f);
				instrument_text(dl, present ? figure_ : "?", ImVec2((p.x + q.x) * 0.5f, p.y + ch * 0.62f), ch * 0.3f, cw * 0.85f, IM_COL32_WHITE, 0.5f, 0.5f);
			}
			break;
		}
		case Kind::Horizon:
		{
			double pitch = 0.0, roll = 0.0;
			if (channel_value && !w.channel.empty())
				channel_value(w.channel, pitch);
			if (channel_value && !w.channel_y.empty())
				channel_value(w.channel_y, roll);
			const ImVec2 c(a.x + W * 0.5f, a.y + H * 0.5f);
			const float r = std::min(W, H) * 0.45f, turn = float(roll * 3.14159265 / 180.0);
			const float cs = std::cos(turn), sn = std::sin(turn);
			// height of the horizon in the disc, 30 degrees of pitch reach the edge
			const float level = std::clamp(float(pitch / 30.0), -1.2f, 1.2f) * r;
			auto at = [&](float x, float y) { return ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs); };
			dl->AddCircleFilled(c, r, IM_COL32(58, 130, 200, 255), 72);
			if (level < r)
			{
				std::vector<ImVec2> ground;
				const float from = level <= -r ? -1.5707963f : std::asin(level / r);
				for (int i = 0; i <= 36; i++)
				{
					const float angle = from + (3.14159265f - 2.0f * from) * i / 36.0f;
					ground.push_back(at(std::cos(angle) * r, std::sin(angle) * r));
				}
				dl->AddConvexPolyFilled(ground.data(), (int)ground.size(), IM_COL32(140, 96, 58, 255));
			}
			for (int step = -2; step <= 2; step++)
			{
				const float y = level - step * r / 3.0f, half = step == 0 ? r : r * (step % 2 ? 0.15f : 0.25f);
				if (std::fabs(y) < r * 0.9f)
				{
					const float x = std::min(half, std::sqrt(r * r - y * y));
					dl->AddLine(at(-x, y), at(x, y), IM_COL32_WHITE, std::max(1.0f, r * 0.015f));
				}
			}
			dl->AddCircle(c, r, ink, 72, std::max(1.5f, r * 0.03f));
			dl->AddLine(ImVec2(c.x - r * 0.45f, c.y), ImVec2(c.x - r * 0.12f, c.y), IM_COL32(255, 200, 60, 255), std::max(2.0f, r * 0.04f));
			dl->AddLine(ImVec2(c.x + r * 0.12f, c.y), ImVec2(c.x + r * 0.45f, c.y), IM_COL32(255, 200, 60, 255), std::max(2.0f, r * 0.04f));
			dl->AddCircleFilled(c, std::max(2.0f, r * 0.04f), IM_COL32(255, 200, 60, 255));
			break;
		}
		case Kind::Equation:
			view::draw_equation(dl, w.format, a, b, H * 0.3f, ink);
			break;
		case Kind::Calendar:
		{
			const std::time_t moment = std::time(nullptr);
			const std::tm today = *std::localtime(&moment);
			const int year = today.tm_year + 1900, month = today.tm_mon;
			const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
			const int lengths[] = { 31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
			const int first = ((today.tm_wday - (today.tm_mday - 1)) % 7 + 7 + 6) % 7;		// Monday is 0
			char title[32];
			std::snprintf(title, sizeof(title), "%02d / %d", month + 1, year);
			instrument_text(dl, w.label.empty() ? title : w.label + "  " + title, ImVec2(a.x + W * 0.5f, a.y + H * 0.08f), H * 0.09f, W * 0.95f, ink, 0.5f, 0.5f);
			const float cw = W / 7.0f, ch = H * 0.6f / 6.0f, top = a.y + H * 0.17f;
			std::vector<std::string> notes;
			for (int day = 1; day <= lengths[month]; day++)
			{
				const int place = first + day - 1;
				const ImVec2 c(a.x + (place % 7 + 0.5f) * cw, top + (place / 7 + 0.5f) * ch);
				char date[40];							// room for any int, as GCC checks
				std::snprintf(date, sizeof(date), "%04d-%02d-%02d", year, month + 1, day);
				bool marked = false;
				for (const std::string& option : w.options)
					if (option.rfind(date, 0) == 0)
					{
						marked = true;
						notes.push_back(std::to_string(day) + (option.size() > 10 ? " \xc2\xb7" + option.substr(10) : std::string()));
					}
				if (marked)
					dl->AddCircleFilled(c, std::min(cw, ch) * 0.45f, col(w.accent, 0.45f));
				if (day == today.tm_mday)
					dl->AddCircle(c, std::min(cw, ch) * 0.47f, accent, 32, std::max(1.5f, H * 0.008f));
				instrument_text(dl, std::to_string(day), c, ch * 0.55f, cw * 0.8f, place % 7 > 4 ? dim : ink, 0.5f, 0.5f);
			}
			for (size_t i = 0; i < notes.size() && i < 4; i++)
				instrument_text(dl, notes[i], ImVec2(a.x + W * 0.05f, a.y + H * (0.8f + i * 0.055f)), H * 0.045f, W * 0.9f, dim, 0.0f, 0.5f);
			break;
		}
		case Kind::Compass:
		{
			// a rose: N at the top, the needle turns once from the minimum to the maximum (0 to 360 by default)
			const float label_h = w.label.empty() ? 0.0f : H * 0.14f;
			const ImVec2 c(a.x + W * 0.5f, a.y + (H - label_h) * 0.5f);
			const float r = std::min(W, H - label_h) * 0.42f;
			dl->AddCircle(c, r, dim, 64, std::max(1.0f, r * 0.02f));
			for (int k = 0; k < 72; k++)
			{
				const float ang = -pi * 0.5f + k * pi / 36.0f;
				const float in = k % 18 == 0 ? 0.82f : k % 6 == 0 ? 0.88f : 0.94f;
				dl->AddLine(ImVec2(c.x + std::cos(ang) * r * in, c.y + std::sin(ang) * r * in), ImVec2(c.x + std::cos(ang) * r, c.y + std::sin(ang) * r), k % 6 == 0 ? ink : dim, std::max(1.0f, r * (k % 18 == 0 ? 0.025f : 0.01f)));
			}
			const char* points[] = { "N", "E", "S", "W" };
			for (int k = 0; k < 4; k++)
			{
				const float ang = -pi * 0.5f + k * pi * 0.5f;
				instrument_text(dl, points[k], ImVec2(c.x + std::cos(ang) * r * 0.66f, c.y + std::sin(ang) * r * 0.66f), r * 0.17f, r * 0.4f, k == 0 ? col(0xE5484DFFu) : ink, 0.5f, 0.5f);
			}
			// the needle: a long diamond, its point in the accent colour
			const float ang = -pi * 0.5f + t * 2.0f * pi;
			const ImVec2 dir(std::cos(ang), std::sin(ang)), side(-dir.y, dir.x);
			const ImVec2 tip(c.x + dir.x * r * 0.78f, c.y + dir.y * r * 0.78f), tail(c.x - dir.x * r * 0.5f, c.y - dir.y * r * 0.5f);
			const ImVec2 l(c.x + side.x * r * 0.07f, c.y + side.y * r * 0.07f), rr(c.x - side.x * r * 0.07f, c.y - side.y * r * 0.07f);
			dl->AddTriangleFilled(tip, l, rr, accent);
			dl->AddTriangleFilled(tail, rr, l, dim);
			dl->AddCircleFilled(c, r * 0.05f, ink);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(c.x, c.y + r * 0.3f), r * 0.14f, r, accent, 0.5f, 0.5f);
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(c.x, b.y - label_h * 0.5f), label_h * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Segments:
		{
			// the figures of a seven-segment display, the unlit segments faint behind them, the label and the unit beside
			const float label_h = w.label.empty() ? 0.0f : H * 0.2f;
			std::string text = number(target, w.decimals);
			if (target > w.max || target < w.min)
				text = "Err";
			// as many places as the widest value of the scale needs, so that the figures do not move
			const size_t places = std::max({ number(w.max, w.decimals).size(), number(w.min, w.decimals).size(), (size_t)1 }) - (w.decimals > 0 ? 1 : 0);
			std::vector<std::pair<char, bool>> cells;
			for (char ch : text)
				if (ch == '.' && !cells.empty())
					cells.back().second = true;
				else
					cells.push_back({ ch == 'E' ? 'E' : ch, false });
			while (cells.size() < places)
				cells.insert(cells.begin(), { ' ', false });
			const float unit_w = w.unit.empty() ? 0.0f : W * 0.14f;
			const float room_w = W * 0.9f - unit_w, room_h = (H - label_h) * 0.7f;
			const float cw = std::min(room_w / (cells.size() * 1.45f), room_h * 0.55f), ch = cw / 0.55f;
			const float total = cells.size() * cw * 1.45f;
			const float x = a.x + (W - total - unit_w) * 0.5f, y = a.y + label_h + (H - label_h - ch) * 0.5f;
			const ImU32 faint = col(w.zone_color(target), 0.07f);
			for (size_t k = 0; k < cells.size(); k++)
				seven_segments(dl, cells[k].first, ImVec2(x + k * cw * 1.45f, y), cw, ch, accent, faint, cells[k].second);
			if (!w.unit.empty())
				instrument_text(dl, w.unit, ImVec2(x + total + unit_w * 0.15f, y + ch), ch * 0.3f, unit_w, dim, 0.0f, 1.0f);
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.6f), label_h * 0.6f, W * 0.9f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Xy:
		{
			// a green screen with its graticule; the spot at (channel, channel_y), its last positions fading behind it
			const std::vector<ImVec2>& trail = _instrument_xy[&w];
			double ry = 0.0;
			const bool has_y = !w.channel_y.empty() && channel_value && channel_value(w.channel_y, ry);
			const double ty = has_y ? ry * w.scale + w.offset : w.value;
			const float fx = (float)std::clamp((target - w.min) / span, 0.0, 1.0), fy = (float)std::clamp((ty - w.min) / span, 0.0, 1.0);
			const float label_h = w.label.empty() ? 0.0f : H * 0.12f;
			const float side = std::min(W * 0.92f, (H - label_h) * 0.92f);
			const ImVec2 p(a.x + (W - side) * 0.5f, a.y + label_h + (H - label_h - side) * 0.5f), q(p.x + side, p.y + side);
			dl->AddRectFilled(p, q, IM_COL32(10, 22, 16, 255), side * 0.04f);
			const ImU32 grid = IM_COL32(60, 120, 80, 90), green = (w.accent == 0x5AA0FFFFu) ? IM_COL32(90, 255, 140, 255) : accent;
			for (int k = 1; k < 8; k++)
			{
				const float f = k / 8.0f;
				dl->AddLine(ImVec2(p.x + side * f, p.y), ImVec2(p.x + side * f, q.y), k == 4 ? IM_COL32(60, 120, 80, 170) : grid, 1.0f);
				dl->AddLine(ImVec2(p.x, p.y + side * f), ImVec2(q.x, p.y + side * f), k == 4 ? IM_COL32(60, 120, 80, 170) : grid, 1.0f);
			}
			const int n = (int)trail.size();
			for (int k = 1; k < n; k++)
			{
				const float age = (float)k / n;
				const ImVec2 s(p.x + side * trail[k - 1].x, q.y - side * trail[k - 1].y), e(p.x + side * trail[k].x, q.y - side * trail[k].y);
				dl->AddLine(s, e, (green & ~IM_COL32_A_MASK) | ((ImU32)(age * age * 230) << IM_COL32_A_SHIFT), std::max(1.5f, side * 0.008f));
			}
			const ImVec2 spot(p.x + side * fx, q.y - side * fy);
			dl->AddCircleFilled(spot, std::max(3.0f, side * 0.02f), (green & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 80), 16);
			dl->AddCircleFilled(spot, std::max(2.0f, side * 0.01f), IM_COL32(220, 255, 230, 255), 16);
			dl->AddRect(p, q, col(w.color, 0.3f), side * 0.04f, 0, std::max(1.0f, side * 0.008f));
			if (label_h > 0.0f)
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, a.y + label_h * 0.55f), label_h * 0.6f, W * 0.9f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Light:
		{
			// three lamps in a dark housing; the lit one by the zones, or by the value when there is none
			int lit = 0;
			if (w.use_warn || w.use_alarm)
				lit = w.zone_color(target) == 0xE5484DFFu ? 2 : w.zone_color(target) == 0xF2A93BFFu ? 1 : 0;
			else
				lit = std::clamp((int)std::lround(target), 0, 2);
			const float label = w.label.empty() ? 0.0f : H * 0.1f;
			const float hw = std::min(W * 0.8f, (H - label) * 0.36f), hx = a.x + W * 0.5f;
			const ImVec2 p(hx - hw * 0.5f, a.y + H * 0.03f), q(hx + hw * 0.5f, b.y - label - H * 0.03f);
			dl->AddRectFilled(p, q, IM_COL32(30, 32, 36, 255), hw * 0.25f);
			dl->AddRect(p, q, IM_COL32(80, 84, 92, 255), hw * 0.25f, 0, std::max(1.0f, hw * 0.03f));
			const ImU32 colors[3] = { 0x4CC38AFFu, 0xF2A93BFFu, 0xE5484DFFu };
			const float cell = (q.y - p.y) / 3.0f, r = std::min(hw * 0.36f, cell * 0.38f);
			for (int k = 0; k < 3; k++)
			{
				// red on top, green at the bottom
				const ImVec2 c(hx, p.y + cell * (2 - k + 0.5f));
				const bool on = k == lit;
				if (on)
					dl->AddCircleFilled(c, r * 1.35f, col(colors[k], 0.25f), 32);
				dl->AddCircleFilled(c, r, col(colors[k], on ? 1.0f : 0.15f), 32);
			}
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(hx, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Pipe:
		{
			// a pipe along the longer side; dashes of liquid run in it as fast as the value, backwards below 0
			const bool across = W >= H;
			const float thick = (across ? H : W) * 0.5f, len = across ? W : H;
			const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
			const ImVec2 p = across ? ImVec2(a.x, c.y - thick * 0.5f) : ImVec2(c.x - thick * 0.5f, a.y);
			const ImVec2 q = across ? ImVec2(b.x, c.y + thick * 0.5f) : ImVec2(c.x + thick * 0.5f, b.y);
			dl->AddRectFilled(p, q, col(w.color, 0.15f), thick * 0.2f);
			const double reach = std::max(std::fabs(w.max), std::fabs(w.min));
			const float speed = reach > 0.0 ? (float)std::clamp(target / reach, -1.0, 1.0) : 0.0f;
			float& phase = _instrument_phase[&w];
			phase = std::fmod(phase + speed * ImGui::GetIO().DeltaTime * 1.5f + 1.0f, 1.0f);
			const float dash = thick * 1.6f;
			if (speed != 0.0f)
			{
				dl->PushClipRect(p, q, true);
				for (float s = -dash * 2.0f + phase * dash * 2.0f; s < len + dash; s += dash * 2.0f)
				{
					const ImVec2 d0 = across ? ImVec2(a.x + s, p.y + thick * 0.25f) : ImVec2(p.x + thick * 0.25f, a.y + s);
					const ImVec2 d1 = across ? ImVec2(a.x + s + dash, q.y - thick * 0.25f) : ImVec2(q.x - thick * 0.25f, a.y + s + dash);
					dl->AddRectFilled(d0, d1, accent, thick * 0.2f);
				}
				dl->PopClipRect();
			}
			dl->AddRect(p, q, col(w.color, 0.5f), thick * 0.2f, 0, std::max(1.0f, thick * 0.06f));
			break;
		}
		case Kind::Pump:
		{
			// a round casing, its impeller turning as fast as the value, the outlet on top right
			const float label = w.label.empty() ? 0.0f : H * 0.14f;
			const float r = std::min(W, H - label) * 0.4f;
			const ImVec2 c(a.x + W * 0.5f, a.y + (H - label) * 0.5f);
			const float speed = span > 0.0 ? (float)std::clamp((target - w.min) / span, 0.0, 1.0) : 0.0f;
			float& angle = _instrument_phase[&w];
			angle = std::fmod(angle + speed * ImGui::GetIO().DeltaTime * 12.0f, 6.2831853f);
			const ImVec2 o0(c.x, c.y - r), o1(std::min(c.x + r * 1.2f, b.x), c.y - r * 0.5f);
			dl->AddRectFilled(o0, o1, col(w.color, 0.15f));
			dl->AddRect(o0, o1, col(w.color, 0.5f), 0.0f, 0, std::max(1.0f, r * 0.04f));
			dl->AddCircleFilled(c, r, IM_COL32(28, 32, 42, 255), 48);			// hides the outlet behind the casing
			dl->AddCircleFilled(c, r, col(w.color, 0.15f), 48);
			dl->AddCircle(c, r, speed > 0.0f ? accent : col(w.color, 0.5f), 48, std::max(1.5f, r * 0.08f));
			for (int k = 0; k < 4; k++)
			{
				const float t0 = angle + k * 1.5707963f;
				const ImVec2 tip(c.x + std::cos(t0) * r * 0.75f, c.y + std::sin(t0) * r * 0.75f);
				const ImVec2 side(c.x + std::cos(t0 + 0.5f) * r * 0.35f, c.y + std::sin(t0 + 0.5f) * r * 0.35f);
				dl->AddTriangleFilled(c, side, tip, speed > 0.0f ? accent : col(w.color, 0.45f));
			}
			dl->AddCircleFilled(c, r * 0.14f, col(w.color), 20);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(c.x, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Valve:
		{
			// a valve between two pipe ends: two triangles point to point, green as it opens, red once closed
			const float label = w.label.empty() ? 0.0f : H * 0.14f;
			const float s = std::min(W * 0.45f, (H - label) * 0.4f);
			const ImVec2 c(a.x + W * 0.5f, a.y + (H - label) * 0.58f);
			const ImU32 body = t > 0.01f ? col(0x4CC38AFFu, 0.35f + 0.65f * t) : col(0xE5484DFFu);
			dl->AddRectFilled(ImVec2(a.x, c.y - s * 0.22f), ImVec2(c.x - s, c.y + s * 0.22f), col(w.color, 0.2f));
			dl->AddRectFilled(ImVec2(c.x + s, c.y - s * 0.22f), ImVec2(b.x, c.y + s * 0.22f), col(w.color, 0.2f));
			dl->AddTriangleFilled(ImVec2(c.x - s, c.y - s * 0.6f), ImVec2(c.x - s, c.y + s * 0.6f), c, body);
			dl->AddTriangleFilled(ImVec2(c.x + s, c.y - s * 0.6f), ImVec2(c.x + s, c.y + s * 0.6f), c, body);
			// the stem and its handwheel, turned with the opening
			const float top = c.y - s * 0.95f;
			dl->AddLine(c, ImVec2(c.x, top), col(w.color, 0.8f), std::max(1.5f, s * 0.08f));
			const float half = s * 0.5f * std::cos(t * 1.5707963f) + s * 0.1f;
			dl->AddLine(ImVec2(c.x - half, top), ImVec2(c.x + half, top), col(w.color), std::max(2.0f, s * 0.12f));
			instrument_text(dl, std::to_string((int)std::lround(t * 100.0f)) + " %", ImVec2(c.x, c.y + s * 0.85f), s * 0.3f, W * 0.9f, ink, 0.5f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(c.x, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Alarms:
		{
			// each entry into the warning or the alarm zone is written with its time; those not acknowledged blink
			const AlarmLog& log = _instrument_alarms[&w];
			int waiting = 0;
			for (const Alarm& e : log.entries)
				waiting += !e.acknowledged;
			const float line = std::min(H / 7.0f, W * 0.08f), pad = line * 0.4f;
			dl->AddRectFilled(a, b, IM_COL32(20, 23, 30, 235), rounding);
			const ImU32 head = waiting ? col(0xE5484DFFu) : col(0x4CC38AFFu);
			dl->AddRectFilled(a, ImVec2(b.x, a.y + line * 1.2f), col(waiting ? 0xE5484DFFu : 0x4CC38AFFu, 0.18f), rounding, ImDrawFlags_RoundCornersTop);
			instrument_text(dl, w.label.empty() ? std::string("\xe2\x9a\xa0") : w.label, ImVec2(a.x + pad, a.y + line * 0.6f), line * 0.6f, W * 0.6f, ink, 0.0f, 0.5f);
			instrument_text(dl, std::to_string(waiting), ImVec2(b.x - pad, a.y + line * 0.6f), line * 0.7f, W * 0.3f, head, 1.0f, 0.5f);
			const bool blink = std::fmod(ImGui::GetTime(), 1.0) < 0.6;
			float y = a.y + line * 1.8f;
			for (int k = (int)log.entries.size() - 1; k >= 0 && y < b.y - line * 0.4f; k--, y += line)
			{
				const Alarm& e = log.entries[k];
				const ImU32 tone = e.level == 2 ? 0xE5484DFFu : 0xF2A93BFFu;
				const float alpha = e.acknowledged ? 0.45f : blink ? 1.0f : 0.7f;
				dl->AddCircleFilled(ImVec2(a.x + pad + line * 0.2f, y), line * 0.18f, col(tone, alpha), 16);
				instrument_text(dl, e.time, ImVec2(a.x + pad + line * 0.6f, y), line * 0.5f, W * 0.4f, col(w.color, alpha), 0.0f, 0.5f);
				instrument_text(dl, number(e.value, w.decimals) + (w.unit.empty() ? "" : " " + w.unit), ImVec2(b.x - pad, y), line * 0.55f, W * 0.45f, col(tone, alpha), 1.0f, 0.5f);
			}
			break;
		}
		case Kind::Plot:
		{
			// the curve of the formula over its x range; a is the value, b the second channel (1 when it has none)
			double bv = 1.0;
			if (!w.channel_y.empty() && channel_value)
				channel_value(w.channel_y, bv);
			const float head = w.label.empty() ? 0.0f : std::min(H * 0.12f, W * 0.06f);
			const ImVec2 p(a.x + W * 0.04f, a.y + H * 0.04f + head), q(b.x - W * 0.04f, b.y - H * 0.04f);
			const float gw = q.x - p.x, gh = q.y - p.y;
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(p.x, a.y + H * 0.02f + head * 0.5f), head * 0.7f, W * 0.9f, dim, 0.0f, 0.5f);
			dl->AddRectFilled(p, q, IM_COL32(16, 20, 28, 255), rounding * 0.5f);
			const double xspan = w.x_max - w.x_min;
			auto sx = [&](double x) { return p.x + (float)((x - w.x_min) / xspan) * gw; };
			auto sy = [&](double y) { return q.y - (float)((y - w.min) / span) * gh; };
			// a grid at round steps, the axes brighter
			const double xs = nice_step(xspan, 8), ys = nice_step(span, 6);
			for (double x = std::ceil(w.x_min / xs) * xs; x <= w.x_max + xs * 1e-6; x += xs)
				dl->AddLine(ImVec2(sx(x), p.y), ImVec2(sx(x), q.y), col(w.color, std::fabs(x) < xs * 1e-6 ? 0.45f : 0.1f), 1.0f);
			for (double y = std::ceil(w.min / ys) * ys; y <= w.max + ys * 1e-6; y += ys)
				dl->AddLine(ImVec2(p.x, sy(y)), ImVec2(q.x, sy(y)), col(w.color, std::fabs(y) < ys * 1e-6 ? 0.45f : 0.1f), 1.0f);
			instrument_text(dl, tick_text(w.max), ImVec2(p.x + 3.0f, p.y + 2.0f), gh * 0.06f, gw * 0.3f, dim, 0.0f, 0.0f);
			instrument_text(dl, tick_text(w.min), ImVec2(p.x + 3.0f, q.y - 2.0f), gh * 0.06f, gw * 0.3f, dim, 0.0f, 1.0f);
			instrument_text(dl, tick_text(w.x_max), ImVec2(q.x - 3.0f, q.y - 2.0f), gh * 0.06f, gw * 0.3f, dim, 1.0f, 1.0f);
			// the curve, broken where the formula has no value or leaves the frame far
			dl->PushClipRect(p, q, true);
			std::vector<ImVec2> run;
			const int samples = std::clamp((int)gw, 32, 600);
			const double now = ImGui::GetTime();
			auto flush = [&] { if (run.size() > 1) dl->AddPolyline(run.data(), (int)run.size(), accent, ImDrawFlags_None, std::max(1.5f, H * 0.008f)); run.clear(); };
			for (int k = 0; k <= samples; k++)
			{
				const double x = w.x_min + xspan * k / samples;
				double y = 0.0;
				if (!model::formula::evaluate(w.formula, { { "x", x }, { "a", target }, { "b", bv }, { "t", now } }, y) || std::fabs(sy(y) - (p.y + q.y) * 0.5f) > gh * 4.0f)
				{
					flush();
					continue;
				}
				run.push_back(ImVec2(sx(x), sy(y)));
			}
			flush();
			dl->PopClipRect();
			break;
		}
		case Kind::Pendulum:
		{
			// a rod from a pivot at the top, the bob at its end; 0 degrees hangs straight down
			const float label = w.label.empty() ? 0.0f : H * 0.1f;
			const ImVec2 pivot(a.x + W * 0.5f, a.y + H * 0.08f);
			const float len = std::min(H - label - H * 0.2f, W * 0.7f);
			const float angle = (float)(v * 3.14159265 / 180.0);
			const ImVec2 bob(pivot.x + std::sin(angle) * len, pivot.y + std::cos(angle) * len);
			dl->AddLine(ImVec2(pivot.x - W * 0.2f, pivot.y), ImVec2(pivot.x + W * 0.2f, pivot.y), col(w.color, 0.6f), std::max(2.0f, H * 0.012f));
			// the arc of the scale, between min and max, kept inside the frame
			dl->PushClipRect(a, b, true);
			for (int k = 0; k <= 32; k++)
			{
				const float t0 = (float)((w.min + span * k / 32.0) * 3.14159265 / 180.0);
				dl->PathLineTo(ImVec2(pivot.x + std::sin(t0) * len, pivot.y + std::cos(t0) * len));
			}
			dl->PathStroke(col(w.color, 0.15f), 0, std::max(1.0f, H * 0.005f));
			dl->PopClipRect();
			dl->AddLine(pivot, ImVec2(pivot.x, pivot.y + len), col(w.color, 0.12f), 1.0f);
			dl->AddLine(pivot, bob, col(w.color, 0.85f), std::max(1.5f, H * 0.008f));
			dl->AddCircleFilled(pivot, std::max(2.0f, H * 0.012f), col(w.color), 16);
			const float r = std::max(4.0f, std::min(W, H) * 0.06f);
			dl->AddCircleFilled(bob, r, accent, 32);
			dl->AddCircleFilled(ImVec2(bob.x - r * 0.3f, bob.y - r * 0.3f), r * 0.3f, IM_COL32(255, 255, 255, 70), 16);
			instrument_text(dl, figure + "\xc2\xb0", ImVec2(b.x - W * 0.04f, a.y + H * 0.14f), H * 0.07f, W * 0.4f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(pivot.x, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Spring:
		{
			// a mass hanging from a coil: the value at the middle of the scale is the rest, higher values hang lower
			const float label = w.label.empty() ? 0.0f : H * 0.1f;
			const float top = a.y + H * 0.06f, bottom = b.y - label - H * 0.04f;
			const float mass_h = (bottom - top) * 0.18f, cx = a.x + W * 0.45f;
			const float travel = (bottom - top) * 0.3f;
			const float rest = top + (bottom - top - mass_h) * 0.55f;
			const float y = rest + (t - 0.5f) * 2.0f * travel;
			dl->AddLine(ImVec2(cx - W * 0.25f, top), ImVec2(cx + W * 0.25f, top), col(w.color, 0.6f), std::max(2.0f, H * 0.012f));
			for (int k = 0; k < 6; k++)
				dl->AddLine(ImVec2(cx - W * 0.25f + W * 0.1f * k, top), ImVec2(cx - W * 0.25f + W * 0.1f * k - W * 0.05f, top - H * 0.04f), col(w.color, 0.35f), 1.0f);
			// the coil: a zigzag from the ceiling to the mass, tighter as it shortens
			const int turns = 7;
			const float half = std::min(W * 0.12f, mass_h);
			dl->PathLineTo(ImVec2(cx, top));
			for (int k = 1; k < turns * 2; k++)
				dl->PathLineTo(ImVec2(cx + (k % 2 ? half : -half), top + (y - top) * k / (turns * 2.0f)));
			dl->PathLineTo(ImVec2(cx, y));
			dl->PathStroke(col(w.color, 0.8f), 0, std::max(1.5f, H * 0.006f));
			dl->AddRectFilled(ImVec2(cx - half * 1.6f, y), ImVec2(cx + half * 1.6f, y + mass_h), accent, mass_h * 0.15f);
			// a ruler on the right, its zero at the rest
			const float rx = cx + W * 0.3f;
			dl->AddLine(ImVec2(rx, rest + mass_h * 0.5f - travel), ImVec2(rx, rest + mass_h * 0.5f + travel), col(w.color, 0.4f), 1.0f);
			for (int k = -2; k <= 2; k++)
				dl->AddLine(ImVec2(rx, rest + mass_h * 0.5f + travel * k / 2.0f), ImVec2(rx + W * (k ? 0.03f : 0.06f), rest + mass_h * 0.5f + travel * k / 2.0f), col(w.color, 0.4f), 1.0f);
			dl->AddLine(ImVec2(rx - W * 0.05f, y + mass_h * 0.5f), ImVec2(rx, y + mass_h * 0.5f), accent, std::max(1.5f, H * 0.008f));
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(b.x - W * 0.03f, a.y + H * 0.12f), H * 0.06f, W * 0.3f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Crank:
		{
			// the crank on the left, the rod, the piston in its guide on the right
			const float label = w.label.empty() ? 0.0f : H * 0.12f;
			const double radius = std::max(parameter(w.format, "radius", 20.0), 1e-6), length = std::max(parameter(w.format, "length", 60.0), radius);
			// drawn to fit: the crank circle, the rod and the piston across, the crank circle upright
			const float unit = (float)std::min(W * 0.9 / (length + 2.4 * radius), (H - label) * 0.7 / (2.0 * radius));
			const float r = (float)radius * unit, l = (float)length * unit, piston = r * 0.8f;
			const ImVec2 axis(a.x + (W - (r + l + r + piston * 0.5f)) * 0.5f + r, a.y + (H - label) * 0.5f);
			const float angle = (float)(v * 3.14159265 / 180.0);
			const ImVec2 pin(axis.x + std::cos(angle) * r, axis.y - std::sin(angle) * r);
			const float side = pin.y - axis.y;
			const ImVec2 wrist(pin.x + std::sqrt(std::max(0.0f, l * l - side * side)), axis.y);
			const float half = r * 0.5f, from = axis.x + l - r - piston * 0.5f, to = axis.x + l + r + piston * 0.5f;
			const float line = std::max(1.5f, unit * (float)radius * 0.06f);
			dl->AddLine(ImVec2(from, axis.y - half), ImVec2(to, axis.y - half), col(w.color, 0.5f), line);
			dl->AddLine(ImVec2(from, axis.y + half), ImVec2(to, axis.y + half), col(w.color, 0.5f), line);
			dl->AddCircle(axis, r, col(w.color, 0.2f), 64, 1.0f);
			dl->AddRectFilled(ImVec2(wrist.x - piston * 0.5f, axis.y - half + line), ImVec2(wrist.x + piston * 0.5f, axis.y + half - line), accent, r * 0.1f);
			dl->AddLine(axis, pin, col(w.color), line * 3.0f);
			dl->AddLine(pin, wrist, col(w.color, 0.75f), line * 2.0f);
			for (const ImVec2 joint : { axis, pin, wrist })
				dl->AddCircleFilled(joint, line * 2.0f, col(w.color), 16);
			instrument_text(dl, figure + "\xc2\xb0", ImVec2(b.x - W * 0.04f, a.y + H * 0.1f), H * 0.08f, W * 0.3f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Cam:
		{
			// the disc turns under a flat follower; its profile follows the law of the cam block
			const float label = w.label.empty() ? 0.0f : H * 0.1f;
			const double lift = std::max(parameter(w.format, "lift", 20.0), 0.0), base = std::max(parameter(w.format, "base", 30.0), 1e-6);
			const double rise = std::max(parameter(w.format, "rise", 120.0), 1.0), dwell = parameter(w.format, "dwell", 60.0), fall = std::max(parameter(w.format, "fall", 120.0), 1.0);
			auto height = [&](double at) {
				at = std::fmod(at, 360.0);
				if (at < 0.0)
					at += 360.0;
				if (at < rise)
					return lift * (1.0 - std::cos(3.14159265 * at / rise)) * 0.5;
				if (at < rise + dwell)
					return lift;
				if (at < rise + dwell + fall)
					return lift * (1.0 + std::cos(3.14159265 * (at - rise - dwell) / fall)) * 0.5;
				return 0.0;
			};
			const float unit = (float)std::min((H - label) * 0.85 / (2.0 * (base + lift) + base * 0.8), W * 0.8 / (2.0 * (base + lift)));
			const ImVec2 axis(a.x + W * 0.5f, b.y - label - H * 0.05f - (float)(base + lift) * unit);
			// the point of the profile at `at` degrees of the cycle is on top when the cam has turned by `at`
			for (int k = 0; k < 96; k++)
			{
				const double at = 360.0 * k / 96.0;
				const float rho = (float)(base + height(at)) * unit, turn = (float)((90.0 + v - at) * 3.14159265 / 180.0);
				dl->PathLineTo(ImVec2(axis.x + std::cos(turn) * rho, axis.y - std::sin(turn) * rho));
			}
			dl->PathFillConcave(col(w.color, 0.25f));
			for (int k = 0; k < 96; k++)
			{
				const double at = 360.0 * k / 96.0;
				const float rho = (float)(base + height(at)) * unit, turn = (float)((90.0 + v - at) * 3.14159265 / 180.0);
				dl->PathLineTo(ImVec2(axis.x + std::cos(turn) * rho, axis.y - std::sin(turn) * rho));
			}
			const float line = std::max(1.5f, H * 0.008f);
			dl->PathStroke(col(w.color), ImDrawFlags_Closed, line);
			dl->AddCircleFilled(axis, line * 2.5f, col(w.color), 16);
			const double h = height(v);
			const float foot = axis.y - (float)(base + h) * unit, half = (float)base * unit * 0.5f, stem = (float)base * unit * 0.6f;
			dl->AddRectFilled(ImVec2(axis.x - half, foot - line * 3.0f), ImVec2(axis.x + half, foot), accent, line);
			dl->AddRectFilled(ImVec2(axis.x - line * 1.5f, foot - stem), ImVec2(axis.x + line * 1.5f, foot - line * 3.0f), accent);
			instrument_text(dl, number(h, 1), ImVec2(b.x - W * 0.04f, a.y + H * 0.1f), H * 0.08f, W * 0.3f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(axis.x, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Rack:
		{
			// the pinion turns on its axis above the rack, which it drives by the arc it rolls
			const float label = w.label.empty() ? 0.0f : H * 0.12f;
			const double radius = std::max(parameter(w.format, "radius", 10.0), 1e-6);
			const double travel = std::max(std::fabs(span), 1e-6), offset = (t - 0.5) * travel;
			const float r = std::min((H - label) * 0.28f, W * 0.18f), unit = (float)std::min(W * 0.3 / travel, r / radius);
			const ImVec2 axis(a.x + W * 0.5f, a.y + (H - label) * 0.4f);
			const int teeth = 14;
			const float pitch = 2.0f * 3.14159265f * r / teeth, tooth = pitch * 0.5f;
			const float line = std::max(1.5f, H * 0.008f);
			// the rack moves as the pitch circle of the pinion rolls
			const float shift = (float)(offset * unit), turn = shift / r;
			const float top = axis.y + r, bottom = top + r * 0.55f;
			const float left = a.x + W * 0.2f + shift, right = b.x - W * 0.2f + shift;
			dl->PushClipRect(a, b, true);
			dl->AddRectFilled(ImVec2(left, top + tooth * 0.5f), ImVec2(right, bottom), accent, line);
			for (float x = axis.x + shift + pitch * 0.5f - pitch * std::ceil((axis.x + shift - left) / pitch); x + tooth * 0.5f <= right; x += pitch)
				if (x - tooth * 0.5f >= left)
					dl->AddQuadFilled(ImVec2(x - tooth * 0.5f, top + tooth * 0.5f), ImVec2(x - tooth * 0.3f, top - tooth * 0.4f),
						ImVec2(x + tooth * 0.3f, top - tooth * 0.4f), ImVec2(x + tooth * 0.5f, top + tooth * 0.5f), accent);
			dl->PopClipRect();
			// a tooth of the pinion at the bottom faces a gap of the rack at rest
			for (int k = 0; k < teeth; k++)
			{
				const float at = 1.5707963f - turn + 2.0f * 3.14159265f * k / teeth, wide = 3.14159265f / teeth;
				auto polar = [&](float angle, float rho) { return ImVec2(axis.x + std::cos(angle) * rho, axis.y + std::sin(angle) * rho); };
				dl->AddQuadFilled(polar(at - wide * 0.55f, r - tooth * 0.4f), polar(at - wide * 0.3f, r + tooth * 0.4f),
					polar(at + wide * 0.3f, r + tooth * 0.4f), polar(at + wide * 0.55f, r - tooth * 0.4f), col(w.color, 0.85f));
			}
			dl->AddCircleFilled(axis, r - tooth * 0.35f, col(w.color, 0.85f), 48);
			dl->AddLine(axis, ImVec2(axis.x + std::cos(1.5707963f - turn) * r * 0.75f, axis.y + std::sin(1.5707963f - turn) * r * 0.75f), accent, line);
			dl->AddCircleFilled(axis, line * 2.5f, accent, 16);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(b.x - W * 0.04f, a.y + H * 0.1f), H * 0.08f, W * 0.3f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(axis.x, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Belt:
		{
			// two pulleys on one line, the belt tangent to both
			const float label = w.label.empty() ? 0.0f : H * 0.12f;
			const double d1 = std::max(parameter(w.format, "d1", 40.0), 1e-6), d2 = std::max(parameter(w.format, "d2", 80.0), 1e-6);
			const float unit = (float)std::min(W * 0.8 / (1.25 * (d1 + d2)), (H - label) * 0.7 / std::max(d1, d2));
			const float r1 = (float)d1 * unit * 0.5f, r2 = (float)d2 * unit * 0.5f, apart = (r1 + r2) * 1.5f;
			const float y = a.y + (H - label) * 0.5f, x1 = a.x + (W - (r1 + apart + r2)) * 0.5f + r1, x2 = x1 + apart;
			const float line = std::max(1.5f, H * 0.008f);
			const float tilt = std::asin(std::clamp((r2 - r1) / apart, -1.0f, 1.0f)), up = -1.5707963f - tilt;
			dl->PathArcTo(ImVec2(x1, y), r1, 1.5707963f + tilt, 2.0f * 3.14159265f + up, 32);
			dl->PathArcTo(ImVec2(x2, y), r2, up, 1.5707963f + tilt, 32);
			dl->PathStroke(accent, ImDrawFlags_Closed, line * 2.0f);
			auto wheel = [&](float x, float r, double degrees) {
				dl->AddCircleFilled(ImVec2(x, y), r - line, col(w.color, 0.3f), 48);
				for (int k = 0; k < 3; k++)
				{
					const float at = (float)(-degrees * 3.14159265 / 180.0) + 2.0943951f * k;
					dl->AddLine(ImVec2(x, y), ImVec2(x + std::cos(at) * (r - line), y + std::sin(at) * (r - line)), col(w.color), line);
				}
				dl->AddCircleFilled(ImVec2(x, y), line * 2.0f, col(w.color), 16);
			};
			wheel(x1, r1, v);
			wheel(x2, r2, v * d1 / d2);
			instrument_text(dl, number(d1 / d2, 2), ImVec2(b.x - W * 0.04f, a.y + H * 0.1f), H * 0.08f, W * 0.3f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Screw:
		{
			// the threads slide by one pitch at each turn, the nut travels along the screw
			const float label = w.label.empty() ? 0.0f : H * 0.12f;
			const double pitch = std::max(parameter(w.format, "pitch", 5.0), 1e-6);
			const float y = a.y + (H - label) * 0.55f, x0 = a.x + W * 0.08f, x1 = b.x - W * 0.08f;
			const float r = std::min((H - label) * 0.12f, W * 0.06f), nut = r * 2.4f, step = r * 0.7f;
			const float line = std::max(1.5f, H * 0.008f);
			dl->AddRectFilled(ImVec2(x0, y - r), ImVec2(x1, y + r), col(w.color, 0.3f), r * 0.2f);
			for (float x = x0 + (float)std::fmod(std::fabs(v) / pitch, 1.0) * step; x + r * 0.5f < x1; x += step)
				dl->AddLine(ImVec2(x, y + r), ImVec2(x + r * 0.5f, y - r), col(w.color, 0.7f), line);
			for (const float x : { x0, x1 })
				dl->AddRectFilled(ImVec2(x - line * 2.0f, y - r * 2.0f), ImVec2(x + line * 2.0f, y + r * 2.0f), col(w.color), line);
			const float at = x0 + nut * 0.7f + (x1 - x0 - nut * 1.4f) * t;
			dl->AddRectFilled(ImVec2(at - nut * 0.5f, y - r * 1.8f), ImVec2(at + nut * 0.5f, y + r * 1.8f), accent, r * 0.3f);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(b.x - W * 0.04f, a.y + H * 0.1f), H * 0.08f, W * 0.3f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Cylinder:
		{
			// the barrel on the left, the rod out by the value
			const float label = w.label.empty() ? 0.0f : H * 0.12f;
			const float y = a.y + (H - label) * 0.55f, x0 = a.x + W * 0.06f, barrel = W * 0.46f, r = std::min((H - label) * 0.2f, W * 0.09f);
			const float line = std::max(1.5f, H * 0.008f);
			const float head = x0 + line * 3.0f + (barrel - line * 9.0f) * t, tip = head + barrel;
			dl->AddRectFilled(ImVec2(x0, y - r), ImVec2(head, y + r), (accent & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 90));
			dl->AddRect(ImVec2(x0, y - r), ImVec2(x0 + barrel, y + r), col(w.color), line, 0, line);
			dl->AddRectFilled(ImVec2(head, y - r * 0.3f), ImVec2(tip, y + r * 0.3f), col(w.color, 0.75f));
			dl->AddRectFilled(ImVec2(head - line * 3.0f, y - r + line), ImVec2(head + line * 3.0f, y + r - line), accent);
			dl->AddCircleFilled(ImVec2(tip, y), r * 0.45f, accent, 24);
			instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(b.x - W * 0.04f, a.y + H * 0.1f), H * 0.08f, W * 0.3f, ink, 1.0f, 0.5f);
			if (!w.label.empty())
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, b.y - label * 0.5f), label * 0.6f, W * 0.95f, dim, 0.5f, 0.5f);
			break;
		}
		case Kind::Vu:
		{
			// lit segments: green, then orange from the warning, red from the alarm; across or upright as its frame
			const bool across = W >= H;
			const int count = 24;
			const float text_h = across ? std::min(H * 0.26f, W * 0.1f) : std::min(W * 0.16f, H * 0.07f);
			const ImVec2 p = across ? ImVec2(a.x + W * 0.04f, a.y + H * 0.42f) : ImVec2(a.x + W * 0.3f, a.y + H * 0.12f);
			const ImVec2 q = across ? ImVec2(b.x - W * 0.04f, b.y - H * 0.14f) : ImVec2(b.x - W * 0.3f, b.y - H * 0.09f);
			for (int k = 0; k < count; k++)
			{
				const float f = (k + 0.5f) / count;
				const double at_value = w.min + span * f;
				const bool lit = f <= t;
				const ImU32 tone = w.use_alarm && (w.alarm >= w.warn || !w.use_warn ? at_value >= w.alarm : at_value <= w.alarm) ? 0xE5484DFFu
					: w.use_warn && (!w.use_alarm || w.alarm >= w.warn ? at_value >= w.warn : at_value <= w.warn) ? 0xF2A93BFFu : 0x4CC38AFFu;
				ImVec2 s, e;
				if (across)
				{
					const float x0 = p.x + (q.x - p.x) * k / count, x1 = p.x + (q.x - p.x) * (k + 0.78f) / count;
					s = ImVec2(x0, p.y), e = ImVec2(x1, q.y);
				}
				else
				{
					const float y0 = q.y - (q.y - p.y) * (k + 0.78f) / count, y1 = q.y - (q.y - p.y) * k / count;
					s = ImVec2(p.x, y0), e = ImVec2(q.x, y1);
				}
				dl->AddRectFilled(s, e, lit ? col(tone) : col(tone, 0.12f), 1.0f);
			}
			if (across)
			{
				instrument_text(dl, i18n::local(w.label), ImVec2(p.x, a.y + H * 0.2f), text_h * 0.6f, W * 0.6f, dim, 0.0f, 0.5f);
				instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(q.x, a.y + H * 0.2f), text_h * 0.7f, W * 0.4f, accent, 1.0f, 0.5f);
			}
			else
			{
				instrument_text(dl, figure + (w.unit.empty() ? "" : " " + w.unit), ImVec2(a.x + W * 0.5f, a.y + H * 0.05f), text_h, W * 0.95f, accent, 0.5f, 0.5f);
				instrument_text(dl, i18n::local(w.label), ImVec2(a.x + W * 0.5f, b.y - H * 0.04f), text_h * 0.8f, W * 0.95f, dim, 0.5f, 0.5f);
			}
			break;
		}
		}
	}
}
