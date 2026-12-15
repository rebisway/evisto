// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "view/data_view.h"
#include "view/renderer.h"
#include "view/shapes.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace view
{
	using model::DataWidget;
	using Show = DataWidget::View;
	static constexpr float pi = 3.14159265358979f;
	static constexpr double day = 86400.0;
	static constexpr size_t max_bars = 2000;			// rows drawn as bars
	static constexpr size_t max_dots = 20000;			// beyond, one point out of several is drawn
	static constexpr size_t max_slices = 12;			// of a pie; the smallest ones are put together

	uint32_t series_color(size_t n)
	{
		static const uint32_t palette[] = { 0x5AA0FFFF, 0xFFC84AFF, 0x6FCF97FF, 0xF2785CFF, 0xA98BF0FF, 0x56C7E0FF, 0xF2A65AFF, 0xE58BC0FF };
		return palette[n % std::size(palette)];
	}

	namespace
	{
		enum class Anchor { Left, Center, Right };

		// What every part of the drawing needs: the list, the font at the size of the widget, the colours
		struct Canvas
		{
			ImDrawList* dl;
			ImFont* font;
			float px;									// size of the text in pixels
			ImU32 ink;
			bool light;

			ImU32 faded(float alpha) const { return (ink & ~IM_COL32_A_MASK) | (ImU32)((float)(ink >> IM_COL32_A_SHIFT) * alpha) << IM_COL32_A_SHIFT; }
			// Measured at a fixed size: what depends on it does not move with the zoom
			float width(const std::string& s, float size = 1.0f) const { return font->CalcTextSizeA(64.0f, FLT_MAX, 0.0f, s.c_str()).x * px * size / 64.0f; }
			// The text ends with "..." when it is wider than `room`
			void text(const std::string& s, ImVec2 p, Anchor anchor, ImU32 color, float room = FLT_MAX, float size = 1.0f) const
			{
				if (px * size < 3.0f || s.empty())			// too small to be read
					return;
				std::string cut = s;
				float w = width(cut, size);
				if (w > room)
				{
					const float dots = width("...", size);
					if (dots > room)
						return;
					while (!cut.empty() && w + dots > room)
					{
						// whole UTF-8 characters, several at a time while the text is far too long
						const size_t drop = std::max<size_t>(1, (size_t)((w + dots - room) / std::max(w, 1.0f) * (float)cut.size() * 0.8f));
						size_t end = cut.size() - std::min(drop, cut.size());
						while (end > 0 && ((unsigned char)cut[end] & 0xC0) == 0x80)
							end--;
						cut.resize(end);
						w = width(cut, size);
					}
					cut += "...";
					w += dots;
				}
				if (anchor != Anchor::Left)
					p.x -= anchor == Anchor::Center ? w * 0.5f : w;
				draw_text(dl, font, px * size, p, color, cut.c_str(), cut.c_str() + cut.size(), ImVec4(p.x, -FLT_MAX, p.x + w + px, FLT_MAX));
			}
			ImU32 series(const DataWidget& w, size_t n) const { return shade(n < w.y.size() && (w.y[n].color & 0xFF) ? w.y[n].color : series_color(n)); }
			// The palette is made for a dark slide: darker on a light one
			ImU32 shade(uint32_t c) const
			{
				const float k = light ? 0.82f : 1.0f;
				return IM_COL32((int)((c >> 24 & 0xFF) * k), (int)((c >> 16 & 0xFF) * k), (int)((c >> 8 & 0xFF) * k), c & 0xFF);
			}
		};

		// Graduations of an axis
		struct Scale
		{
			double lo = 0.0, hi = 1.0, step = 1.0;
			bool date = false;
			int decimals = 0;
			std::vector<double> ticks;
			float at(double v, float from, float to) const { return from + (float)((v - lo) / (hi - lo)) * (to - from); }
		};

		std::string one_line(std::string s)
		{
			std::replace(s.begin(), s.end(), '\n', ' ');
			return s;
		}
	}

	// About `count` graduations, at multiples of 1, 2 or 5; `round` extends the range to whole steps
	static void graduate(Scale& s, int count, bool round)
	{
		if (!(s.hi > s.lo))
		{
			const double half = s.lo == 0.0 ? 1.0 : std::fabs(s.lo) * 0.1;
			s.lo -= half, s.hi += half;
		}
		const double least = (s.hi - s.lo) / std::max(count, 1), p = std::pow(10.0, std::floor(std::log10(least))), m = least / p;
		s.step = p * (m <= 1.0 ? 1.0 : m <= 2.0 ? 2.0 : m <= 5.0 ? 5.0 : 10.0);
		s.decimals = std::clamp((int)std::ceil(-std::log10(s.step) - 1e-9), 0, 9);
		if (round)
			s.lo = std::floor(s.lo / s.step + 1e-9) * s.step, s.hi = std::ceil(s.hi / s.step - 1e-9) * s.step;
		s.ticks.clear();
		for (double i = std::ceil(s.lo / s.step - 1e-9); i * s.step <= s.hi + s.step * 1e-9 && s.ticks.size() < 200; i += 1.0)
			s.ticks.push_back(i * s.step);
	}

	// The same for dates: whole minutes, hours, days, then the first day of months and years
	static void graduate_dates(Scale& s, int count)
	{
		if (!(s.hi > s.lo))
			s.lo -= day * 0.5, s.hi += day * 0.5;
		const double least = (s.hi - s.lo) / std::max(count, 1);
		s.ticks.clear();
		static const double steps[] = { 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 10800, 21600, 43200, day, 2 * day, 7 * day, 14 * day };
		for (double step : steps)
			if (step >= least)
			{
				s.step = step;
				for (double i = std::ceil(s.lo / step); i * step <= s.hi && s.ticks.size() < 200; i += 1.0)
					s.ticks.push_back(i * step);
				return;
			}
		int months = 12;
		for (int m : { 1, 2, 3, 6 })
			if (m * 30.4 * day >= least)
			{
				months = m;
				break;
			}
		if (months == 12)
			for (int years = 1; months * 30.4 * day < least; years = years * 10)
				for (int k : { 1, 2, 5 })
					if (months * 30.4 * day < least)
						months = 12 * years * k;
		s.step = months * 30.0 * day;
		int y, m, d;
		data::civil((long long)std::floor(s.lo / day), y, m, d);
		long long n = ((long long)y * 12 + m - 1) / months * months;
		for (; s.ticks.size() < 200; n += months)
		{
			const double v = (double)data::days_from((int)(n / 12), (int)(n % 12) + 1, 1) * day;
			if (v > s.hi)
				break;
			if (v >= s.lo)
				s.ticks.push_back(v);
		}
	}

	static void draw_table(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, const ImVec2& b)
	{
		std::vector<int> columns;
		for (const DataWidget::Series& s : w.y)
			if (s.column < (int)t.columns.size())
				columns.push_back(s.column);
		if (columns.empty())
			for (int i = 0; i < (int)t.columns.size(); i++)
				columns.push_back(i);
		const float pad = c.px * 0.5f, row = c.px * 1.65f;
		// the width of the longest cells, then shrunk or spread to fill the frame
		std::vector<float> widths;
		float total = 0.0f;
		for (int i : columns)
		{
			const DataWidget::Names n = w.names(t, i);
			float widest = c.width(data::Table::label(n.name, n.unit));
			for (size_t r = 0; r < std::min<size_t>(t.size(), 60); r++)
				widest = std::max(widest, c.width(one_line(t.rows[r][i])));
			widths.push_back(std::min(widest, (b.x - a.x) * 0.5f) + pad * 2.0f);
			total += widths.back();
		}
		for (float& x : widths)
			x *= (b.x - a.x) / std::max(total, 1.0f);

		c.dl->AddRectFilled(a, ImVec2(b.x, a.y + row), c.faded(0.16f), c.px * 0.2f, ImDrawFlags_RoundCornersTop);
		const size_t room = (size_t)std::max((b.y - a.y) / row - 1.0f + 1e-3f, 0.0f);
		// the last line says that there are more rows
		const bool more = t.size() > room;
		const size_t shown = more ? (room ? room - 1 : 0) : t.size();
		for (size_t r = 1; r < shown; r += 2)
			c.dl->AddRectFilled(ImVec2(a.x, a.y + row * (float)(r + 1)), ImVec2(b.x, a.y + row * (float)(r + 2)), c.faded(0.05f));
		const float top = (row - c.px * 1.15f) * 0.5f;
		float x = a.x;
		for (size_t k = 0; k < columns.size(); k++)
		{
			const int i = columns[k];
			const bool right = t.columns[i].kind == data::Column::Kind::Number;
			const float at = right ? x + widths[k] - pad : x + pad, width = widths[k] - pad * 2.0f;
			const DataWidget::Names n = w.names(t, i);
			c.text(data::Table::label(n.name, n.unit), ImVec2(at, a.y + top), right ? Anchor::Right : Anchor::Left, c.ink, width * 1.02f);
			for (size_t r = 0; r < shown; r++)
				c.text(one_line(t.rows[r][i]), ImVec2(at, a.y + row * (float)(r + 1) + top), right ? Anchor::Right : Anchor::Left, c.faded(0.85f), width * 1.02f);
			x += widths[k];
		}
		if (more && room)
			c.text("+ " + std::to_string(t.size() - shown), ImVec2((a.x + b.x) * 0.5f, a.y + row * (float)(shown + 1) + top), Anchor::Center, c.faded(0.55f));
		if (w.grid)
			c.dl->AddLine(ImVec2(a.x, a.y + row), ImVec2(b.x, a.y + row), c.faded(0.5f), std::max(c.px * 0.05f, 1.0f));
	}

	static void draw_pie(const Canvas& c, const DataWidget& w, const data::Table& t, const ImVec2& a, const ImVec2& b)
	{
		struct Slice { std::string name; double value; };
		std::vector<Slice> slices;
		const std::vector<double>& values = t.columns[w.y[0].column].values;
		double total = 0.0;
		for (size_t r = 0; r < t.size(); r++)
			if (values[r] > 0.0)
			{
				slices.push_back({ w.x >= 0 && w.x < (int)t.columns.size() ? one_line(t.rows[r][w.x]) : std::to_string(r + 1), values[r] });
				total += values[r];
			}
		if (slices.empty())
			return;
		if (slices.size() > max_slices)
		{
			std::stable_sort(slices.begin(), slices.end(), [](const Slice& p, const Slice& q) { return p.value > q.value; });
			double rest = 0.0;
			for (size_t i = max_slices - 1; i < slices.size(); i++)
				rest += slices[i].value;
			slices.resize(max_slices - 1);
			slices.push_back({ "...", rest });
		}
		// the names on the right
		float names = 0.0f;
		if (w.legend)
		{
			for (const Slice& s : slices)
				names = std::max(names, c.width(s.name));
			names = std::min(names + c.px * 1.6f, (b.x - a.x) * 0.45f);
		}
		const float r = std::max(std::min((b.x - a.x - names) * 0.5f, (b.y - a.y) * 0.5f) - c.px * 0.2f, 1.0f);
		const ImVec2 o(a.x + (b.x - a.x - names) * 0.5f, (a.y + b.y) * 0.5f);
		float angle = -pi * 0.5f;
		const float row = std::min(c.px * 1.5f, (b.y - a.y) / (float)slices.size());
		float y = o.y - row * (float)slices.size() * 0.5f;
		for (size_t i = 0; i < slices.size(); i++)
		{
			const float turn = (float)(slices[i].value / total) * 2.0f * pi;
			const ImU32 color = c.shade(series_color(i));
			const int points = std::clamp((int)(r * turn * 0.2f) + 2, 4, 256);
			if (slices.size() == 1)
				c.dl->AddCircleFilled(o, r, color, points);
			else
			{
				c.dl->PathLineTo(o);
				c.dl->PathArcTo(o, r, angle, angle + turn, points);
				if (turn < pi * 0.99f)
					c.dl->PathFillConvex(color);
				else
					c.dl->PathFillConcave(color);			// more than half a turn
			}
			const float middle = angle + turn * 0.5f;
			const std::string percent = data::number_text(slices[i].value / total * 100.0, 0, t.format.decimal) + " %";
			if (turn * r * 0.7f > c.width(percent, 0.85f) * 1.1f)
				c.text(percent, ImVec2(o.x + std::cos(middle) * r * 0.7f, o.y + std::sin(middle) * r * 0.7f - c.px * 0.5f), Anchor::Center, IM_COL32(20, 24, 32, 255), FLT_MAX, 0.85f);
			angle += turn;
			if (!w.legend)
				continue;
			const float x = b.x - names + c.px * 0.5f;
			c.dl->AddRectFilled(ImVec2(x, y + row * 0.5f - c.px * 0.3f), ImVec2(x + c.px * 0.6f, y + row * 0.5f + c.px * 0.3f), color, c.px * 0.1f);
			c.text(slices[i].name, ImVec2(x + c.px * 0.9f, y + (row - c.px * 1.15f) * 0.5f), Anchor::Left, c.ink, b.x - x - c.px * 0.9f);
			y += row;
		}
	}

	// A curve with any number of points: in each column of pixels, only the first, lowest, highest and last ones count. An
	// empty cell interrupts it.
	static void draw_curve(const Canvas& c, const std::vector<ImVec2>& points, ImU32 color, float width, bool filled, float base)
	{
		std::vector<ImVec2> part;
		ImVec2 low, high, last;
		bool open = false;
		auto flush = [&] {
			if (!open)
				return;
			for (const ImVec2& p : { low, high, last })
				if (part.empty() || part.back().x != p.x || part.back().y != p.y)
					part.push_back(p);
			open = false;
		};
		auto finish = [&] {
			flush();
			if (filled)
				for (size_t i = 1; i < part.size(); i++)
				{
					const ImVec2 &p = part[i - 1], &q = part[i];
					if (q.x > p.x)
						c.dl->AddQuadFilled(ImVec2(p.x, base), p, q, ImVec2(q.x, base), (color & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 70));
				}
			for (size_t i = 0; i + 1 < part.size(); i += 3999)
				stroke_path(c.dl, std::vector<ImVec2>(part.begin() + (std::ptrdiff_t)i, part.begin() + (std::ptrdiff_t)std::min(i + 4000, part.size())), false, color, width,
					model::ShapeWidget::Dash::Solid);
			if (part.size() == 1)
				c.dl->AddCircleFilled(part[0], width, color);
			part.clear();
		};
		for (const ImVec2& p : points)
		{
			if (std::isnan(p.x) || std::isnan(p.y))
			{
				finish();
				continue;
			}
			if (open && std::floor(p.x) == std::floor(last.x))
			{
				if (p.y > low.y)
					low = p;
				if (p.y < high.y)
					high = p;
				last = p;
				continue;
			}
			flush();
			part.push_back(p);
			low = high = last = p;
			open = true;
		}
		finish();
	}

	// Line, area, bars or points, with their axes
	static void draw_chart(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, ImVec2 b)
	{
		struct Curve { const std::vector<double>* values; ImU32 color; std::string name; };
		std::vector<Curve> curves;
		for (size_t i = 0; i < w.y.size(); i++)
			if (t.is_number(w.y[i].column))
				curves.push_back({ &t.columns[w.y[i].column].values, c.series(w, i), w.names(t, w.y[i].column).name });
		if (curves.empty() || t.size() == 0)
			return;
		const bool bars = w.view == Show::Bars, has_x = w.x >= 0 && w.x < (int)t.columns.size();
		// text has no scale: a place for each row, with its name
		const bool categories = bars || (has_x && t.columns[w.x].kind == data::Column::Kind::Text);
		const size_t n = bars ? std::min(t.size(), max_bars) : t.size();
		const bool stacked = bars && w.stacked && curves.size() > 1;
		auto x_of = [&](size_t r) { return categories ? (double)r + 0.5 : has_x ? t.columns[w.x].values[r] : (double)r + 1.0; };

		// ---- Ranges ----
		Scale sx, sy;
		sx.lo = DBL_MAX, sx.hi = -DBL_MAX, sy.lo = DBL_MAX, sy.hi = -DBL_MAX;
		for (size_t r = 0; r < n; r++)
		{
			double up = 0.0, down = 0.0;
			bool any = false;
			for (const Curve& k : curves)
			{
				const double v = (*k.values)[r];
				if (std::isnan(v))
					continue;
				any = true;
				(v > 0.0 ? up : down) += v;
				if (!stacked)
					sy.lo = std::min(sy.lo, v), sy.hi = std::max(sy.hi, v);
			}
			if (stacked)
				sy.lo = std::min(sy.lo, down), sy.hi = std::max(sy.hi, up);
			const double x = x_of(r);
			if (any && !std::isnan(x))
				sx.lo = std::min(sx.lo, x), sx.hi = std::max(sx.hi, x);
		}
		if (sy.lo > sy.hi || sx.lo > sx.hi)
			return;
		// bars and areas start from zero; a curve does too when it comes close to it
		if (bars || w.view == Show::Area || (sy.lo > 0.0 && sy.lo < sy.hi * 0.35))
			sy.lo = std::min(sy.lo, 0.0), sy.hi = std::max(sy.hi, 0.0);
		const bool own = w.own_range && w.y_max > w.y_min;
		if (own)
			sy.lo = w.y_min, sy.hi = w.y_max;

		// ---- Places ----
		// title of the ordinates over the axis: the unit shared by the curves, with the name of a curve alone
		std::string y_title = w.y_title;
		if (y_title.empty())
		{
			std::string unit = w.names(t, w.y[0].column).unit;
			for (const DataWidget::Series& s : w.y)
				if (w.names(t, s.column).unit != unit)
					unit.clear();
			y_title = curves.size() == 1 ? data::Table::label(curves[0].name, unit) : unit;
		}
		std::string x_title = w.x_title;
		if (x_title.empty() && has_x)
			x_title = data::Table::label(w.names(t, w.x).name, w.names(t, w.x).unit);
		const float line = c.px * 1.3f, small = 0.85f;
		if (w.legend && curves.size() > 1)
		{
			// on as many lines as needed, a third of the height at most
			float x = a.x, y = a.y;
			for (const Curve& k : curves)
			{
				const float width = std::min(c.width(k.name) + c.px * 2.2f, b.x - a.x);
				if (x > a.x && x + width > b.x)
					x = a.x, y += line;
				if (y - a.y > (b.y - a.y) * 0.33f)
					break;
				c.dl->AddRectFilled(ImVec2(x, y + c.px * 0.28f), ImVec2(x + c.px * 0.6f, y + c.px * 0.88f), k.color, c.px * 0.1f);
				c.text(k.name, ImVec2(x + c.px * 0.85f, y), Anchor::Left, c.ink, width - c.px * 0.85f);
				x += width;
			}
			a.y = y + line * 1.1f;
		}
		if (!y_title.empty())
		{
			c.text(y_title, a, Anchor::Left, c.faded(0.7f), b.x - a.x, small);
			a.y += line;
		}
		else
			a.y += c.px * 0.5f;
		b.y -= line + (x_title.empty() ? 0.0f : line);
		if (b.y - a.y < c.px)
			return;
		graduate(sy, std::clamp((int)((b.y - a.y) / (c.px * 2.4f)), 2, 12), !own);
		float labels = 0.0f;
		for (double v : sy.ticks)
			labels = std::max(labels, c.width(data::number_text(v, sy.decimals, t.format.decimal), small));
		a.x += labels + c.px * 0.5f;
		b.x -= c.px * 0.6f;
		if (b.x - a.x < c.px)
			return;
		if (!x_title.empty())
			c.text(x_title, ImVec2((a.x + b.x) * 0.5f, b.y + line * 1.1f), Anchor::Center, c.faded(0.7f), b.x - a.x, small);

		// ---- Axes ----
		const float thin = std::max(c.px * 0.04f, 1.0f);
		for (double v : sy.ticks)
		{
			const float y = sy.at(v, b.y, a.y);
			if (w.grid)
				c.dl->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), c.faded(0.14f), thin);
			c.text(data::number_text(v, sy.decimals, t.format.decimal), ImVec2(a.x - c.px * 0.4f, y - c.px * small * 0.6f), Anchor::Right, c.faded(0.75f), FLT_MAX, small);
		}
		const float zero = std::clamp(sy.at(0.0, b.y, a.y), a.y, b.y);
		c.dl->AddLine(ImVec2(a.x, zero), ImVec2(b.x, zero), c.faded(0.5f), thin);
		if (categories)
		{
			sx.lo = 0.0, sx.hi = (double)n;
			// one name out of several when they would overlap
			auto name = [&](size_t r) { return has_x ? one_line(t.rows[r][w.x]) : std::to_string(r + 1); };
			float widest = 0.0f;
			for (size_t r = 0; r < std::min<size_t>(n, 200); r++)
				widest = std::max(widest, c.width(name(r), small));
			const float place = (b.x - a.x) / (float)n, wanted = std::min(widest + c.px * 0.5f, c.px * 7.0f);
			const size_t every = std::max<size_t>(1, (size_t)std::ceil(wanted / place));
			for (size_t r = 0; r < n; r += every)
				c.text(name(r), ImVec2(sx.at((double)r + 0.5, a.x, b.x), b.y + c.px * 0.2f), Anchor::Center, c.faded(0.75f), std::max(place * (float)every - c.px * 0.3f, c.px), small);
		}
		else
		{
			sx.date = has_x && t.columns[w.x].kind == data::Column::Kind::Date;
			const int count = std::clamp((int)((b.x - a.x) / (c.px * 4.5f)), 1, 14);
			if (sx.date)
				graduate_dates(sx, count);
			else
				graduate(sx, count, w.view == Show::Scatter);
			for (double v : sx.ticks)
			{
				const float x = sx.at(v, a.x, b.x);
				if (w.grid)
					c.dl->AddLine(ImVec2(x, a.y), ImVec2(x, b.y), c.faded(0.09f), thin);
				c.text(sx.date ? data::date_text(v, sx.step, t.format.day_first == 1) : data::number_text(v, sx.decimals, t.format.decimal), ImVec2(x, b.y + c.px * 0.2f),
					Anchor::Center, c.faded(0.75f), FLT_MAX, small);
			}
		}

		// ---- Data ----
		c.dl->PushClipRect(ImVec2(a.x - c.px * 0.3f, own ? a.y : a.y - c.px * 2.0f), ImVec2(b.x + c.px * 0.3f, own ? b.y : b.y + c.px * 0.3f), true);
		if (bars)
		{
			const float place = (b.x - a.x) / (float)n, group = place * 0.8f, one = stacked ? group : group / (float)curves.size();
			for (size_t r = 0; r < n; r++)
			{
				double up = 0.0, down = 0.0;
				for (size_t k = 0; k < curves.size(); k++)
				{
					const double v = (*curves[k].values)[r];
					if (std::isnan(v))
						continue;
					double from = 0.0, to = v;
					if (stacked)
						from = v > 0.0 ? up : down, to = from + v, (v > 0.0 ? up : down) = to;
					const float x = a.x + place * (float)r + place * 0.1f + (stacked ? 0.0f : one * (float)k);
					const float y0 = sy.at(from, b.y, a.y), y1 = sy.at(to, b.y, a.y), gap = stacked || curves.size() == 1 ? 0.0f : one * 0.04f;
					c.dl->AddRectFilled(ImVec2(x + gap, std::min(y0, y1)), ImVec2(std::max(x + one - gap, x + gap + 1.0f), std::max(y0, y1)), curves[k].color);
					if (!w.values)
						continue;
					const std::string s = one_line(t.rows[r][w.y[k].column]);
					if (c.width(s, 0.75f) > (stacked ? group : one) * 1.15f)
						continue;
					const float ty = stacked ? (y0 + y1) * 0.5f - c.px * 0.45f : v >= 0.0 ? y1 - c.px * 0.95f : y1 + c.px * 0.05f;
					if (!stacked || std::fabs(y1 - y0) > c.px)
						c.text(s, ImVec2(x + one * 0.5f, ty), Anchor::Center, stacked ? IM_COL32(20, 24, 32, 255) : c.ink, FLT_MAX, 0.75f);
				}
			}
		}
		else
		{
			const bool dots = w.view == Show::Scatter;
			const size_t every = std::max<size_t>(1, n / max_dots);
			std::vector<ImVec2> points;
			for (const Curve& k : curves)
			{
				points.clear();
				for (size_t r = 0; r < n; r++)
				{
					const double x = x_of(r), v = (*k.values)[r];
					points.push_back(std::isnan(x) || std::isnan(v) ? ImVec2(NAN, NAN) : ImVec2(sx.at(x, a.x, b.x), sy.at(v, b.y, a.y)));
				}
				if (!dots)
					draw_curve(c, points, k.color, std::max(c.px * 0.12f, 1.0f), w.view == Show::Area, zero);
				if (dots || (w.markers && n <= max_dots))
					for (size_t r = 0; r < n; r += every)
						if (!std::isnan(points[r].x))
							c.dl->AddCircleFilled(points[r], std::max(c.px * (dots ? 0.2f : 0.24f), 1.0f), dots ? (k.color & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 200) : k.color);
			}
		}
		c.dl->PopClipRect();
	}

	void draw_data(ImDrawList* dl, ImFont* font, const DataWidget& w, const data::Table& t, const ImVec2& a0, const ImVec2& b0, float scale, ImU32 ink,
		bool light)
	{
		if (b0.x - a0.x < 4.0f || b0.y - a0.y < 4.0f)
			return;
		const Canvas c{ dl, font, w.size * scale, ink, light };
		ImVec2 a = a0, b = b0;
		dl->PushClipRect(a0, b0, true);
		if (w.background & 0xFF)
		{
			dl->AddRectFilled(a, b, IM_COL32(w.background >> 24 & 0xFF, w.background >> 16 & 0xFF, w.background >> 8 & 0xFF, w.background & 0xFF), c.px * 0.4f);
			const float pad = c.px * 0.6f;
			a.x += pad, a.y += pad, b.x -= pad, b.y -= pad;
		}
		if (!w.title.empty())
		{
			c.text(w.title, ImVec2((a.x + b.x) * 0.5f, a.y), Anchor::Center, ink, b.x - a.x, 1.25f);
			a.y += c.px * 2.0f;
		}
		if (w.view == Show::Table)
			draw_table(c, w, t, a, b);
		else if (!w.y.empty() && t.is_number(w.y[0].column) && w.view == Show::Pie)
			draw_pie(c, w, t, a, b);
		else if (w.view != Show::Pie)
			draw_chart(c, w, t, a, b);
		dl->PopClipRect();
	}
}
