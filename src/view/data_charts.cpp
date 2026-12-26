// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Charts of the data widgets beyond the usual ones of data_view.cpp: horizontal bars, bars with a curve, histogram, boxes, radar,
// heat map, bubbles, waterfall, funnel, treemap

#include "view/data_canvas.h"
#include "model/widgets/data.h"
#include <map>
#include <numeric>

namespace view
{
	using model::DataWidget;
	using Show = DataWidget::View;
	static constexpr float pi = 3.14159265358979f;
	static constexpr float small = 0.85f;				// size of the graduations, relative to the text
	static constexpr size_t max_rows = 500;				// with a place of their own
	static constexpr ImU32 dark_ink = IM_COL32(20, 24, 32, 255);	// text over a colour of the palette
	static constexpr uint32_t up_color = 0x6FCF97FF, down_color = 0xF2785CFF;

	namespace
	{
		// The numbers of a column with the name of their rows; the empty cells are left out
		struct Item
		{
			std::string name, cell;						// `cell`: the number as written
			double value;
		};

		struct Curve
		{
			const std::vector<double>* values;
			ImU32 color;
			std::string name, unit;
			int column;
		};
	}

	static std::string row_name(const DataWidget& w, const data::Table& t, size_t row)
	{
		return w.x >= 0 && w.x < (int)t.columns.size() ? one_line(t.rows[row][w.x]) : std::to_string(row + 1);
	}

	static std::vector<Item> items_of(const DataWidget& w, const data::Table& t, size_t most)
	{
		std::vector<Item> out;
		const std::vector<double>& v = t.columns[w.y[0].column].values;
		for (size_t r = 0; r < t.size() && out.size() < most; r++)
			if (!std::isnan(v[r]))
				out.push_back({ row_name(w, t, r), one_line(t.rows[r][w.y[0].column]), v[r] });
		return out;
	}

	static std::vector<Curve> curves_of(const Canvas& c, const DataWidget& w, const data::Table& t)
	{
		std::vector<Curve> out;
		for (size_t i = 0; i < w.y.size(); i++)
			if (t.is_number(w.y[i].column))
			{
				const DataWidget::Names n = w.names(t, w.y[i].column);
				out.push_back({ &t.columns[w.y[i].column].values, c.series(w, i), n.name, n.unit, w.y[i].column });
			}
		return out;
	}

	static ImU32 with_alpha(ImU32 color, float alpha)
	{
		return (color & ~IM_COL32_A_MASK) | (ImU32)(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f) << IM_COL32_A_SHIFT;
	}

	// A number made here (a total, a share), with about three significant digits
	static std::string short_number(double v, char decimal)
	{
		const double size = std::fabs(v);
		return data::number_text(v, size >= 100.0 || size == std::floor(size) ? 0 : size >= 10.0 ? 1 : size >= 1.0 ? 2 : 3, decimal);
	}

	// ---- Axes ----

	static float labels_width(const Canvas& c, const Scale& s, char decimal)
	{
		float width = 0.0f;
		for (double v : s.ticks)
			width = std::max(width, c.width(data::number_text(v, s.decimals, decimal), small));
		return width;
	}

