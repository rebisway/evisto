// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/generative.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace view
{
	namespace
	{
		constexpr float pi = 3.14159265f;

		// A repeatable number between 0 and 1 for a point of the grid
		float hash(int x, int y, int seed)
		{
			uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 2246822519u;
			h = (h ^ (h >> 13)) * 1274126177u;
			return (float)((h ^ (h >> 16)) & 0xFFFFFF) / (float)0xFFFFFF;
		}

		// Value noise, smooth between the points of the grid
		float noise(float x, float y, int seed)
		{
			const float fx = std::floor(x), fy = std::floor(y);
			const int ix = (int)fx, iy = (int)fy;
			float u = x - fx, v = y - fy;
			u *= u * (3.0f - 2.0f * u), v *= v * (3.0f - 2.0f * v);
			const float top = hash(ix, iy, seed) + (hash(ix + 1, iy, seed) - hash(ix, iy, seed)) * u;
			const float bottom = hash(ix, iy + 1, seed) + (hash(ix + 1, iy + 1, seed) - hash(ix, iy + 1, seed)) * u;
			return top + (bottom - top) * v;
		}

		// From the background colour to the ink, both 0xRRGGBBAA
		ImU32 mix(uint32_t from, uint32_t to, float t)
		{
			t = std::clamp(t, 0.0f, 1.0f);
			auto part = [&](int shift) {
				const float a = (float)((from >> shift) & 0xFF), b = (float)((to >> shift) & 0xFF);
				return (int)(a + (b - a) * t);
			};
			return IM_COL32(part(24), part(16), part(8), part(0));
		}

		// A field of values between 0 and 1 as a grid of cells; neighbours of one colour make one rectangle
		template<class Field> float cells(ImDrawList* dl, const ImVec2& a, const ImVec2& b, int columns, int rows, const model::GenerativeWidget& w, Field field)
		{
			constexpr int levels = 40;
			const float cw = (b.x - a.x) / (float)columns, ch = (b.y - a.y) / (float)rows;
			const ImDrawListFlags flags = dl->Flags;
			dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;	// no seam between the cells
			double sum = 0.0;
			for (int y = 0; y < rows; y++)
			{
				int start = 0, level = -1;
				for (int x = 0; x <= columns; x++)
				{
					const int next = x < columns ? (int)(std::clamp(field(x, y), 0.0f, 1.0f) * levels) : -1;
					if (next > 0)
						sum += next;
					if (next == level)
						continue;
					if (level > 0)
						dl->AddRectFilled({ a.x + cw * start, a.y + ch * y }, { a.x + cw * x, a.y + ch * (y + 1) }, mix(w.background, w.color, (float)level / levels));
					start = x, level = next;
				}
			}
			dl->Flags = flags;
			return (float)(sum / ((double)levels * columns * rows));
		}

		// The Julia set of c, chosen on a circle by p; q zooms
		float fractal(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time)
		{
			const int columns = 40 + w.detail * 16, rows = std::max(1, (int)(columns * (b.y - a.y) / (b.x - a.x)));
			const float angle = p * 2.0f * pi + (float)time * 0.1f;
			const float cr = 0.7885f * std::cos(angle), ci = 0.7885f * std::sin(angle);
			const float span = 3.2f / (1.0f + 3.0f * q);
			const int steps = 24 + w.detail * 8;
			return cells(dl, a, b, columns, rows, w, [&](int x, int y) {
				float zr = ((x + 0.5f) / columns - 0.5f) * span, zi = ((y + 0.5f) - rows * 0.5f) / columns * span;
				int n = 0;
				for (; n < steps && zr * zr + zi * zi < 4.0f; n++)
				{
					const float next = zr * zr - zi * zi + cr;
					zi = 2.0f * zr * zi + ci, zr = next;
				}
				return n == steps ? 0.0f : std::sqrt((float)n / steps);
			});
		}

		// Layers of noise: p sets the size of the shapes, q their roughness
		float clouds(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time)
		{
			const int columns = 40 + w.detail * 16, rows = std::max(1, (int)(columns * (b.y - a.y) / (b.x - a.x)));
			const float scale = 2.0f + p * 12.0f, gain = 0.25f + q * 0.55f;
			return cells(dl, a, b, columns, rows, w, [&](int x, int y) {
				float sum = 0.0f, weight = 0.0f, part = 1.0f, f = scale / columns;
				for (int octave = 0; octave < 4; octave++, part *= gain, f *= 2.0f)
					sum += noise(x * f + (float)time * 0.3f, y * f + (float)time * 0.15f, w.seed + octave) * part, weight += part;
				return (sum / weight - 0.5f) * 1.8f + 0.5f;
			});
		}

		// Truchet tiles: two quarters of a circle per square; p sets the number of squares, q the share turned
		float tiling(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time)
		{
			const int columns = 3 + (int)(p * 21.0f);
			const float size = (b.x - a.x) / columns;
			const int rows = (int)std::ceil((b.y - a.y) / size);
			const ImU32 ink = mix(w.background, w.color, 1.0f);
			dl->PushClipRect(a, b, true);
			int turns = 0;
			for (int y = 0; y < rows; y++)
				for (int x = 0; x < columns; x++)
				{
					// animated, one tile after the other turns over
					const bool turned = (hash(x, y, w.seed + (int)(time * 0.5 + hash(y, x, w.seed))) < q);
					turns += turned;
					const float x0 = a.x + x * size, y0 = a.y + y * size, r = size * 0.5f;
					const ImVec2 first = turned ? ImVec2(x0 + size, y0) : ImVec2(x0, y0);
					const ImVec2 second = turned ? ImVec2(x0, y0 + size) : ImVec2(x0 + size, y0 + size);
					dl->PathArcTo(first, r, turned ? pi * 0.5f : 0.0f, turned ? pi : pi * 0.5f);
					dl->PathStroke(ink, 0, size * 0.16f);
					dl->PathArcTo(second, r, turned ? pi * 1.5f : pi, turned ? pi * 2.0f : pi * 1.5f);
					dl->PathStroke(ink, 0, size * 0.16f);
				}
			dl->PopClipRect();
			return (float)turns / (float)std::max(rows * columns, 1);
		}

		// Particles carried by a field of directions: p turns the field, q sets their speed.
		// Without state: each path is computed again from its origin, so a still picture and an export are the same.
		float particles(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time)
		{
			const float width = b.x - a.x, height = b.y - a.y;
			const int count = 60 + w.detail * 60;
			const float step = width * (0.004f + q * 0.012f);
			dl->PushClipRect(a, b, true);
			int inside = 0;
			for (int i = 0; i < count; i++)
			{
				ImVec2 at(a.x + hash(i, 1, w.seed) * width, a.y + hash(i, 2, w.seed) * height);
				const int length = 24;
				const float head = std::fmod((float)time * 12.0f + hash(i, 3, w.seed) * length * 2.0f, (float)length * 2.0f);
				for (int s = 0; s < length; s++)
				{
					const float angle = noise((at.x - a.x) / width * 4.0f, (at.y - a.y) / width * 4.0f, w.seed) * 4.0f * pi + p * 2.0f * pi;
					const ImVec2 next(at.x + std::cos(angle) * step, at.y + std::sin(angle) * step);
					// animated, a bright head runs along the path
					const float glow = time > 0.0 ? 1.0f - std::min(std::fabs(head - s) / 8.0f, 1.0f) : (float)s / length;
					if (glow > 0.02f)
						dl->AddLine(at, next, mix(w.background, w.color, glow), std::max(width * 0.003f, 1.0f));
					inside += next.x >= a.x && next.x <= b.x && next.y >= a.y && next.y <= b.y;
					at = next;
				}
			}
			dl->PopClipRect();
			return (float)inside / (float)(count * 24);
		}

		// Gray-Scott: two substances on a grid; p is the feed rate, q the removal rate
		float reaction(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time)
		{
			const int columns = 40 + w.detail * 8, rows = std::clamp((int)(columns * (b.y - a.y) / (b.x - a.x)), 8, 200);
			auto& s = w.state;
			if (!s || s->columns != columns || s->rows != rows || s->seed != w.seed)
			{
				s = std::make_shared<model::GenerativeWidget::State>();
				s->columns = columns, s->rows = rows, s->seed = w.seed;
				s->u.assign((size_t)columns * rows, 1.0f), s->v.assign(s->u.size(), 0.0f);
				// drops of the second substance to start from
				for (int drop = 0; drop < 6; drop++)
				{
					const int cx = (int)(hash(drop, 1, w.seed) * (columns - 5)), cy = (int)(hash(drop, 2, w.seed) * (rows - 5));
					for (int y = cy; y < cy + 5; y++)
						for (int x = cx; x < cx + 5; x++)
							s->u[(size_t)y * columns + x] = 0.5f, s->v[(size_t)y * columns + x] = 0.25f;
				}
				s->steps = 0;
			}
			// once per frame; a still picture is brought to a developed state at once
			const int wanted = w.speed > 0.0 ? (s->frame == ImGui::GetFrameCount() ? 0 : 8) : std::max(0, 2000 - s->steps);
			const int warm_up = std::max(0, 1000 - s->steps);	// the drops alone show nothing
			const float feed = 0.02f + p * 0.04f, kill = 0.055f + q * 0.012f;
			std::vector<float> u(s->u.size()), v(s->v.size());
			for (int n = 0; n < std::min(std::max(wanted, warm_up), 200); n++, s->steps++)
			{
				for (int y = 0; y < rows; y++)
					for (int x = 0; x < columns; x++)
					{
						const size_t i = (size_t)y * columns + x;
						const size_t left = (size_t)y * columns + (x + columns - 1) % columns, right = (size_t)y * columns + (x + 1) % columns;
						const size_t up = (size_t)((y + rows - 1) % rows) * columns + x, down = (size_t)((y + 1) % rows) * columns + x;
						const float uvv = s->u[i] * s->v[i] * s->v[i];
						u[i] = s->u[i] + 0.2f * (s->u[left] + s->u[right] + s->u[up] + s->u[down] - 4.0f * s->u[i]) - uvv + feed * (1.0f - s->u[i]);
						v[i] = s->v[i] + 0.1f * (s->v[left] + s->v[right] + s->v[up] + s->v[down] - 4.0f * s->v[i]) + uvv - (feed + kill) * s->v[i];
					}
				s->u.swap(u), s->v.swap(v);
			}
			s->frame = ImGui::GetFrameCount();
			return cells(dl, a, b, columns, rows, w, [&](int x, int y) { return s->v[(size_t)y * columns + x] * 3.0f; });
		}

		// A plant grown by rewriting: p sets the angle of the branches, q the wind
		float plant(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time)
		{
			std::string shape = "X";
			const int depth = std::clamp(3 + w.detail / 4, 3, 5);
			for (int n = 0; n < depth; n++)
			{
				std::string next;
				for (const char c : shape)
					next += c == 'X' ? "F+[[X]-X]-F[-FX]+X" : c == 'F' ? "FF" : std::string(1, c);
				shape.swap(next);
			}
			// the path in units, then fitted to the rectangle
			struct Turtle { float x, y, heading; int level; };
			const float angle = (10.0f + p * 35.0f) * pi / 180.0f;
			const float wind = q * 0.05f * (float)std::sin(time * 1.3);
			std::vector<Turtle> stack;
			std::vector<std::pair<ImVec4, int>> lines;
			Turtle t{ 0.0f, 0.0f, -pi * 0.5f, 0 };
			ImVec2 lo(0.0f, 0.0f), hi(0.0f, 0.0f);
			for (const char c : shape)
			{
				if (c == 'F')
				{
					const float x = t.x + std::cos(t.heading), y = t.y + std::sin(t.heading);
					lines.push_back({ { t.x, t.y, x, y }, t.level });
					t.x = x, t.y = y, t.heading += wind / (float)depth;
					lo.x = std::min(lo.x, x), lo.y = std::min(lo.y, y), hi.x = std::max(hi.x, x), hi.y = std::max(hi.y, y);
				}
				else if (c == '+') t.heading += angle;
				else if (c == '-') t.heading -= angle;
				else if (c == '[') stack.push_back(t), t.level++;
				else if (c == ']' && !stack.empty()) t = stack.back(), stack.pop_back();
			}
			const float scale = std::min((b.x - a.x) / std::max(hi.x - lo.x, 1.0f), (b.y - a.y) / std::max(hi.y - lo.y, 1.0f)) * 0.95f;
			const float dx = (a.x + b.x) * 0.5f - (lo.x + hi.x) * 0.5f * scale, dy = b.y - hi.y * scale;
			for (const auto& [l, level] : lines)
				dl->AddLine({ dx + l.x * scale, dy + l.y * scale }, { dx + l.z * scale, dy + l.w * scale },
					mix(w.color, w.accent, (float)level / (depth + 1)), std::max(scale * 0.5f / (1.0f + level), 1.0f));
			return std::clamp((hi.x - lo.x) / std::max(hi.y - lo.y, 1.0f), 0.0f, 1.0f);
		}
	}

	float draw_generative(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time)
	{
		using Kind = model::GenerativeWidget::Kind;
		if (b.x - a.x < 8.0f || b.y - a.y < 8.0f)
			return 0.0f;
		if ((w.background & 0xFF) != 0)
			dl->AddRectFilled(a, b, mix(w.background, w.background, 0.0f));
		p = std::clamp(p, 0.0f, 1.0f), q = std::clamp(q, 0.0f, 1.0f);
		switch (w.kind)
		{
		case Kind::Fractal: return fractal(dl, a, b, w, p, q, time);
		case Kind::Noise: return clouds(dl, a, b, w, p, q, time);
		case Kind::Tiling: return tiling(dl, a, b, w, p, q, time);
		case Kind::Particles: return particles(dl, a, b, w, p, q, time);
		case Kind::Reaction: return reaction(dl, a, b, w, p, q, time);
		case Kind::Plant: return plant(dl, a, b, w, p, q, time);
		}
		return 0.0f;
	}
}
