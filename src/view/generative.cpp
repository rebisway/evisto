// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/generative.h"
#include "generation/engines.h"
#include "imgui_app_render.h"
#include "model/widgets/generative.h"
#include <algorithm>
#include <sstream>
#include <cfloat>
#include <array>
#include <atomic>
#include <cstring>
#include <map>
#include <thread>
#include <tuple>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace view
{
	using generation::hash;
	using generation::noise;

	namespace
	{
		constexpr float pi = 3.14159265f;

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

		// A picture computed pixel by pixel and kept in a texture: a still one is computed once. One per widget and size,
		// so that a thumbnail does not take the place of the picture on the slide.
		struct Surface
		{
			ImTextureID texture = 0;
			int width = 0, height = 0, used = 0;
			uint64_t signature = 0;
			std::vector<uint32_t> pixels;			// bytes R, G, B, A
			std::vector<double> data;
			float measure = 0.0f;
		};
		std::map<std::tuple<const void*, int, int>, Surface> surfaces;

		// Calls `row` for every row, shared between the processors
		template<class Row> void parallel(int rows, Row row)
		{
			const int count = std::clamp((int)std::thread::hardware_concurrency(), 1, 16);
			std::atomic<int> next{ 0 };
			auto work = [&] {
				for (int y = next++; y < rows; y = next++)
					row(y);
			};
			std::vector<std::thread> threads;
			for (int i = 1; i < count; i++)
				threads.emplace_back(work);
			work();
			for (auto& thread : threads)
				thread.join();
		}

		// The colour at `k` of the way from one 0xRRGGBBAA colour to another
		uint32_t blend(uint32_t from, uint32_t to, float k)
		{
			k = std::clamp(k, 0.0f, 1.0f);
			uint32_t out = 0;
			for (int shift = 0; shift < 32; shift += 8)
			{
				const float x = (float)((from >> shift) & 0xFF), y = (float)((to >> shift) & 0xFF);
				out |= (uint32_t)(x + (y - x) * k + 0.5f) << shift;
			}
			return out;
		}

		// 0xRRGGBBAA as the bytes of a texture
		uint32_t bytes(uint32_t c)
		{
			return (c >> 24) | ((c >> 8) & 0xFF00) | ((c << 8) & 0xFF0000) | (c << 24);
		}

		uint64_t signature_of(const model::GenerativeWidget& w, float p, float q, double time)
		{
			const double values[] = { (double)w.kind, (double)w.shape, (double)w.seed, (double)w.detail, (double)w.color, (double)w.accent,
				(double)w.background, w.altitude, w.heading, w.fog, (double)w.combine, (double)w.operation, w.amount, p, q, time, w.state ? (double)w.state->reaction.steps : 0.0 };
			uint64_t h = 1469598103934665603ull;
			for (const double v : values)
			{
				uint64_t part;
				std::memcpy(&part, &v, sizeof(part));
				h = (h ^ part) * 1099511628211ull;
			}
			return h;
		}

		// Shows the picture of `w` in a-b, after `render(surface)` when something changed
		template<class Render> float surface(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, const void* key, uint64_t signature, Render render)
		{
			using namespace imgui_app::render;
			const int frame = ImGui::GetFrameCount();
			// the size on the screen, rounded so that a moving camera does not compute it again at every step
			const float shrink = std::min(1.0f, 1280.0f / (b.x - a.x));
			const int width = std::max(16, ((int)((b.x - a.x) * shrink) + 15) / 16 * 16);
			const int height = std::max(16, (int)(width * (b.y - a.y) / (b.x - a.x)));
			for (auto it = surfaces.begin(); it != surfaces.end();)
				if (frame - it->second.used > 120)
				{
					if (it->second.texture)
						destroy_texture(it->second.texture);
					it = surfaces.erase(it);
				}
				else
					++it;
			Surface& s = surfaces[{ key, width, height }];
			s.used = frame;
			if (!s.texture || s.signature != signature)
			{
				s.width = width, s.height = height, s.signature = signature;
				s.pixels.assign((size_t)width * height, 0);
				render(s);
				if (!s.texture)
					s.texture = create_texture(width, height, Format::RGBA, false, false, s.pixels.data());
				else
					update_texture(s.texture, width, height, Format::RGBA, s.pixels.data());
			}
			if (s.texture)
				dl->AddImage(ImTextureRef(s.texture), a, b);
			w.data = s.data;
			return s.measure;
		}

		// A field of values between 0 and 1, from the background colour to the ink; its middle row is its data
		template<class Field> void paint(Surface& s, const model::GenerativeWidget& w, Field first)
		{
			// the field of the second engine, over the same picture
			const float ratio = (float)s.height / s.width;
			generation::Terrain ground;
			ground.seed = w.seed + 17;
			auto second = [&](float x, float y) {
				if (w.combine == 1)
					return generation::fbm(x * 6.0f, y * ratio * 6.0f, w.seed + 17, 4, 0.5f);
				if (w.combine == 2)
					return std::sqrt(generation::julia((x - 0.5f) * 3.2f, (y - 0.5f) * ratio * 3.2f, -0.8f, 0.156f, 72) / 72.0f);
				return std::min(ground.height(x * 6.0f, y * ratio * 6.0f), 1.0f);
			};
			auto field = [&](float x, float y) -> float {
				if (w.combine == 0)
					return first(x, y);
				const auto operation = (generation::Operation)w.operation;
				const float other = second(x, y), amount = (float)w.amount;
				if (operation == generation::Operation::Distort)
					return first(x + generation::shift(other, amount), y + generation::shift(second(y, x), amount));
				return generation::combine(std::clamp(first(x, y), 0.0f, 1.0f), other, operation, amount);
			};
			std::vector<double> sums((size_t)s.height, 0.0);
			parallel(s.height, [&](int y) {
				for (int x = 0; x < s.width; x++)
				{
					const float v = std::clamp(field((x + 0.5f) / s.width, (y + 0.5f) / s.height), 0.0f, 1.0f);
					s.pixels[(size_t)y * s.width + x] = bytes(blend(w.background, w.color, v));
					sums[y] += v;
				}
			});
			double sum = 0.0;
			for (const double part : sums)
				sum += part;
			s.measure = (float)(sum / ((double)s.width * s.height));
			s.data.clear();
			for (int i = 0; i < 64; i++)
				s.data.push_back(std::clamp(field((i + 0.5f) / 64.0f, 0.5f), 0.0f, 1.0f));
		}

		// The Julia set of c, chosen on a circle by p; q zooms
		float fractal(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key)
		{
			const float angle = p * 2.0f * pi + (float)time * 0.1f;
			const float cr = 0.7885f * std::cos(angle), ci = 0.7885f * std::sin(angle);
			const float span = 3.2f / (1.0f + 3.0f * q), ratio = (b.y - a.y) / (b.x - a.x);
			const int steps = 24 + w.detail * 12;
			return surface(dl, a, b, w, key, signature_of(w, p, q, time), [&](Surface& s) {
				paint(s, w, [&](float x, float y) {
					const float n = generation::julia((x - 0.5f) * span, (y - 0.5f) * ratio * span, cr, ci, steps);
					return n >= steps ? 0.0f : std::sqrt(n / steps);
				});
			});
		}

		// Layers of noise: p sets the size of the shapes, q their roughness
		float clouds(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key)
		{
			const float scale = 2.0f + p * 12.0f, gain = 0.25f + q * 0.55f, ratio = (b.y - a.y) / (b.x - a.x);
			const int octaves = 3 + w.detail / 2;
			return surface(dl, a, b, w, key, signature_of(w, p, q, time), [&](Surface& s) {
				paint(s, w, [&](float x, float y) {
					return (generation::fbm(x * scale + (float)time * 0.3f, y * ratio * scale + (float)time * 0.15f, w.seed, octaves, gain) - 0.5f) * 1.8f + 0.5f;
				});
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
		float reaction(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, const void* key)
		{
			const int columns = 40 + w.detail * 16, rows = std::clamp((int)(columns * (b.y - a.y) / (b.x - a.x)), 8, 240);
			auto& s = w.state;
			if (!s || s->reaction.columns != columns || s->reaction.rows != rows || s->reaction.seed != w.seed)
			{
				s = std::make_shared<model::GenerativeWidget::State>();
				s->reaction.start(columns, rows, w.seed);
			}
			generation::Reaction& r = s->reaction;
			// once per frame; a still picture is brought to a developed state at once
			const int wanted = w.speed > 0.0 ? (s->frame == ImGui::GetFrameCount() ? 0 : 8) : std::max(0, 2000 - r.steps);
			const int warm_up = std::max(0, 1000 - r.steps);	// the drops alone show nothing
			r.step(0.02f + p * 0.04f, 0.055f + q * 0.012f, std::min(std::max(wanted, warm_up), 200));
			s->frame = ImGui::GetFrameCount();
			return surface(dl, a, b, w, key, signature_of(w, p, q, 0.0), [&](Surface& out) {
				paint(out, w, [&](float x, float y) {
					// between the four nearest cells
					const float gx = x * columns - 0.5f, gy = y * rows - 0.5f;
					const int x0 = (int)std::floor(gx), y0 = (int)std::floor(gy);
					const float u = gx - x0, v = gy - y0;
					auto at = [&](int i, int j) { return r.v[(size_t)((j + rows) % rows) * columns + (i + columns) % columns]; };
					const float value = (at(x0, y0) * (1.0f - u) + at(x0 + 1, y0) * u) * (1.0f - v) + (at(x0, y0 + 1) * (1.0f - u) + at(x0 + 1, y0 + 1) * u) * v;
					return value * 3.0f;
				});
			});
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

		// The ground seen from a flying camera: along each column of pixels, from near to far, a point of the ground
		// covers what it rises above the nearer ones. p raises the relief, q the water.
		float terrain(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key)
		{
			generation::Terrain ground;
			ground.shape = (generation::Terrain::Shape)w.shape, ground.seed = w.seed, ground.detail = w.detail;
			ground.water = q * 0.45f;
			const float relief = 0.4f + p * 1.6f;
			const float far_at = 14.0f, growth = 0.02f - w.detail * 0.0016f;
			const bool canyon = ground.shape == generation::Terrain::Shape::Canyon;
			// flies along the valley or the canyon
			const float travel = (float)time * 0.6f;
			const bool follows = ground.shape != generation::Terrain::Shape::Mountains;
			const float turn = (float)w.heading * pi / 180.0f;
			const float ex = follows ? ground.path(travel) : 0.0f, ez = travel;
			const float fx = std::sin(turn), fz = std::cos(turn);
			const float eye = std::max((0.45f + (float)w.altitude * 2.0f) * relief, ground.height(ex, ez) * relief + 0.15f);
			const uint32_t sky = (w.background & 0xFF) != 0 ? w.background | 0xFF : 0x6C8FB4FFu;
			const uint32_t haze = blend(sky, 0xFFFFFFFFu, 0.45f);
			// towards the sun, from the left and above
			const float sun_x = -0.65f, sun_y = 0.65f, sun_z = -0.39f;

			return surface(dl, a, b, w, key, signature_of(w, p, q, time), [&](Surface& s) {
				const float horizon = s.height * 0.34f, focal = s.width * 0.75f;
				parallel(s.width, [&](int px) {
					uint32_t* column = s.pixels.data() + px;
					for (int y = 0; y < s.height; y++)
						column[(size_t)y * s.width] = bytes(blend(sky, haze, y / std::max(horizon, 1.0f)));
					const float k = (px + 0.5f - s.width * 0.5f) / focal;
					float bottom = (float)s.height;
					uint32_t before = 0;
					for (float d = 0.1f; d < far_at && bottom > 0.0f; d += std::max(0.004f, d * growth))
					{
						const float x = ex + fx * d + fz * k * d, z = ez + fz * d - fx * k * d;
						const float h = ground.height(x, z);
						const float top = horizon + (eye - h * relief) / d * focal;
						if (top >= bottom)
							continue;
						// the slope of the ground, seen only where the point shows
						const float step = std::max(0.02f, d * 0.004f);
						const float nx = -(ground.height(x + step, z) - h) * relief / step, nz = -(ground.height(x, z + step) - h) * relief / step;
						const float light = (nx * sun_x + sun_y + nz * sun_z) / std::sqrt(nx * nx + 1.0f + nz * nz);
						uint32_t color = blend(w.color | 0xFF, w.accent | 0xFF, (h - ground.water) / 0.55f);
						// steep slopes are bare rock, flat heights take the snow
						const float flat = 1.0f / std::sqrt(nx * nx + 1.0f + nz * nz);
						if (canyon)
							color = blend(color, 0x3A1E10FFu, 0.18f * std::clamp(std::sin(h * 56.0f) * 2.0f, 0.0f, 1.0f));
						else
						{
							color = blend(color, w.accent | 0xFF, (0.7f - flat) * 2.5f);
							color = blend(color, 0xF4F7FAFFu, (h - 0.72f) * 8.0f * flat + (generation::noise(x * 9.0f, z * 9.0f, w.seed + 9) - 0.5f) * (h > 0.6f));
						}
						// grain of the ground
						color = blend(color, 0x000000FFu, generation::noise(x * 14.0f, z * 14.0f, w.seed + 8) * 0.16f);
						color = light > 0.55f ? blend(color, 0xFFF4DCFFu, (light - 0.55f) * 0.6f) : blend(color, 0x0B1020FFu, (0.55f - light) * 0.75f);
						// water, its ripples and the sky it mirrors, with a soft shore
						const float wet = std::clamp(1.0f - (h - ground.water) / 0.006f, 0.0f, 1.0f);
						if (wet > 0.0f)
						{
							const float ripple = generation::noise(x * 7.0f + (float)time, z * 7.0f, 3) - 0.5f;
							color = blend(color, blend(0x1F4E79FFu, sky, 0.2f + d / far_at + ripple * 0.3f), wet);
						}
						color = blend(color, haze, std::pow(d / far_at, 1.3f) * (float)w.fog * 1.4f);
						// from the colour of the nearer point to this one, the edge of the top pixel shared with what is behind
						if (!before)
							before = color;
						const int from = std::max((int)std::floor(top), 0), to = std::min((int)std::ceil(bottom), s.height);
						for (int y = from; y < to; y++)
						{
							uint32_t& pixel = column[(size_t)y * s.width];
							const float covered = std::min((float)y + 1.0f, bottom) - std::max((float)y, top);
							if (covered <= 0.0f)
								continue;
							const uint32_t ink = bytes(blend(before, color, (bottom - y) / std::max(bottom - top, 1.0f)));
							// a pixel already begun by the nearer point gets the rest
							const float room = std::min((float)y + 1.0f, bottom) - (float)y;
							pixel = blend(pixel, ink, covered / std::max(room, 0.001f));
						}
						bottom = top, before = color;
					}
				});
				// the data: the ground across the view, a little ahead
				s.data.clear();
				double sum = 0.0;
				for (int j = 0; j < 64; j++)
				{
					const float side = ((float)j / 63.0f - 0.5f) * 4.5f;
					const float h = std::clamp(ground.height(ex + fx * 3.0f + fz * side, ez + fz * 3.0f - fx * side), 0.0f, 1.0f);
					s.data.push_back(h), sum += h;
				}
				s.measure = (float)(sum / 64.0);
			});
		}
	}

	const char* default_shader()
	{
		return R"(vec4 shade(vec2 uv)
{
    float time = param[0].x, a = param[1].x, b = param[1].y;
    vec2 p = (uv - 0.5) * vec2(param[0].y / param[0].z, 1.0) * (2.0 + 8.0 * a);
    for (int i = 1; i <= int(param[1].z); i++)
        p += (0.2 + 0.6 * b) / float(i) * sin(float(i) * p.yx + time + param[0].w);
    float v = 0.5 + 0.5 * sin(p.x + p.y);
    vec3 c = mix(param[4].rgb, param[2].rgb, v);
    return vec4(mix(c, param[3].rgb, smoothstep(0.7, 1.0, v)), 1.0);
}
)";
	}

	namespace
	{
		// One compiled shader per source, one picture per widget and size
		struct Compiled { imgui_app::render::Shader shader = 0; std::string error; };
		std::map<std::string, Compiled> shaders;
		struct GpuPicture
		{
			std::unique_ptr<imgui_app::render::Target> target[2];	// the second one only when passes are read
			int front = 0;
			std::string name;
			std::array<float, imgui_app::render::shader_params> drawn{};
			imgui_app::render::Shader shader = 0;
			std::array<ImTextureID, imgui_app::render::shader_images> images{};
			uint64_t mesh = 0;						// of a solid
			int used = 0;
		};
		std::map<std::tuple<const void*, int, int>, GpuPicture> gpu_pictures;
		std::map<std::string, Compiled> solid_shaders;
		// the last finished picture of each name
		struct Pass
		{
			imgui_app::render::Target* target = nullptr;	// of one of gpu_pictures
			int width = 0, height = 0;
		};
		std::map<std::string, Pass> passes;

		// Before the targets of a picture go away
		void forget_passes(const GpuPicture& picture)
		{
			std::erase_if(passes, [&](const auto& pass) {
				return pass.second.target == picture.target[0].get() || pass.second.target == picture.target[1].get();
			});
		}

	}

	bool read_pass(const std::string& name, const std::vector<std::array<float, 2>>& places, std::vector<std::array<float, 4>>& values)
	{
		const auto it = passes.find(name);
		if (it == passes.end())
			return false;
		const Pass& pass = it->second;
		// floats for the shaders, bytes for the solids
		std::vector<float> floats;
		std::vector<uint8_t> bytes;
		if (!pass.target->read_floats(floats) && !pass.target->read(bytes))
			return false;
		values.clear();
		for (const auto& [u, v] : places)
		{
			const int x = std::clamp((int)(u * pass.width), 0, pass.width - 1), y = std::clamp((int)(v * pass.height), 0, pass.height - 1);
			const size_t at = ((size_t)y * pass.width + x) * 4;
			std::array<float, 4> value{};
			for (int k = 0; k < 4; k++)
				value[k] = floats.empty() ? bytes[at + k] / 255.0f : floats[at + k];
			values.push_back(value);
		}
		return true;
	}

	std::string draw_shader(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const std::string& code, std::array<float, 32> params, double time, const void* key,
		const std::array<ShaderInput, 4>& inputs, const std::string& name)
	{
		auto [entry, added] = shaders.try_emplace(code);
		Compiled& c = entry->second;
		if (added)
			c.shader = imgui_app::render::create_shader(code, &c.error);
		// sizes by steps of 64 pixels, so that a zoom does not make a new picture at every frame
		auto step = [](float v) { return std::clamp(((int)v + 63) / 64 * 64, 64, 1024); };
		const int width = step(b.x - a.x), height = step(b.y - a.y);
		const int frame = ImGui::GetFrameCount();
		// the pictures no longer shown, and the passes which were theirs
		std::erase_if(gpu_pictures, [&](const auto& entry) {
			const GpuPicture& old = entry.second;
			if (old.used >= frame - 120)
				return false;
			forget_passes(old);
			return true;
		});
		GpuPicture& s = gpu_pictures[{ key, width, height }];
		const bool done = s.used == frame;			// drawn already in this frame: a pass goes on once per frame
		s.used = frame;
		std::array<ImTextureID, imgui_app::render::shader_images> textures{};
		bool chained = false;						// what is read may change without its texture changing
		for (size_t i = 0; i < textures.size(); i++)
		{
			textures[i] = inputs[i].texture;
			if (inputs[i].pass.empty())
				continue;
			const auto it = passes.find(inputs[i].pass);
			textures[i] = it == passes.end() ? ImTextureID() : it->second.target->texture();
			chained = true;
		}
		// a picture read is never the one written: a pass which reads passes takes turns between two
		const int back = chained ? 1 - s.front : s.front;
		// a pass keeps floats, so that it can hold the state of a simulation
		if (s.name != name)
			forget_passes(s), s.target[0].reset(), s.target[1].reset(), s.name = name, s.shader = 0;
		if (!s.target[back])
			s.target[back] = imgui_app::render::create_target(width, height, !name.empty());
		if (!c.shader || !s.target[back] || !s.target[back]->valid())
			return c.error.empty() ? "shaders are not available" : c.error;
		params[0] = (float)time, params[1] = b.x - a.x, params[2] = b.y - a.y;
		// a picture which does not change is drawn once
		if (!done && (chained || s.shader != c.shader || s.drawn != params || s.images != textures))
		{
			s.target[back]->shade(c.shader, params.data(), textures.data(), (int)textures.size());
			s.front = back, s.shader = c.shader, s.drawn = params, s.images = textures;
		}
		const auto& shown = s.target[s.front];
		if (!shown)
			return std::string();
		if (!name.empty())
			passes[name] = { shown.get(), width, height };
		dl->AddImage(shown->texture(), a, b, shown->uv0(), shown->uv1());
		return std::string();
	}

	namespace
	{
		void gpu(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key, ImTextureID image)
		{
			std::array<float, 32> params{ 0.0f, 0.0f, 0.0f, (float)w.seed, p, q, (float)w.detail };
			const uint32_t colors[] = { w.color, w.accent, w.background };
			for (int i = 0; i < 12; i++)
				params[8 + i] = (float)((colors[i / 4] >> (24 - i % 4 * 8)) & 0xFF) / 255.0f;
			const std::string error = draw_shader(dl, a, b, w.code.empty() ? default_shader() : w.code, params, time, key, { ShaderInput{ image, {} }, ShaderInput{ 0, w.input } }, w.output);
			if (!error.empty())
				dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(a.x + 6.0f, a.y + 6.0f), IM_COL32(255, 120, 100, 255),
					error.c_str(), nullptr, b.x - a.x - 12.0f);
		}
	}

	std::string shader_error(const std::string& code)
	{
		const auto it = shaders.find(code.empty() ? default_shader() : code);
		if (it != shaders.end())
			return it->second.error;
		const auto solid = solid_shaders.find(code);
		return solid == solid_shaders.end() ? std::string() : solid->second.error;
	}

	namespace
	{
		using imgui_app::render::Vertex;

		// A surface (u, v) -> vertex cut into columns x rows squares
		template<class Surface> void grid(std::vector<Vertex>& out, int columns, int rows, Surface at)
		{
			for (int i = 0; i < columns; i++)
				for (int j = 0; j < rows; j++)
				{
					const float u0 = (float)i / columns, u1 = (float)(i + 1) / columns, v0 = (float)j / rows, v1 = (float)(j + 1) / rows;
					out.insert(out.end(), { at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v0), at(u1, v1), at(u0, v1) });
				}
		}

		// The triangles of a solid: cube, sphere, torus, relief
		std::vector<Vertex> solid(int shape, int detail, int seed, float relief)
		{
			std::vector<Vertex> out;
			const float turn = 2.0f * pi;
			if (shape == 0)
				for (int face = 0; face < 6; face++)
					grid(out, 1, 1, [face](float u, float v) {
						const int axis = face / 2;
						Vertex s{};
						s.normal[axis] = face % 2 ? 1.0f : -1.0f;
						s.position[axis] = 0.75f * s.normal[axis];
						s.position[(axis + 1) % 3] = 1.5f * (u - 0.5f);
						s.position[(axis + 2) % 3] = 1.5f * (v - 0.5f);
						// an image stands upright on the sides
						const float x = s.position[0] / 1.5f, y = s.position[1] / 1.5f, z = s.position[2] / 1.5f, way = s.normal[axis];
						s.uv[0] = 0.5f + (axis == 0 ? -way * z : axis == 2 ? way * x : x);
						s.uv[1] = 0.5f + (axis == 1 ? way * z : -y);
						return s;
					});
			else if (shape == 1)
				grid(out, 8 * detail, 4 * detail, [turn](float u, float v) {
					const float ring = std::sin(pi * v);
					const float n[3] = { ring * std::cos(turn * u), std::cos(pi * v), ring * std::sin(turn * u) };
					return Vertex{ { n[0], n[1], n[2] }, { n[0], n[1], n[2] }, { u, v } };
				});
			else if (shape == 2)
				grid(out, 10 * detail, 5 * detail, [turn](float u, float v) {
					const float c = std::cos(turn * u), s = std::sin(turn * u), cv = std::cos(turn * v), sv = std::sin(turn * v);
					return Vertex{ { (0.8f + 0.35f * cv) * c, 0.35f * sv, (0.8f + 0.35f * cv) * s }, { cv * c, sv, cv * s }, { u, v } };
				});
			else
			{
				generation::Terrain ground;
				ground.seed = seed, ground.detail = detail, ground.water = 0.2f;
				auto height = [&](float u, float v) { return (ground.height(6.0f * u, 6.0f * v) - 0.3f) * relief; };
				grid(out, 16 * detail, 16 * detail, [&](float u, float v) {
					const float e = 0.005f, width = 2.6f, y = height(u, v);
					Vertex s{ { width * (u - 0.5f), y, width * (v - 0.5f) }, { height(u - e, v) - height(u + e, v), 2.0f * e * width, height(u, v - e) - height(u, v + e) }, { u, v } };
					return s;
				});
			}
			return out;
		}

		constexpr const char* solid_shader = R"(vec4 shade(vec3 position, vec3 normal, vec2 uv)
{
    float light = max(dot(normalize(normal), param[0].xyz), 0.0);
    // param[3].x: an image; else a colour by the height, from param[1].w over 1 / param[2].w
    vec3 c = param[3].x > 0.5 ? texture(image0, uv).rgb
        : mix(param[1].rgb, param[2].rgb, clamp((position.y - param[1].w) * param[2].w, 0.0, 1.0));
    return vec4(c * (0.25 + 0.75 * light), 1.0);
}
)";

		// The triangles of points given by a script, flat shaded
		std::vector<Vertex> faceted(const std::vector<float>& points)
		{
			float low[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, high[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
			for (size_t i = 0; i < points.size(); i++)
				if (i % 5 < 3)
					low[i % 5] = std::min(low[i % 5], points[i]), high[i % 5] = std::max(high[i % 5], points[i]);
			std::vector<Vertex> out(points.size() / 15 * 3);
			for (size_t i = 0; i < out.size(); i += 3)
			{
				const float* p = &points[i * 5];
				const float u[3] = { p[5] - p[0], p[6] - p[1], p[7] - p[2] }, v[3] = { p[10] - p[0], p[11] - p[1], p[12] - p[2] };
				float n[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
				// towards the outside, taken as away from the origin
				const bool inward = n[0] * (p[0] + p[5] + p[10]) + n[1] * (p[1] + p[6] + p[11]) + n[2] * (p[2] + p[7] + p[12]) < 0.0f;
				for (int c = 0; c < 3; c++)
				{
					const float* q = p + c * 5;
					Vertex& s = out[i + c];
					for (int k = 0; k < 3; k++)
						s.position[k] = q[k], s.normal[k] = inward ? -n[k] : n[k];
					s.uv[0] = q[3], s.uv[1] = q[4];
					if (q[3] < 0.0f)				// none given: seen from above
						s.uv[0] = (q[0] - low[0]) / std::max(high[0] - low[0], 0.001f), s.uv[1] = (q[2] - low[2]) / std::max(high[2] - low[2], 0.001f);
				}
			}
			return out;
		}

		// FNV-1a of what makes a mesh
		uint64_t mesh_id(const SolidView& view)
		{
			uint64_t hash = 14695981039346656037ull;
			auto add = [&hash](const void* data, size_t size) {
				for (size_t i = 0; i < size; i++)
					hash = (hash ^ ((const unsigned char*)data)[i]) * 1099511628211ull;
			};
			if (view.points)
				add(view.points->data(), view.points->size() * sizeof(float));
			else
			{
				const int made[] = { view.shape, view.detail, view.shape == 3 ? view.seed : 0 };
				add(made, sizeof(made));
			}
			if (view.instances)
				add(view.instances->data(), view.instances->size() * sizeof(float));
			return hash;
		}
	}

	const char* default_solid_shader() { return solid_shader; }

	// Forward, right and up of a camera which turned by `turn` (1 = a full turn) and tilts by `tilt` (0.5 is level)
	static void camera_axes(float turn, float tilt, float (&r)[3][3])
	{
		const float yaw = 2.0f * pi * turn, angle = -(tilt - 0.5f) * pi;
		const float cy = std::cos(yaw), sy = std::sin(yaw), ct = std::cos(angle), st = std::sin(angle);
		const float axes[3][3] = { { cy, 0.0f, sy }, { st * sy, ct, -st * cy }, { -ct * sy, st, ct * cy } };
		std::copy(&axes[0][0], &axes[0][0] + 9, &r[0][0]);
	}

	void place_camera(SolidCamera camera, model::CameraState& state, SolidView& view)
	{
		if (camera == SolidCamera::Fps)
		{
			// starts where the orbit camera would be, then looks around from there
			float r[3][3];
			camera_axes(view.turn, view.tilt, r);
			for (int k = 0; k < 3; k++)
				state.eye[k] = state.move[k] - view.distance * r[2][k];
			view.turn += state.turn;
			view.tilt = std::clamp(view.tilt + state.tilt, 0.02f, 0.98f);
			camera_axes(view.turn, view.tilt, r);
			for (int k = 0; k < 3; k++)
				view.target[k] = state.eye[k] + r[2][k];
			view.eye = &state.eye;
			return;
		}
		view.distance *= state.zoom;
		for (int k = 0; k < 3; k++)
			view.target[k] += state.move[k];
		if (camera == SolidCamera::Iso)
		{
			// seen from 30 degrees above, on a corner; turns by quarters
			view.turn = std::round((view.turn + state.turn) * 4.0f) / 4.0f + 0.125f;
			view.tilt = 0.5f + 30.0f / 180.0f;
			view.ortho = true;
		}
		else
		{
			view.turn += state.turn;
			view.tilt = std::clamp(view.tilt + state.tilt, 0.0f, 1.0f);
		}
	}

	void camera_on_path(const std::vector<CameraStep>& steps, float at, SolidView& view, std::array<float, 3>& eye)
	{
		// Catmull-Rom
		const int n = (int)steps.size();
		const float along = std::isfinite(at) ? std::clamp(at, 0.0f, 1.0f) * (float)(n - 1) : 0.0f;
		const int i = std::min((int)along, n - 2);
		const float t = along - (float)i;
		for (int k = 0; k < 6; k++)
		{
			const float a0 = steps[std::max(i - 1, 0)][k], a1 = steps[i][k], a2 = steps[i + 1][k], a3 = steps[std::min(i + 2, n - 1)][k];
			const float value = a1 + 0.5f * t * (a2 - a0 + t * (2.0f * a0 - 5.0f * a1 + 4.0f * a2 - a3 + t * (3.0f * (a1 - a2) + a3 - a0)));
			(k < 3 ? eye[k] : view.target[k - 3]) = value;
		}
		view.eye = &eye;
	}

	void follow_camera(const void* key, float seconds, SolidView& view, std::array<float, 3>& eye)
	{
		if (!(seconds > 0.0f))
			return;
		static std::map<const void*, CameraStep> places;
		const CameraStep wanted{ eye[0], eye[1], eye[2], view.target[0], view.target[1], view.target[2] };
		auto [place, first] = places.try_emplace(key, wanted);
		const float part = first ? 1.0f : 1.0f - std::exp(-ImGui::GetIO().DeltaTime / seconds);
		for (int k = 0; k < 6; k++)
			place->second[k] += (wanted[k] - place->second[k]) * part;
		for (int k = 0; k < 3; k++)
			eye[k] = place->second[k], view.target[k] = place->second[k + 3];
	}

	bool camera_key(SolidCamera camera, ImGuiKey key)
	{
		const bool sideways = key == ImGuiKey_LeftArrow || key == ImGuiKey_RightArrow || key == ImGuiKey_A || key == ImGuiKey_Q || key == ImGuiKey_D;
		if (camera == SolidCamera::Iso)
			return sideways;
		return camera == SolidCamera::Fps && (sideways || key == ImGuiKey_UpArrow || key == ImGuiKey_DownArrow || key == ImGuiKey_W || key == ImGuiKey_Z || key == ImGuiKey_S);
	}

	void drive_camera(SolidCamera camera, model::CameraState& state, const SolidView& view, float height, bool held, bool over)
	{
		const ImGuiIO& io = ImGui::GetIO();
		// a press is not a drag, even where the pointer jumps to it (touch screens)
		const ImVec2 delta = io.MouseClicked[0] || io.MouseClicked[1] ? ImVec2(0.0f, 0.0f) : io.MouseDelta;
		const bool left = held && ImGui::IsMouseDown(ImGuiMouseButton_Left), right = held && ImGui::IsMouseDown(ImGuiMouseButton_Right);
		float r[3][3];
		camera_axes(view.turn, view.tilt, r);
		// units of the scene per pixel, at the point looked at
		const float unit = 2.0f * view.distance * std::tan(view.fov * pi / 360.0f) / std::max(height, 1.0f);
		auto move = [&state](const float* way, float by) {
			for (int k = 0; k < 3; k++)
				state.move[k] += way[k] * by;
		};
		// the drag turns by 0.008 radian per pixel: a turn is 2 pi, the whole tilt is pi
		if ((camera == SolidCamera::Orbit && left) || (camera == SolidCamera::Fps && (left || right)))
		{
			state.turn -= delta.x * 0.00127f;
			state.tilt = std::clamp(state.tilt + delta.y * 0.00255f, -1.0f, 1.0f);
		}
		// the flat direction the camera looks to
		const float ahead[3] = { -r[0][2], 0.0f, r[0][0] };
		if (camera == SolidCamera::Orbit && right)
		{
			move(r[0], -delta.x * unit);
			move(r[1], delta.y * unit);
		}
		else if (camera == SolidCamera::Iso && (left || right))
		{
			move(r[0], -delta.x * unit);
			move(ahead, delta.y * unit / 0.5f);		// the ground is seen at 30 degrees
		}
		if (camera != SolidCamera::Fps && over && io.MouseWheel != 0.0f)
			state.zoom = std::clamp(state.zoom * std::pow(0.88f, io.MouseWheel), 0.05f, 20.0f);
		if (camera == SolidCamera::Iso)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) || ImGui::IsKeyPressed(ImGuiKey_A, false) || ImGui::IsKeyPressed(ImGuiKey_Q, false))
				state.turn -= 0.25f;
			if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) || ImGui::IsKeyPressed(ImGuiKey_D, false))
				state.turn += 0.25f;
		}
		else if (camera == SolidCamera::Fps)
		{
			const float step = 2.0f * io.DeltaTime;
			auto down = [](ImGuiKey a, ImGuiKey b, ImGuiKey c) { return ImGui::IsKeyDown(a) || ImGui::IsKeyDown(b) || ImGui::IsKeyDown(c); };
			// arrows, WASD or ZQSD
			move(ahead, step * (down(ImGuiKey_UpArrow, ImGuiKey_W, ImGuiKey_Z) - down(ImGuiKey_DownArrow, ImGuiKey_S, ImGuiKey_S)));
			move(r[0], step * (down(ImGuiKey_RightArrow, ImGuiKey_D, ImGuiKey_D) - down(ImGuiKey_LeftArrow, ImGuiKey_A, ImGuiKey_Q)));
		}
	}

	// The nearest triangle of the copies which the ray crosses (Moller-Trumbore)
	static void hit(const std::vector<imgui_app::render::Vertex>& vertices, const std::vector<float>* instances, const float* origin, const float* direction, SolidPick& pick)
	{
		static const float alone[5] = { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
		const int copies = instances && !instances->empty() ? (int)(instances->size() / 5) : 1;
		float nearest = FLT_MAX;
		auto cross = [](const float* u, const float* v, float* out) {
			out[0] = u[1] * v[2] - u[2] * v[1], out[1] = u[2] * v[0] - u[0] * v[2], out[2] = u[0] * v[1] - u[1] * v[0];
		};
		auto dot = [](const float* u, const float* v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
		for (int i = 0; i < copies; i++)
		{
			const float* at = instances && !instances->empty() ? &(*instances)[(size_t)i * 5] : alone;
			if (at[3] == 0.0f)
				continue;
			// the ray as the copy sees it: moved, turned back, scaled; distances along it stay the same
			const float c = std::cos(2.0f * pi * at[4]), s = std::sin(2.0f * pi * at[4]);
			const float o[3] = { origin[0] - at[0], origin[1] - at[1], origin[2] - at[2] };
			const float from[3] = { (c * o[0] - s * o[2]) / at[3], o[1] / at[3], (s * o[0] + c * o[2]) / at[3] };
			const float way[3] = { (c * direction[0] - s * direction[2]) / at[3], direction[1] / at[3], (s * direction[0] + c * direction[2]) / at[3] };
			for (size_t v = 0; v + 2 < vertices.size(); v += 3)
			{
				const float* a = vertices[v].position;
				float e1[3], e2[3], t[3], p[3], q[3];
				for (int k = 0; k < 3; k++)
					e1[k] = vertices[v + 1].position[k] - a[k], e2[k] = vertices[v + 2].position[k] - a[k], t[k] = from[k] - a[k];
				cross(way, e2, p);
				const float det = dot(e1, p);
				if (std::fabs(det) < 1e-9f)
					continue;
				const float u = dot(t, p) / det;
				cross(t, e1, q);
				const float w = dot(way, q) / det, distance = dot(e2, q) / det;
				if (u < 0.0f || w < 0.0f || u + w > 1.0f || distance <= 0.0f || distance >= nearest)
					continue;
				nearest = distance, pick.instance = i;
				for (int k = 0; k < 3; k++)
					pick.point[k] = origin[k] + direction[k] * distance;
			}
		}
	}

	std::string draw_solid(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SolidView& view, const void* key)
	{
		auto [entry, added] = solid_shaders.try_emplace(view.code.empty() ? solid_shader : view.code);
		Compiled& compiled = entry->second;
		if (added)
			compiled.shader = imgui_app::render::create_mesh_shader(entry->first, &compiled.error);
		const imgui_app::render::Shader shader = compiled.shader;
		struct Mesh
		{
			imgui_app::render::Mesh mesh = 0;
			float low = 0.0f, high = 1.0f;			// its heights
			std::vector<Vertex> vertices;			// kept to find what a click hits
		};
		static std::map<uint64_t, Mesh> meshes;
		const uint64_t id = mesh_id(view);
		if (meshes.size() > 64)
		{
			for (const auto& [old, made] : meshes)
				imgui_app::render::destroy_mesh(made.mesh);
			meshes.clear();
		}
		Mesh& made = meshes[id];
		if (!made.mesh)
		{
			std::vector<Vertex> vertices = view.points ? faceted(*view.points) : solid(view.shape, std::clamp(view.detail, 1, 10), view.seed, 0.9f);
			made.low = FLT_MAX, made.high = -FLT_MAX;
			for (const Vertex& v : vertices)
				made.low = std::min(made.low, v.position[1]), made.high = std::max(made.high, v.position[1]);
			// x, y, z, scale, turn: the layout of render::Instance
			const int copies = view.instances ? (int)(view.instances->size() / 5) : 0;
			const auto* instances = copies ? reinterpret_cast<const imgui_app::render::Instance*>(view.instances->data()) : nullptr;
			if (vertices.size() * (size_t)std::max(copies, 1) > 5000000)
				return "too many instances for this shape: lower the detail";
			if (copies)
			{
				// the colour goes over the heights of all the copies
				float low = FLT_MAX, high = -FLT_MAX;
				for (int i = 0; i < copies; i++)
				{
					low = std::min(low, instances[i].at[1] + instances[i].scale * made.low);
					high = std::max(high, instances[i].at[1] + instances[i].scale * made.high);
				}
				made.low = low, made.high = high;
			}
			made.mesh = imgui_app::render::create_mesh(vertices.data(), (int)vertices.size(), instances, copies);
			made.vertices = std::move(vertices);
		}
		const imgui_app::render::Mesh mesh = made.mesh;

		auto step = [](float v) { return std::clamp(((int)v + 63) / 64 * 64, 64, 1024); };
		const int width = step(b.x - a.x), height = step(b.y - a.y), frame = ImGui::GetFrameCount();
		GpuPicture& s = gpu_pictures[{ key, width, height }];
		s.used = frame;
		if (!shader || !mesh)
			return compiled.error.empty() ? "3D is not available" : compiled.error;

		// the camera: `r` holds its right, up and forward directions, `move` the origin seen from it
		float r[3][3], move[3];
		float distance = std::max(view.distance, 0.1f);
		if (view.eye)
		{
			auto unit = [](float* v) {
				const float length = std::max(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), 1e-6f);
				v[0] /= length, v[1] /= length, v[2] /= length;
			};
			float* f = r[2];
			for (int k = 0; k < 3; k++)
				f[k] = view.target[k] - (*view.eye)[k];
			unit(f);
			// right = vertical x forward, any level direction when looking straight down
			r[0][0] = f[2], r[0][1] = 0.0f, r[0][2] = -f[0];
			if (std::fabs(f[0]) + std::fabs(f[2]) < 1e-5f)
				r[0][0] = 1.0f;
			unit(r[0]);
			r[1][0] = f[1] * r[0][2] - f[2] * r[0][1], r[1][1] = f[2] * r[0][0] - f[0] * r[0][2], r[1][2] = f[0] * r[0][1] - f[1] * r[0][0];
			for (int i = 0; i < 3; i++)
				move[i] = -(r[i][0] * (*view.eye)[0] + r[i][1] * (*view.eye)[1] + r[i][2] * (*view.eye)[2]);
		}
		else
		{
			camera_axes(view.turn, view.tilt, r);
			for (int i = 0; i < 3; i++)
				move[i] = (i == 2 ? distance : 0.0f) - (r[i][0] * view.target[0] + r[i][1] * view.target[1] + r[i][2] * view.target[2]);
		}
		// perspective: y of clip space goes down
		const float focal = 1.0f / std::tan(std::clamp(view.fov, 10.0f, 120.0f) * pi / 360.0f);
		const float near_at = 0.3f, far_at = 100.0f, depth = far_at / (far_at - near_at);
		const float aspect = (b.x - a.x) / (b.y - a.y);
		std::array<float, imgui_app::render::shader_params> params{};
		for (int j = 0; j < 3; j++)
		{
			float* column = &params[16 + 4 * j];
			column[0] = focal * r[0][j] / aspect, column[1] = -focal * r[1][j], column[2] = depth * r[2][j], column[3] = r[2][j];
		}
		params[28] = focal * move[0] / aspect, params[29] = -focal * move[1], params[30] = depth * (move[2] - near_at), params[31] = move[2];
		if (view.ortho)
		{
			// same framing at the point looked at; depths from -50 to 100 units
			const float scale = focal / distance;
			for (int j = 0; j < 3; j++)
			{
				float* column = &params[16 + 4 * j];
				column[0] = scale * r[0][j] / aspect, column[1] = -scale * r[1][j], column[2] = r[2][j] / 150.0f, column[3] = 0.0f;
			}
			params[28] = scale * move[0] / aspect, params[29] = -scale * move[1], params[30] = (move[2] + 50.0f) / 150.0f, params[31] = 1.0f;
		}
		if (view.pick)
		{
			// the ray of the place, in the camera then in the solid: p = r^T (seen - move)
			const float x = (view.pick->at.x - a.x) / (b.x - a.x) * 2.0f - 1.0f, y = (view.pick->at.y - a.y) / (b.y - a.y) * 2.0f - 1.0f;
			const float across = view.ortho ? distance / focal : 1.0f / focal;
			const float from[3] = { view.ortho ? x * aspect * across : 0.0f, view.ortho ? -y * across : 0.0f, view.ortho ? -100.0f : 0.0f };
			const float way[3] = { view.ortho ? 0.0f : x * aspect * across, view.ortho ? 0.0f : -y * across, 1.0f };
			float origin[3], direction[3];
			for (int k = 0; k < 3; k++)
			{
				origin[k] = r[0][k] * (from[0] - move[0]) + r[1][k] * (from[1] - move[1]) + r[2][k] * (from[2] - move[2]);
				direction[k] = r[0][k] * way[0] + r[1][k] * way[1] + r[2][k] * way[2];
			}
			hit(made.vertices, view.instances, origin, direction, *view.pick);
		}
		// the light stays with the camera: brought back into the frame of the solid
		const float light[3] = { 0.40f, 0.70f, -0.59f };
		for (int j = 0; j < 3; j++)
			params[j] = r[0][j] * light[0] + r[1][j] * light[1] + r[2][j] * light[2];
		const uint32_t colors[] = { view.color, view.accent };
		for (int i = 0; i < 8; i++)
			params[4 + i] = (float)((colors[i / 4] >> (24 - i % 4 * 8)) & 0xFF) / 255.0f;
		params[7] = made.low, params[11] = 1.0f / std::max(made.high - made.low, 0.001f);
		if (view.code.empty())
			params[12] = view.images[0].texture || !view.images[0].pass.empty() ? 1.0f : 0.0f;
		else
		{
			params[3] = (float)view.time;
			std::copy(view.params.begin(), view.params.end(), params.begin() + 12);
		}
		float clear[4];
		for (int i = 0; i < 4; i++)
			clear[i] = (float)((view.background >> (24 - i * 8)) & 0xFF) / 255.0f;
		// a still picture is drawn once
		std::array<ImTextureID, imgui_app::render::shader_images> textures{};
		bool chained = false;						// what is read may change without its texture changing
		for (size_t i = 0; i < textures.size(); i++)
		{
			textures[i] = view.images[i].texture;
			if (view.images[i].pass.empty())
				continue;
			const auto it = passes.find(view.images[i].pass);
			textures[i] = it == passes.end() ? ImTextureID() : it->second.target->texture();
			chained = true;
		}
		// a picture read is never the one written: a solid which reads passes takes turns between two
		const int back = chained ? 1 - s.front : s.front;
		if (!s.target[back])
			s.target[back] = imgui_app::render::create_target(width, height);
		if (!s.target[back] || !s.target[back]->valid())
			return "3D is not available";
		// a still picture is drawn once
		if (chained || s.shader != shader || s.drawn != params || s.mesh != id || s.images != textures)
		{
			s.target[back]->draw_mesh(shader, mesh, params.data(), clear, textures.data(), (int)textures.size());
			s.front = back, s.shader = shader, s.drawn = params, s.mesh = id, s.images = textures;
		}
		const auto& shown = s.target[s.front];
		if (!view.name.empty())
			passes[view.name] = { shown.get(), width, height };
		dl->AddImage(shown->texture(), a, b, shown->uv0(), shown->uv1());
		return std::string();
	}

	namespace
	{
		struct Kept { const void* owner; imgui_app::render::Mesh mesh; };
		std::map<int, Kept> kept;					// by the number given to the script
		int last_kept = 0;

		imgui_app::render::Mesh make_mesh(const std::vector<float>& corners)
		{
			static_assert(sizeof(imgui_app::render::Vertex) == 8 * sizeof(float));
			return imgui_app::render::create_mesh(reinterpret_cast<const imgui_app::render::Vertex*>(corners.data()), (int)(corners.size() / 8));
		}
	}

	int upload_mesh(const void* owner, const std::vector<float>& corners)
	{
		const imgui_app::render::Mesh mesh = make_mesh(corners);
		if (!mesh)
			return 0;
		kept[++last_kept] = { owner, mesh };
		return last_kept;
	}

	bool update_mesh(const void* owner, int number, const std::vector<float>& corners)
	{
		const auto it = kept.find(number);
		if (it == kept.end() || it->second.owner != owner)
			return false;
		const imgui_app::render::Mesh mesh = make_mesh(corners);
		if (!mesh)
			return false;
		// the backend frees the old one once no frame reads it
		imgui_app::render::destroy_mesh(it->second.mesh);
		it->second.mesh = mesh;
		return true;
	}

	bool release_mesh(const void* owner, int number)
	{
		const auto it = kept.find(number);
		if (it == kept.end() || it->second.owner != owner)
			return false;
		imgui_app::render::destroy_mesh(it->second.mesh);
		kept.erase(it);
		return true;
	}

	void release_meshes(const void* owner)
	{
		std::erase_if(kept, [owner](const auto& entry) {
			if (owner && entry.second.owner != owner)
				return false;
			imgui_app::render::destroy_mesh(entry.second.mesh);
			return true;
		});
	}

	int owned_meshes(const void* owner)
	{
		return (int)std::count_if(kept.begin(), kept.end(), [owner](const auto& entry) { return entry.second.owner == owner; });
	}

	std::string draw_scene(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const SceneView& view, const void* owner, const void* key)
	{
		auto [entry, added] = solid_shaders.try_emplace(view.code.empty() ? solid_shader : view.code);
		Compiled& compiled = entry->second;
		if (added)
			compiled.shader = imgui_app::render::create_mesh_shader(entry->first, &compiled.error);
		if (!compiled.shader)
			return compiled.error.empty() ? "3D is not available" : compiled.error;
		auto step = [](float v) { return std::clamp(((int)v + 63) / 64 * 64, 64, 2048); };
		const int width = step(b.x - a.x), height = step(b.y - a.y);
		GpuPicture& s = gpu_pictures[{ key, width, height }];
		s.used = ImGui::GetFrameCount();
		if (!s.target[0])
			s.target[0] = imgui_app::render::create_target(width, height);
		if (!s.target[0] || !s.target[0]->valid())
			return "3D is not available";

		// the camera: right, up and forward
		float r[3][3], move[3];
		auto unit = [](float* v) {
			const float length = std::max(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), 1e-6f);
			v[0] /= length, v[1] /= length, v[2] /= length;
		};
		for (int k = 0; k < 3; k++)
			r[2][k] = view.target[k] - view.eye[k];
		unit(r[2]);
		r[0][0] = r[2][2], r[0][1] = 0.0f, r[0][2] = -r[2][0];
		if (std::fabs(r[2][0]) + std::fabs(r[2][2]) < 1e-5f)
			r[0][0] = 1.0f;
		unit(r[0]);
		r[1][0] = r[2][1] * r[0][2] - r[2][2] * r[0][1], r[1][1] = r[2][2] * r[0][0] - r[2][0] * r[0][2], r[1][2] = r[2][0] * r[0][1] - r[2][1] * r[0][0];
		for (int i = 0; i < 3; i++)
			move[i] = -(r[i][0] * view.eye[0] + r[i][1] * view.eye[1] + r[i][2] * view.eye[2]);
		const float focal = 1.0f / std::tan(std::clamp(view.fov, 10.0f, 120.0f) * pi / 360.0f);
		const float depth = view.far_at / (view.far_at - view.near_at), aspect = (b.x - a.x) / (b.y - a.y);
		const float light[3] = { 0.40f, 0.82f, -0.41f };		// stays in the world

		std::array<ImTextureID, imgui_app::render::shader_images> textures{};
		for (size_t i = 0; i < textures.size(); i++)
		{
			textures[i] = view.images[i].texture;
			if (view.images[i].pass.empty())
				continue;
			const auto it = passes.find(view.images[i].pass);
			textures[i] = it == passes.end() ? ImTextureID() : it->second.target->texture();
		}

		std::vector<imgui_app::render::MeshDraw> draws;
		draws.reserve(view.draws.size());
		for (const SceneDraw& d : view.draws)
		{
			const auto it = kept.find(d.mesh);
			if (it == kept.end() || it->second.owner != owner)
				return "scene3d: unknown mesh " + std::to_string(d.mesh);
			// turn of the mesh: roll, then pitch, then yaw
			const float y = d.turn[0] * 2.0f * pi, p = d.turn[1] * 2.0f * pi, q = d.turn[2] * 2.0f * pi;
			const float cy = std::cos(y), sy = std::sin(y), cp = std::cos(p), sp = std::sin(p), cq = std::cos(q), sq = std::sin(q);
			const float m[3][3] = {
				{ cy * cq + sy * sp * sq, -cy * sq + sy * sp * cq, sy * cp },
				{ cp * sq, cp * cq, -sp },
				{ -sy * cq + cy * sp * sq, sy * sq + cy * sp * cq, cy * cp } };
			// from the mesh to the camera: `turned` then `at`
			float turned[3][3], at[3];
			for (int i = 0; i < 3; i++)
			{
				for (int j = 0; j < 3; j++)
					turned[i][j] = d.scale * (r[i][0] * m[0][j] + r[i][1] * m[1][j] + r[i][2] * m[2][j]);
				at[i] = r[i][0] * d.at[0] + r[i][1] * d.at[1] + r[i][2] * d.at[2] + move[i];
			}
			imgui_app::render::MeshDraw& out = draws.emplace_back();
			out.mesh = it->second.mesh;
			float* params = out.params;
			for (int j = 0; j < 3; j++)
			{
				params[j] = m[0][j] * light[0] + m[1][j] * light[1] + m[2][j] * light[2];
				float* column = &params[16 + 4 * j];
				column[0] = focal * turned[0][j] / aspect, column[1] = -focal * turned[1][j], column[2] = depth * turned[2][j], column[3] = turned[2][j];
			}
			params[28] = focal * at[0] / aspect, params[29] = -focal * at[1], params[30] = depth * (at[2] - view.near_at), params[31] = at[2];
			// one colour from bottom to top: the accent is the colour too
			for (int i = 0; i < 8; i++)
				params[4 + i] = (float)((d.color >> (24 - i % 4 * 8)) & 0xFF) / 255.0f;
			params[7] = 0.0f, params[11] = 1.0f;
			if (view.code.empty())
				params[12] = textures[0] ? 1.0f : 0.0f;
			else
			{
				params[3] = (float)view.time;
				std::copy(d.params.begin(), d.params.end(), params + 12);
			}
		}
		float clear[4];
		for (int i = 0; i < 4; i++)
			clear[i] = (float)((view.background >> (24 - i * 8)) & 0xFF) / 255.0f;
		s.target[0]->draw_meshes(compiled.shader, draws.data(), (int)draws.size(), clear, textures.data(), (int)textures.size());
		if (!view.name.empty())
			passes[view.name] = { s.target[0].get(), width, height };
		dl->AddImage(s.target[0]->texture(), a, b, s.target[0]->uv0(), s.target[0]->uv1());
		return std::string();
	}

	float draw_generative(ImDrawList* dl, const ImVec2& a, const ImVec2& b, const model::GenerativeWidget& w, float p, float q, double time, const void* key, ImTextureID image)
	{
		using Kind = model::GenerativeWidget::Kind;
		if (b.x - a.x < 8.0f || b.y - a.y < 8.0f)
			return 0.0f;
		w.data.clear();
		if ((w.background & 0xFF) != 0)
			dl->AddRectFilled(a, b, mix(w.background, w.background, 0.0f));
		p = std::clamp(p, 0.0f, 1.0f), q = std::clamp(q, 0.0f, 1.0f);
		switch (w.kind)
		{
		case Kind::Fractal: return fractal(dl, a, b, w, p, q, time, key);
		case Kind::Noise: return clouds(dl, a, b, w, p, q, time, key);
		case Kind::Tiling: return tiling(dl, a, b, w, p, q, time);
		case Kind::Particles: return particles(dl, a, b, w, p, q, time);
		case Kind::Reaction: return reaction(dl, a, b, w, p, q, key);
		case Kind::Plant: return plant(dl, a, b, w, p, q, time);
		case Kind::Terrain: return terrain(dl, a, b, w, p, q, time, key);
		case Kind::Shader: gpu(dl, a, b, w, p, q, time, key, image); break;
		case Kind::Solid:
		{
			SolidView view{ w.solid, w.detail, w.seed, nullptr, p + 0.5f * (float)time / (2.0f * pi), q };
			view.distance = (float)w.distance;
			model::CameraState state = w.view_state;	// `w` may be a passing copy
			place_camera((SolidCamera)w.camera, state, view);
			// a path takes the place of the camera: a step per line or between ';', 3 or 6 numbers
			std::array<float, 3> eye{};
			if (!w.path.empty())
			{
				std::vector<CameraStep> steps;
				std::string text = w.path;
				std::replace(text.begin(), text.end(), ';', '\n');
				std::replace(text.begin(), text.end(), ',', ' ');
				std::istringstream lines(text);
				for (std::string line; std::getline(lines, line);)
				{
					std::istringstream numbers(line);
					CameraStep step{};
					int count = 0;
					while (count < 6 && numbers >> step[count])
						count++;
					if (count == 3 || count == 6)
						steps.push_back(step);
				}
				if (steps.size() >= 2)
				{
					camera_on_path(steps, (float)w.path_at, view, eye);
					follow_camera(key, (float)w.smooth, view, eye);
				}
			}
			view.images[0].texture = image, view.code = w.code, view.time = time;
			view.color = w.color, view.accent = w.accent, view.background = w.background;
			const std::string error = draw_solid(dl, a, b, view, key);
			if (!error.empty())
				dl->AddText(ImVec2(a.x + 6.0f, a.y + 6.0f), IM_COL32(255, 120, 100, 255), error.c_str());
			break;
		}
		}
		return 0.0f;
	}
}