	// Graduations of the ordinates on the left of the plot (a, b), or on its right
	static void value_axis(const Canvas& c, const Scale& s, const ImVec2& a, const ImVec2& b, bool grid, char decimal, bool right = false)
	{
		const float thin = std::max(c.px * 0.04f, 1.0f);
		for (double v : s.ticks)
		{
			const float y = s.at(v, b.y, a.y);
			if (grid)
				c.dl->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), c.faded(0.14f), thin);
			c.text(data::number_text(v, s.decimals, decimal), ImVec2(right ? b.x + c.px * 0.4f : a.x - c.px * 0.4f, y - c.px * small * 0.6f), right ? Anchor::Left : Anchor::Right,
				c.faded(0.75f), FLT_MAX, small);
		}
	}

	// Graduations of the abscissas under the plot
	static void number_axis(const Canvas& c, const Scale& s, const ImVec2& a, const ImVec2& b, bool grid, char decimal)
	{
		for (double v : s.ticks)
		{
			const float x = s.at(v, a.x, b.x);
			if (grid)
				c.dl->AddLine(ImVec2(x, a.y), ImVec2(x, b.y), c.faded(0.14f), std::max(c.px * 0.04f, 1.0f));
			c.text(data::number_text(v, s.decimals, decimal), ImVec2(x, b.y + c.px * 0.2f), Anchor::Center, c.faded(0.75f), FLT_MAX, small);
		}
	}

	// `n` names under the plot, one out of several when they would overlap
	static void name_axis(const Canvas& c, size_t n, const std::function<std::string(size_t)>& name, const ImVec2& a, const ImVec2& b)
	{
		float widest = 0.0f;
		for (size_t i = 0; i < std::min<size_t>(n, 200); i++)
			widest = std::max(widest, c.width(name(i), small));
		const float place = (b.x - a.x) / (float)n, wanted = std::min(widest + c.px * 0.5f, c.px * 7.0f);
		const size_t every = std::max<size_t>(1, (size_t)std::ceil(wanted / place));
		for (size_t i = 0; i < n; i += every)
			c.text(name(i), ImVec2(a.x + place * ((float)i + 0.5f), b.y + c.px * 0.2f), Anchor::Center, c.faded(0.75f), std::max(place * (float)every - c.px * 0.3f, c.px), small);
	}

	static void base_line(const Canvas& c, const ImVec2& p, const ImVec2& q)
	{
		c.dl->AddLine(p, q, c.faded(0.5f), std::max(c.px * 0.04f, 1.0f));
	}

	static std::string column_title(const DataWidget& w, const data::Table& t, int column)
	{
		return column >= 0 && column < (int)t.columns.size() ? data::Table::label(w.names(t, column).name, w.names(t, column).unit) : std::string();
	}

	// The titles of the axes, their own or the ones given, then the room under them; false when nothing is left for the plot
	static bool titles(const Canvas& c, const DataWidget& w, std::string x_title, std::string y_title, ImVec2& a, ImVec2& b)
	{
		if (!w.x_title.empty())
			x_title = w.x_title;
		if (!w.y_title.empty())
			y_title = w.y_title;
		const float line = c.px * 1.3f;
		if (!y_title.empty())
			c.text(y_title, a, Anchor::Left, c.faded(0.7f), b.x - a.x, small);
		a.y += y_title.empty() ? c.px * 0.5f : line;
		b.y -= line;
		if (!x_title.empty())
		{
			c.text(x_title, ImVec2((a.x + b.x) * 0.5f, b.y), Anchor::Center, c.faded(0.7f), b.x - a.x, small);
			b.y -= line * 0.95f;
		}
		b.x -= c.px * 0.6f;
		return b.y - a.y > c.px && b.x - a.x > c.px;
	}

	// Graduates the ordinates and makes room for their labels
	static void fit_values(const Canvas& c, const DataWidget& w, Scale& s, ImVec2& a, const ImVec2& b, char decimal)
	{
		const bool own = w.own_range && w.y_max > w.y_min;
		if (own)
			s.lo = w.y_min, s.hi = w.y_max;
		graduate(s, std::clamp((int)((b.y - a.y) / (c.px * 2.4f)), 2, 12), !own);
		a.x += labels_width(c, s, decimal) + c.px * 0.5f;
	}

	static std::string shared_unit(const std::vector<Curve>& curves)
	{
		for (const Curve& k : curves)
			if (k.unit != curves[0].unit)
				return "";
		return curves[0].unit;
	}

	static void legend_of(const Canvas& c, const DataWidget& w, const std::vector<Curve>& curves, ImVec2& a, const ImVec2& b)
	{
		if (!w.legend || curves.size() < 2)
			return;
		std::vector<Entry> entries;
		for (const Curve& k : curves)
			entries.push_back({ k.name, k.color });
		a.y = draw_legend(c, entries, a, b);
	}

	// ---- Views ----

	static void draw_horizontal_bars(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, ImVec2 b)
	{
		const std::vector<Curve> curves = curves_of(c, w, t);
		const size_t n = std::min(t.size(), max_rows);
		const bool stacked = w.stacked && curves.size() > 1;
		Scale s;
		s.lo = 0.0, s.hi = 0.0;
		float names = 0.0f;
		for (size_t r = 0; r < n; r++)
		{
			double up = 0.0, down = 0.0;
			for (const Curve& k : curves)
				if (const double v = (*k.values)[r]; !std::isnan(v))
				{
					(v > 0.0 ? up : down) += v;
					if (!stacked)
						s.lo = std::min(s.lo, v), s.hi = std::max(s.hi, v);
				}
			if (stacked)
				s.lo = std::min(s.lo, down), s.hi = std::max(s.hi, up);
			names = std::max(names, c.width(row_name(w, t, r), small));
		}
		if (n == 0)
			return;
		legend_of(c, w, curves, a, b);
		const std::string unit = shared_unit(curves);
		// the values are the abscissas here: their title goes under the plot, the one of the names over it
		DataWidget turned_titles;
		turned_titles.x_title = w.y_title, turned_titles.y_title = w.x_title;
		if (!titles(c, turned_titles, curves.size() == 1 ? data::Table::label(curves[0].name, unit) : unit, "", a, b))
			return;
		const bool own = w.own_range && w.y_max > w.y_min;
		if (own)
			s.lo = w.y_min, s.hi = w.y_max;
		names = std::min(names, (b.x - a.x) * 0.35f);
		a.x += names + c.px * 0.6f;
		graduate(s, std::clamp((int)((b.x - a.x) / (c.px * 4.5f)), 2, 12), !own);
		b.x -= labels_width(c, s, t.format.decimal) * 0.4f;			// the last one is centered on the edge
		number_axis(c, s, a, b, w.grid, t.format.decimal);

		const float place = (b.y - a.y) / (float)n, group = place * 0.78f, one = stacked ? group : group / (float)curves.size();
		const size_t every = std::max<size_t>(1, (size_t)std::ceil(c.px * small * 1.15f / place));
		for (size_t r = 0; r < n; r += every)
			c.text(row_name(w, t, r), ImVec2(a.x - c.px * 0.4f, a.y + place * ((float)r + 0.5f) - c.px * small * 0.58f), Anchor::Right, c.faded(0.85f), names * 1.02f, small);
		c.dl->PushClipRect(ImVec2(a.x - 1.0f, a.y), ImVec2(b.x + c.px * 3.0f, b.y), true);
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
				const float y = a.y + place * ((float)r + 0.11f) + (stacked ? 0.0f : one * (float)k), gap = stacked || curves.size() == 1 ? 0.0f : one * 0.04f;
				const float x0 = s.at(from, a.x, b.x), x1 = s.at(to, a.x, b.x);
				c.dl->AddRectFilled(ImVec2(std::min(x0, x1), y + gap), ImVec2(std::max(x0, x1), std::max(y + one - gap, y + gap + 1.0f)), curves[k].color);
				if (!w.values || one < c.px * 0.8f)
					continue;
				const std::string text = one_line(t.rows[r][curves[k].column]);
				const float width = c.width(text, 0.75f), middle = y + one * 0.5f - c.px * 0.45f;
				// at the end of the bar, inside it when there is no room beyond
				if (stacked)
				{
					if (width < std::fabs(x1 - x0))
						c.text(text, ImVec2((x0 + x1) * 0.5f, middle), Anchor::Center, dark_ink, FLT_MAX, 0.75f);
				}
				else if (v < 0.0 ? x1 - width - c.px * 0.4f > a.x : x1 + width + c.px * 0.3f < b.x + c.px * 0.6f)
					c.text(text, ImVec2(x1 + (v < 0.0 ? -c.px : c.px) * 0.25f, middle), v < 0.0 ? Anchor::Right : Anchor::Left, c.ink, FLT_MAX, 0.75f);
				else if (width + c.px * 0.4f < std::fabs(x1 - x0))
					c.text(text, ImVec2(x1 - (v < 0.0 ? -c.px : c.px) * 0.25f, middle), v < 0.0 ? Anchor::Left : Anchor::Right, dark_ink, FLT_MAX, 0.75f);
			}
		}
		c.dl->PopClipRect();
		const float zero = std::clamp(s.at(0.0, a.x, b.x), a.x, b.x);
		base_line(c, ImVec2(zero, a.y), ImVec2(zero, b.y));
	}

	// Bars, and the last column as a curve; it has its own graduations on the right when its unit is another one
	static void draw_combo(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, ImVec2 b)
	{
		const std::vector<Curve> curves = curves_of(c, w, t);
		const size_t n = std::min(t.size(), max_rows), bars = curves.size() > 1 ? curves.size() - 1 : 1;
		const bool line = curves.size() > 1, apart = line && curves.back().unit != curves[0].unit;
		Scale left, right;
		left.lo = left.hi = 0.0, right.lo = DBL_MAX, right.hi = -DBL_MAX;
		for (size_t k = 0; k < curves.size(); k++)
			for (size_t r = 0; r < n; r++)
				if (const double v = (*curves[k].values)[r]; !std::isnan(v))
				{
					Scale& s = apart && k == bars ? right : left;
					s.lo = std::min(s.lo, v), s.hi = std::max(s.hi, v);
				}
		if (n == 0)
			return;
		legend_of(c, w, curves, a, b);
		const std::vector<Curve> first(curves.begin(), curves.begin() + (std::ptrdiff_t)bars);
		if (apart)
			c.text(data::Table::label(curves.back().name, curves.back().unit), ImVec2(b.x, a.y), Anchor::Right, c.faded(0.7f), (b.x - a.x) * 0.48f, small);
		const std::string unit = shared_unit(first), left_title = bars == 1 ? data::Table::label(first[0].name, unit) : unit;
		if (!titles(c, w, w.x >= 0 ? column_title(w, t, w.x) : "", left_title, a, b))
			return;
		if (apart && left_title.empty() && w.y_title.empty())
			a.y += c.px * 0.8f;									// under the title on the right
		fit_values(c, w, left, a, b, t.format.decimal);
		if (apart)
		{
			if (right.lo > right.hi)
				right.lo = 0.0, right.hi = 1.0;
			if (right.lo > 0.0 && right.lo < right.hi * 0.35)
				right.lo = 0.0;
			graduate(right, std::clamp((int)((b.y - a.y) / (c.px * 2.4f)), 2, 12), true);
			b.x -= labels_width(c, right, t.format.decimal);
			value_axis(c, right, a, b, false, t.format.decimal, true);
		}
		value_axis(c, left, a, b, w.grid, t.format.decimal);
		name_axis(c, n, [&](size_t r) { return row_name(w, t, r); }, a, b);
		const float zero = std::clamp(left.at(0.0, b.y, a.y), a.y, b.y), place = (b.x - a.x) / (float)n, one = place * 0.7f / (float)bars;
		base_line(c, ImVec2(a.x, zero), ImVec2(b.x, zero));
		c.dl->PushClipRect(ImVec2(a.x, a.y - c.px), ImVec2(b.x, b.y), true);
		for (size_t r = 0; r < n; r++)
			for (size_t k = 0; k < bars; k++)
				if (const double v = (*curves[k].values)[r]; !std::isnan(v))
				{
					const float x = a.x + place * ((float)r + 0.15f) + one * (float)k, y = left.at(v, b.y, a.y);
					c.dl->AddRectFilled(ImVec2(x, std::min(y, zero)), ImVec2(std::max(x + one * 0.95f, x + 1.0f), std::max(y, zero)), curves[k].color);
					const std::string text = one_line(t.rows[r][curves[k].column]);
					if (w.values && c.width(text, 0.75f) < one * 1.15f)
						c.text(text, ImVec2(x + one * 0.5f, v >= 0.0 ? y - c.px * 0.95f : y + c.px * 0.05f), Anchor::Center, c.ink, FLT_MAX, 0.75f);
				}
		if (line)
		{
			ImVec2 last(NAN, NAN);
			const Scale& s = apart ? right : left;
			const float width = std::max(c.px * 0.14f, 1.0f);
			for (size_t r = 0; r < n; r++)
			{
				const double v = (*curves.back().values)[r];
				const ImVec2 p(a.x + place * ((float)r + 0.5f), std::isnan(v) ? NAN : s.at(v, b.y, a.y));
				if (!std::isnan(p.y) && !std::isnan(last.y))
					c.dl->AddLine(last, p, curves.back().color, width);
				if (!std::isnan(p.y) && place > c.px * 0.6f)
					c.dl->AddCircleFilled(p, width * 1.8f, curves.back().color);
				last = p;
			}
		}
		c.dl->PopClipRect();
	}

	// How many rows fall in each interval of the values
	static void draw_histogram(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, ImVec2 b)
	{
		std::vector<double> v;
		for (double x : t.columns[w.y[0].column].values)
			if (!std::isnan(x))
				v.push_back(x);
		if (v.empty())
			return;
		const auto [lo, hi] = std::minmax_element(v.begin(), v.end());
		Scale sx, sy;
		sx.lo = *lo, sx.hi = *hi;
		graduate(sx, std::clamp((int)std::ceil(std::sqrt((double)v.size())), 4, 40), true);
		const size_t count = std::clamp<size_t>((size_t)std::lround((sx.hi - sx.lo) / sx.step), 1, 200);
		std::vector<int> bins(count, 0);
		for (double x : v)
			bins[std::min((size_t)std::max((x - sx.lo) / sx.step + 1e-9, 0.0), count - 1)]++;
		sy.lo = 0.0, sy.hi = *std::max_element(bins.begin(), bins.end());
		if (!titles(c, w, column_title(w, t, w.y[0].column), "", a, b))
			return;
		fit_values(c, w, sy, a, b, t.format.decimal);
		value_axis(c, sy, a, b, w.grid, t.format.decimal);
		// the limits of the intervals, one out of several when they are many
		Scale shown = sx;
		const size_t every = std::max<size_t>(1, (size_t)std::ceil((labels_width(c, sx, t.format.decimal) + c.px * 0.6f) / ((b.x - a.x) / (float)count)));
		shown.ticks.clear();
		for (size_t i = 0; i < sx.ticks.size(); i += every)
			shown.ticks.push_back(sx.ticks[i]);
		number_axis(c, shown, a, b, false, t.format.decimal);
		const float place = (b.x - a.x) / (float)count, gap = std::min(place * 0.04f, c.px * 0.1f);
		const ImU32 color = c.series(w, 0);
		c.dl->PushClipRect(ImVec2(a.x, a.y - c.px), b, true);
		for (size_t i = 0; i < count; i++)
			if (bins[i])
			{
				const float x = a.x + place * (float)i, y = sy.at(bins[i], b.y, a.y);
				c.dl->AddRectFilled(ImVec2(x + gap, y), ImVec2(x + place - gap, b.y), color);
				if (w.values && c.width(std::to_string(bins[i]), 0.75f) < place)
					c.text(std::to_string(bins[i]), ImVec2(x + place * 0.5f, y - c.px * 0.95f), Anchor::Center, c.ink, FLT_MAX, 0.75f);
			}
		c.dl->PopClipRect();
		base_line(c, ImVec2(a.x, b.y), b);
	}

	// Median, quartiles, whiskers of one and a half times the box, and the values beyond. One box for each name of the column of the
	// names when they repeat, else one for each column.
	static void draw_boxes(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, ImVec2 b)
	{
		struct Box { std::string name; ImU32 color; std::vector<double> v; };
		std::vector<Box> boxes;
		const std::vector<Curve> curves = curves_of(c, w, t);
		if (w.x >= 0 && w.x < (int)t.columns.size() && t.columns[w.x].kind == data::Column::Kind::Text && curves.size() == 1)
		{
			std::map<std::string, size_t> places;
			for (size_t r = 0; r < t.size() && boxes.size() <= 40; r++)
			{
				const auto [it, added] = places.try_emplace(row_name(w, t, r), boxes.size());
				if (added)
					boxes.push_back({ it->first, c.shade(series_color(boxes.size())), {} });
				if (!std::isnan((*curves[0].values)[r]))
					boxes[it->second].v.push_back((*curves[0].values)[r]);
			}
			if (boxes.size() > 40 || boxes.size() * 2 > t.size())
				boxes.clear();									// no group: the column as a whole
		}
		if (boxes.empty())
			for (const Curve& k : curves)
			{
				boxes.push_back({ k.name, k.color, {} });
				for (double x : *k.values)
					if (!std::isnan(x))
						boxes.back().v.push_back(x);
			}
		Scale s;
		s.lo = DBL_MAX, s.hi = -DBL_MAX;
		for (Box& k : boxes)
		{
			std::sort(k.v.begin(), k.v.end());
			if (!k.v.empty())
				s.lo = std::min(s.lo, k.v.front()), s.hi = std::max(s.hi, k.v.back());
		}
		if (s.lo > s.hi)
			return;
		const std::string unit = shared_unit(curves);
		if (!titles(c, w, "", curves.size() == 1 ? data::Table::label(curves[0].name, unit) : unit, a, b))
			return;
		fit_values(c, w, s, a, b, t.format.decimal);
		value_axis(c, s, a, b, w.grid, t.format.decimal);
		name_axis(c, boxes.size(), [&](size_t i) { return boxes[i].name; }, a, b);
		base_line(c, ImVec2(a.x, b.y), b);
		const float place = (b.x - a.x) / (float)boxes.size(), half = std::min(place * 0.3f, c.px * 2.5f), thick = std::max(c.px * 0.09f, 1.0f);
		c.dl->PushClipRect(ImVec2(a.x, a.y - c.px * 0.3f), ImVec2(b.x, b.y + c.px * 0.3f), true);
		for (size_t i = 0; i < boxes.size(); i++)
		{
			const std::vector<double>& v = boxes[i].v;
			if (v.empty())
				continue;
			auto quantile = [&](double q) {
				const double at = q * (double)(v.size() - 1);
				const size_t k = (size_t)at;
				return k + 1 < v.size() ? v[k] + (v[k + 1] - v[k]) * (at - (double)k) : v[k];
			};
			const double q1 = quantile(0.25), median = quantile(0.5), q3 = quantile(0.75), reach = (q3 - q1) * 1.5;
			const double low = *std::lower_bound(v.begin(), v.end(), q1 - reach), high = *(std::upper_bound(v.begin(), v.end(), q3 + reach) - 1);
			const float x = a.x + place * ((float)i + 0.5f);
			auto y = [&](double value) { return s.at(value, b.y, a.y); };
			const ImU32 color = boxes[i].color;
			c.dl->AddLine(ImVec2(x, y(low)), ImVec2(x, y(q1)), color, thick);
			c.dl->AddLine(ImVec2(x, y(q3)), ImVec2(x, y(high)), color, thick);
			for (double end : { low, high })
				c.dl->AddLine(ImVec2(x - half * 0.5f, y(end)), ImVec2(x + half * 0.5f, y(end)), color, thick);
			c.dl->AddRectFilled(ImVec2(x - half, y(q3)), ImVec2(x + half, y(q1)), with_alpha(color, 0.35f));
			c.dl->AddRect(ImVec2(x - half, y(q3)), ImVec2(x + half, y(q1)), color, 0.0f, 0, thick);
			c.dl->AddLine(ImVec2(x - half, y(median)), ImVec2(x + half, y(median)), c.ink, thick * 1.5f);
			for (double value : v)
				if (value < low || value > high)
					c.dl->AddCircleFilled(ImVec2(x, y(value)), std::max(c.px * 0.14f, 1.0f), color);
			if (w.values)
				c.text(short_number(median, t.format.decimal), ImVec2(x + half + c.px * 0.25f, y(median) - c.px * 0.45f), Anchor::Left, c.ink, place * 0.5f - half, 0.75f);
		}
		c.dl->PopClipRect();
	}

	// One branch for each row, one outline for each column
	static void draw_radar(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, const ImVec2& b)
	{
		const std::vector<Curve> curves = curves_of(c, w, t);
		const size_t n = std::min<size_t>(t.size(), 36);
		if (n < 3)
			return;
		Scale s;
		s.lo = s.hi = 0.0;
		for (const Curve& k : curves)
			for (size_t r = 0; r < n; r++)
				if (const double v = (*k.values)[r]; !std::isnan(v))
					s.lo = std::min(s.lo, v), s.hi = std::max(s.hi, v);
		legend_of(c, w, curves, a, b);
		const ImVec2 o((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
		const float r = std::min((b.y - a.y) * 0.5f - c.px * 1.5f, (b.x - a.x) * 0.5f - c.px * 2.0f);
		if (r < c.px)
			return;
		graduate(s, std::clamp((int)(r / (c.px * 1.8f)), 2, 6), true);
		auto at = [&](size_t i, double value) {
			const float angle = -pi * 0.5f + 2.0f * pi * (float)i / (float)n, d = s.at(value, 0.0f, r);
			return ImVec2(o.x + std::cos(angle) * d, o.y + std::sin(angle) * d);
		};
		const float thin = std::max(c.px * 0.04f, 1.0f);
		for (size_t i = 0; i < n; i++)
		{
			if (w.grid)
			{
				c.dl->AddLine(o, at(i, s.hi), c.faded(0.2f), thin);
				for (double v : s.ticks)
					c.dl->AddLine(at(i, v), at((i + 1) % n, v), c.faded(0.16f), thin);
			}
			// the names around, held by the side that faces the centre
			const ImVec2 p = at(i, s.hi), d((p.x - o.x) / r, (p.y - o.y) / r);
			const ImVec2 q(p.x + d.x * c.px * 0.5f, p.y + d.y * c.px * 0.75f - c.px * 0.5f);
			const Anchor anchor = std::fabs(d.x) < 0.2f ? Anchor::Center : d.x > 0.0f ? Anchor::Left : Anchor::Right;
			c.text(row_name(w, t, i), q, anchor, c.faded(0.85f), anchor == Anchor::Center ? r * 1.2f : anchor == Anchor::Left ? b.x - q.x : q.x - a.x, small);
		}
		for (const Curve& k : curves)
		{
			std::vector<ImVec2> points;
			for (size_t i = 0; i < n; i++)
				points.push_back(at(i, std::isnan((*k.values)[i]) ? s.lo : (*k.values)[i]));
			c.dl->AddConcavePolyFilled(points.data(), (int)points.size(), with_alpha(k.color, 0.18f));
			c.dl->AddPolyline(points.data(), (int)points.size(), k.color, ImDrawFlags_Closed, std::max(c.px * 0.12f, 1.0f));
			if (w.markers)
				for (const ImVec2& p : points)
					c.dl->AddCircleFilled(p, std::max(c.px * 0.2f, 1.0f), k.color);
		}
		for (double v : s.ticks)
			if (v > s.lo)
				c.text(data::number_text(v, s.decimals, t.format.decimal), ImVec2(o.x + c.px * 0.25f, at(0, v).y - c.px * 0.05f), Anchor::Left, c.faded(0.6f), FLT_MAX, 0.7f);
	}

	// A cell for each row and column, the stronger the larger its number; the negative ones have the second colour of the palette
	static void draw_heat_map(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, const ImVec2& b)
	{
		const std::vector<Curve> curves = curves_of(c, w, t);
		const size_t n = std::min<size_t>(t.size(), 200);
		double lo = DBL_MAX, hi = -DBL_MAX;
		float names = 0.0f;
		for (size_t r = 0; r < n; r++)
		{
			names = std::max(names, c.width(row_name(w, t, r), small));
			for (const Curve& k : curves)
				if (const double v = (*k.values)[r]; !std::isnan(v))
					lo = std::min(lo, v), hi = std::max(hi, v);
		}
		if (lo > hi)
			return;
		a.x += std::min(names, (b.x - a.x) * 0.3f) + c.px * 0.5f;
		a.y += c.px * 1.4f;
		const float cw = (b.x - a.x) / (float)curves.size(), ch = (b.y - a.y) / (float)n, gap = std::min(std::min(cw, ch) * 0.03f, c.px * 0.1f);
		if (cw <= 0.0f || ch <= 0.0f)
			return;
		for (size_t k = 0; k < curves.size(); k++)
			c.text(curves[k].name, ImVec2(a.x + cw * ((float)k + 0.5f), a.y - c.px * 1.2f), Anchor::Center, c.faded(0.85f), cw * 0.96f, small);
		const size_t every = std::max<size_t>(1, (size_t)std::ceil(c.px * small * 1.15f / ch));
		const double far = std::max(std::fabs(lo), std::fabs(hi));
		const ImU32 plus = c.series(w, 0), minus = c.shade(down_color);
		for (size_t r = 0; r < n; r++)
		{
			const float y = a.y + ch * (float)r;
			if (r % every == 0)
				c.text(row_name(w, t, r), ImVec2(a.x - c.px * 0.35f, y + ch * 0.5f - c.px * small * 0.58f), Anchor::Right, c.faded(0.85f), names * 1.02f, small);
			for (size_t k = 0; k < curves.size(); k++)
			{
				const double v = (*curves[k].values)[r];
				const float x = a.x + cw * (float)k;
				if (std::isnan(v))
					continue;
				// from the lowest to the highest, or from zero on both sides when there are negative numbers
				const double share = lo < 0.0 ? std::fabs(v) / std::max(far, 1e-300) : hi > lo ? (v - lo) / (hi - lo) : 1.0;
				c.dl->AddRectFilled(ImVec2(x + gap, y + gap), ImVec2(x + cw - gap, y + ch - gap), with_alpha(v < 0.0 ? minus : plus, 0.08f + 0.87f * (float)share), c.px * 0.12f);
				const std::string text = one_line(t.rows[r][curves[k].column]);
				if (w.values && ch > c.px * 0.95f && c.width(text, 0.8f) < cw - gap * 2.0f)
					c.text(text, ImVec2(x + cw * 0.5f, y + ch * 0.5f - c.px * 0.47f), Anchor::Center, share > 0.72 && !c.light ? dark_ink : c.ink, FLT_MAX, 0.8f);
			}
		}
	}

	// The abscissa, the ordinate, and the second column as the area of the disc
	static void draw_bubbles(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, ImVec2 b)
	{
		const std::vector<Curve> curves = curves_of(c, w, t);
		const bool has_x = t.is_number(w.x), sized = curves.size() > 1;
		struct Point { double x, y, size; };
		std::vector<Point> points;
		double largest = 0.0;
		Scale sx, sy;
		sx.lo = sy.lo = DBL_MAX, sx.hi = sy.hi = -DBL_MAX;
		for (size_t r = 0; r < std::min<size_t>(t.size(), 5000); r++)
		{
			const Point p{ has_x ? t.columns[w.x].values[r] : (double)r + 1.0, (*curves[0].values)[r], sized ? std::fabs((*curves[1].values)[r]) : 1.0 };
			if (std::isnan(p.x) || std::isnan(p.y) || std::isnan(p.size))
				continue;
			points.push_back(p);
			largest = std::max(largest, p.size);
			sx.lo = std::min(sx.lo, p.x), sx.hi = std::max(sx.hi, p.x), sy.lo = std::min(sy.lo, p.y), sy.hi = std::max(sy.hi, p.y);
		}
		if (points.empty())
			return;
		if (sized && w.legend)
		{
			c.dl->AddCircle(ImVec2(b.x - c.px * 0.6f, a.y + c.px * 0.55f), c.px * 0.35f, curves[0].color, 0, std::max(c.px * 0.08f, 1.0f));
			c.text(data::Table::label(curves[1].name, curves[1].unit), ImVec2(b.x - c.px * 1.2f, a.y), Anchor::Right, c.faded(0.8f), (b.x - a.x) * 0.48f, small);
		}
		if (!titles(c, w, has_x ? column_title(w, t, w.x) : "", data::Table::label(curves[0].name, curves[0].unit), a, b))
			return;
		const float widest = std::min(b.x - a.x, b.y - a.y) * 0.09f;
		// room for the discs at the edges
		const double mx = (sx.hi - sx.lo) * widest / (b.x - a.x), my = (sy.hi - sy.lo) * widest / (b.y - a.y);
		sx.lo -= mx, sx.hi += mx, sy.lo -= my, sy.hi += my;
		fit_values(c, w, sy, a, b, t.format.decimal);
		graduate(sx, std::clamp((int)((b.x - a.x) / (c.px * 4.5f)), 2, 12), true);
		value_axis(c, sy, a, b, w.grid, t.format.decimal);
		number_axis(c, sx, a, b, w.grid, t.format.decimal);
		base_line(c, ImVec2(a.x, b.y), b);
		// the large ones first, so that they hide none
		std::sort(points.begin(), points.end(), [](const Point& p, const Point& q) { return p.size > q.size; });
		c.dl->PushClipRect(a, b, true);
		for (const Point& p : points)
		{
			const ImVec2 at(sx.at(p.x, a.x, b.x), sy.at(p.y, b.y, a.y));
			const float r = std::max(sized ? widest * (float)std::sqrt(p.size / std::max(largest, 1e-300)) : c.px * 0.3f, 1.5f);
			c.dl->AddCircleFilled(at, r, with_alpha(curves[0].color, 0.5f));
			c.dl->AddCircle(at, r, curves[0].color, 0, std::max(c.px * 0.06f, 1.0f));
		}
		c.dl->PopClipRect();
	}

	// Each number starts where the previous one ended; the sum comes last
	static void draw_waterfall(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, ImVec2 b)
	{
		const std::vector<Item> items = items_of(w, t, max_rows);
		if (items.empty())
			return;
		Scale s;
		s.lo = s.hi = 0.0;
		double sum = 0.0;
		for (const Item& i : items)
			sum += i.value, s.lo = std::min(s.lo, sum), s.hi = std::max(s.hi, sum);
		if (!titles(c, w, w.x >= 0 ? column_title(w, t, w.x) : "", column_title(w, t, w.y[0].column), a, b))
			return;
		fit_values(c, w, s, a, b, t.format.decimal);
		value_axis(c, s, a, b, w.grid, t.format.decimal);
		const size_t n = items.size() + 1;
		name_axis(c, n, [&](size_t i) { return i < items.size() ? items[i].name : std::string("="); }, a, b);
		const float place = (b.x - a.x) / (float)n, thin = std::max(c.px * 0.05f, 1.0f);
		double level = 0.0;
		c.dl->PushClipRect(ImVec2(a.x, a.y - c.px), ImVec2(b.x, b.y + c.px * 0.1f), true);
		for (size_t i = 0; i < n; i++)
		{
			const bool last = i == items.size();
			const double from = last ? 0.0 : level, to = last ? sum : level + items[i].value;
			const float x = a.x + place * ((float)i + 0.12f), y0 = s.at(from, b.y, a.y), y1 = s.at(to, b.y, a.y);
			const ImU32 color = last ? c.series(w, 0) : c.shade(items[i].value < 0.0 ? down_color : up_color);
			c.dl->AddRectFilled(ImVec2(x, std::min(y0, y1)), ImVec2(std::max(x + place * 0.76f, x + 1.0f), std::max(std::max(y0, y1), std::min(y0, y1) + 1.0f)), color);
			if (!last)
				c.dl->AddLine(ImVec2(x + place * 0.76f, y1), ImVec2(x + place, y1), c.faded(0.5f), thin);
			const std::string text = last ? short_number(sum, t.format.decimal) : items[i].cell;
			if (w.values && c.width(text, 0.75f) < place * 1.05f)
				c.text(text, ImVec2(x + place * 0.38f, std::min(y0, y1) - c.px * 0.95f), Anchor::Center, c.ink, FLT_MAX, 0.75f);
			level = to;
		}
		c.dl->PopClipRect();
		const float zero = std::clamp(s.at(0.0, b.y, a.y), a.y, b.y);
		base_line(c, ImVec2(a.x, zero), ImVec2(b.x, zero));
	}

	// The steps of a process: their width is what is left, with its share of the first one
	static void draw_funnel(const Canvas& c, const DataWidget& w, const data::Table& t, const ImVec2& a, const ImVec2& b)
	{
		const std::vector<Item> items = items_of(w, t, 20);
		double largest = 0.0;
		float names = 0.0f;
		for (const Item& i : items)
			largest = std::max(largest, i.value), names = std::max(names, c.width(i.name));
		if (largest <= 0.0)
			return;
		names = w.legend ? std::min(names, (b.x - a.x) * 0.35f) + c.px * 0.8f : 0.0f;
		const float left = a.x + names, middle = (left + b.x) * 0.5f, place = (b.y - a.y) / (float)items.size();
		auto half = [&](size_t i) { return (float)(std::max(items[i].value, 0.0) / largest) * (b.x - left) * 0.5f; };
		for (size_t i = 0; i < items.size(); i++)
		{
			const float y0 = a.y + place * (float)i, y1 = y0 + place * 0.94f, top = half(i);
			// narrows towards the next step
			const float bottom = i + 1 < items.size() ? top + (std::min(half(i + 1), top) - top) * 0.6f : top * 0.85f;
			c.dl->AddQuadFilled(ImVec2(middle - top, y0), ImVec2(middle + top, y0), ImVec2(middle + bottom, y1), ImVec2(middle - bottom, y1), c.shade(series_color(i)));
			const float line = (y0 + y1) * 0.5f - c.px * 0.58f;
			if (w.legend)
				c.text(items[i].name, ImVec2(a.x, line), Anchor::Left, c.ink, names - c.px * 0.4f);
			if (place < c.px)
				continue;
			const double first = items[0].value;
			const std::string text = items[i].cell + (i > 0 && first > 0.0 ? "  (" + data::number_text(items[i].value / first * 100.0, 0, t.format.decimal) + " %)" : "");
			// beside the step when it is too narrow
			if (c.width(text, 0.9f) < (top + bottom) * 0.95f)
				c.text(text, ImVec2(middle, line), Anchor::Center, dark_ink, FLT_MAX, 0.9f);
			else
				c.text(text, ImVec2(middle + top + c.px * 0.4f, line), Anchor::Left, c.ink, b.x - middle - top - c.px * 0.4f, 0.9f);
		}
	}

	// Rectangles whose area is the number, as close to squares as possible: rows are filled along the short side of what is left,
	// as long as the proportions get better
	static void draw_treemap(const Canvas& c, const DataWidget& w, const data::Table& t, ImVec2 a, const ImVec2& b)
	{
		std::vector<Item> items = items_of(w, t, max_rows);
		std::erase_if(items, [](const Item& i) { return i.value <= 0.0; });
		std::stable_sort(items.begin(), items.end(), [](const Item& p, const Item& q) { return p.value > q.value; });
		const double total = std::accumulate(items.begin(), items.end(), 0.0, [](double s, const Item& i) { return s + i.value; });
		if (items.empty())
			return;
		const double k = (double)(b.x - a.x) * (b.y - a.y) / total;		// pixels for a unit
		const float gap = std::max(c.px * 0.06f, 0.5f);
		for (size_t i = 0; i < items.size();)
		{
			const double side = std::max(std::min(b.x - a.x, b.y - a.y), 1e-3f);
			// the worst proportions of a row of items, given their area
			auto worst = [&](double area, double least, double most) { return std::max(side * side * most / (area * area), area * area / (side * side * least)); };
			double area = items[i].value * k;
			size_t end = i + 1;
			for (double most = area; end < items.size(); end++)
			{
				const double next = items[end].value * k;
				if (worst(area + next, next, most) > worst(area, items[end - 1].value * k, most))
					break;
				area += next;
			}
			const bool tall = b.x - a.x >= b.y - a.y;						// the row is a column on the left, else a line on the top
			const float thick = (float)(area / side);
			float at = tall ? a.y : a.x;
			for (size_t j = i; j < end; j++)
			{
				const float length = (float)(items[j].value * k / area * side);
				const ImVec2 p = tall ? ImVec2(a.x, at) : ImVec2(at, a.y), q = tall ? ImVec2(a.x + thick, at + length) : ImVec2(at + length, a.y + thick);
				at += length;
				c.dl->AddRectFilled(ImVec2(p.x + gap, p.y + gap), ImVec2(q.x - gap, q.y - gap), c.shade(series_color(j)), c.px * 0.15f);
				const float room = q.x - p.x - c.px * 0.6f;
				if (q.y - p.y > c.px * 1.4f && room > c.px * 1.2f)
					c.text(items[j].name, ImVec2(p.x + c.px * 0.3f, p.y + c.px * 0.15f), Anchor::Left, dark_ink, room);
				const std::string share = w.values ? items[j].cell : data::number_text(items[j].value / total * 100.0, 0, t.format.decimal) + " %";
				if (q.y - p.y > c.px * 2.5f && c.width(share, small) < room)
					c.text(share, ImVec2(p.x + c.px * 0.3f, p.y + c.px * 1.35f), Anchor::Left, with_alpha(dark_ink, 0.75f), FLT_MAX, small);
			}
			(tall ? a.x : a.y) += thick;
			i = end;
		}
	}

	void draw_other_chart(const Canvas& c, const DataWidget& w, const data::Table& t, const ImVec2& a, const ImVec2& b)
	{
		switch (w.view)
		{
		case Show::HBars: draw_horizontal_bars(c, w, t, a, b); break;
		case Show::Combo: draw_combo(c, w, t, a, b); break;
		case Show::Histogram: draw_histogram(c, w, t, a, b); break;
		case Show::Box: draw_boxes(c, w, t, a, b); break;
		case Show::Radar: draw_radar(c, w, t, a, b); break;
		case Show::Heatmap: draw_heat_map(c, w, t, a, b); break;
		case Show::Bubble: draw_bubbles(c, w, t, a, b); break;
		case Show::Waterfall: draw_waterfall(c, w, t, a, b); break;
		case Show::Funnel: draw_funnel(c, w, t, a, b); break;
		case Show::Treemap: draw_treemap(c, w, t, a, b); break;
		default: break;
		}
	}
}
