// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "drawing/drawing.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace drawing
{
	static constexpr uintmax_t max_file = 64u << 20;

	Matrix Matrix::operator*(const Matrix& m) const
	{
		return { a * m.a + c * m.b, b * m.a + d * m.b, a * m.c + c * m.d, b * m.c + d * m.d, a * m.e + c * m.f + e, b * m.e + d * m.f + f };
	}

	Matrix Matrix::inverse() const
	{
		const double det = determinant();
		if (std::fabs(det) < 1e-30)
			return {};
		return { d / det, -b / det, -c / det, a / det, (c * f - d * e) / det, (b * e - a * f) / det };
	}

	double Matrix::scale() const
	{
		return std::sqrt(std::fabs(determinant()));
	}

	// ---- Colours ----

	// Colour between a (t = 0) and b (t = 1), channel by channel
	static uint32_t mix(uint32_t a, uint32_t b, double t)
	{
		uint32_t out = 0;
		for (int shift = 0; shift < 32; shift += 8)
		{
			const double x = a >> shift & 0xFF, y = b >> shift & 0xFF;
			out |= (uint32_t)std::lround(x + (y - x) * t) << shift;
		}
		return out;
	}

	// Colour of the paint at a point of the drawing
	uint32_t Paint::at(const Vec& p) const
	{
		if (kind == Kind::None || kind == Kind::Solid || stops.empty())
			return color;
		const Vec u = to_unit.apply(p);
		const double t = kind == Kind::Linear ? u.x : std::hypot(u.x, u.y);
		if (t <= stops.front().offset)
			return stops.front().color;
		for (size_t i = 1; i < stops.size(); i++)
			if (t <= stops[i].offset)
			{
				const double span = stops[i].offset - stops[i - 1].offset;
				return mix(stops[i - 1].color, stops[i].color, span > 0.0 ? (t - stops[i - 1].offset) / span : 1.0);
			}
		return stops.back().color;
	}

	void Paint::set_mean()
	{
		double sum[4] = {}, total = 0.0;
		for (size_t i = 0; i < stops.size(); i++)
		{
			// a stop counts for the half spans around it, the first and last ones up to the ends
			const double from = i ? (stops[i - 1].offset + stops[i].offset) * 0.5 : 0.0;
			const double to = i + 1 < stops.size() ? (stops[i].offset + stops[i + 1].offset) * 0.5 : 1.0;
			const double weight = std::max(to - from, 1e-6);
			for (int k = 0; k < 4; k++)
				sum[k] += weight * (stops[i].color >> (k * 8) & 0xFF);
			total += weight;
		}
		color = 0;
		for (int k = 0; k < 4 && total > 0.0; k++)
			color |= (uint32_t)std::lround(sum[k] / total) << (k * 8);
	}

	bool Drawing::is_black() const
	{
		auto black = [](uint32_t c) { return (c & 0xFF) == 0 || ((c >> 24) < 40 && (c >> 16 & 0xFF) < 40 && (c >> 8 & 0xFF) < 40); };
		for (const Item& item : items)
			if (item.is_label ? !black(item.label.color) : !black(item.path.fill.color) || !black(item.path.stroke))
				return false;
		return !items.empty();
	}

	// ---- Curves ----

	void add_curve(std::vector<Vec>& points, const Vec& p0, const Vec& p1, const Vec& p2, const Vec& p3, double tolerance)
	{
		const double d = std::max(std::hypot(p0.x - 2.0 * p1.x + p2.x, p0.y - 2.0 * p1.y + p2.y), std::hypot(p1.x - 2.0 * p2.x + p3.x, p1.y - 2.0 * p2.y + p3.y));
		const double wanted = std::sqrt(0.75 * d / std::max(tolerance, 1e-12));
		const int n = wanted < 200.0 ? std::max((int)std::ceil(wanted), 1) : 200;
		for (int i = 1; i <= n; i++)
		{
			const double t = (double)i / n, u = 1.0 - t, a = u * u * u, b = 3.0 * u * u * t, c = 3.0 * u * t * t, e = t * t * t;
			points.push_back({ a * p0.x + b * p1.x + c * p2.x + e * p3.x, a * p0.y + b * p1.y + c * p2.y + e * p3.y });
		}
	}

	// ---- Fills ----

	// The contours are cut into horizontal bands at each of their points and crossings. Inside a band the edges do not cross, the
	// rule of the fill tells the inside from the outside, and each span is a trapezoid; the spans between the same two edges in
	// following bands make one trapezoid. A linear gradient turns the plane so that its colours change along y only: bands cut at
	// its stops have exact colours.
	void fill_triangles(Path& path, double overlap)
	{
		path.triangles.clear();
		const Paint& paint = path.fill;
		if (paint.kind == Paint::Kind::None)
			return;
		Vec axis{ 0.0, 1.0 };
		std::vector<double> cuts;
		if (paint.kind == Paint::Kind::Linear)
		{
			const double ga = paint.to_unit.a, gc = paint.to_unit.c, len = std::hypot(ga, gc);
			if (len > 1e-30)
			{
				axis = { ga / len, gc / len };
				for (const Stop& s : paint.stops)
					cuts.push_back((s.offset - paint.to_unit.e) / len);
			}
		}
		auto turn = [&](const Vec& p) { return Vec{ p.x * axis.y - p.y * axis.x, p.x * axis.x + p.y * axis.y }; };
		auto back = [&](const Vec& p) { return Vec{ p.x * axis.y + p.y * axis.x, -p.x * axis.x + p.y * axis.y }; };

		struct Edge
		{
			double x0, y0, x1, y1;						// y0 < y1
			int way;
			double x(double y) const { return x0 + (x1 - x0) * (y - y0) / (y1 - y0); }
		};
		std::vector<Edge> edges;
		std::vector<double> ys;
		double top = DBL_MAX, bottom = -DBL_MAX;
		for (const Contour& c : path.contours)
		{
			if (c.points.size() < 3)
				continue;
			Vec p = turn(c.points.back());
			for (const Vec& next : c.points)
			{
				const Vec q = turn(next);
				if (p.y < q.y)
					edges.push_back({ p.x, p.y, q.x, q.y, 1 });
				else if (q.y < p.y)
					edges.push_back({ q.x, q.y, p.x, p.y, -1 });
				ys.push_back(q.y);
				top = std::min(top, q.y), bottom = std::max(bottom, q.y);
				p = q;
			}
		}
		if (edges.empty())
			return;
		std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.y0 < b.y0; });
		// crossings; skipped in a huge path, where they would take too long
		if (edges.size() <= 30000)
			for (size_t i = 0; i < edges.size(); i++)
			{
				const Edge& a = edges[i];
				const double alo = std::min(a.x0, a.x1), ahi = std::max(a.x0, a.x1);
				for (size_t j = i + 1; j < edges.size() && edges[j].y0 < a.y1; j++)
				{
					const Edge& b = edges[j];
					if (std::min(b.x0, b.x1) > ahi || std::max(b.x0, b.x1) < alo)
						continue;
					const double from = b.y0, to = std::min(a.y1, b.y1), d0 = a.x(from) - b.x(from), d1 = a.x(to) - b.x(to);
					if ((d0 < 0.0 && d1 > 0.0) || (d0 > 0.0 && d1 < 0.0))
						ys.push_back(from + (to - from) * d0 / (d0 - d1));
				}
			}
		for (double y : cuts)
			if (y > top && y < bottom)
				ys.push_back(y);
		std::sort(ys.begin(), ys.end());
		const double eps = (bottom - top) * 1e-10;
		ys.erase(std::unique(ys.begin(), ys.end(), [eps](double a, double b) { return b - a <= eps; }), ys.end());

		auto add_triangle = [&](const Vec& a, const Vec& b, const Vec& c) {
			for (const Vec& p : { a, b, c })
				path.triangles.push_back({ (float)p.x, (float)p.y, paint.at(p) });
		};
		// a radial gradient is followed by small triangles
		const double fine = std::max(path.hi.x - path.lo.x, path.hi.y - path.lo.y) / 20.0;
		auto split = [&](auto&& self, const Vec& a, const Vec& b, const Vec& c, int depth) -> void {
			const double ab = std::hypot(b.x - a.x, b.y - a.y), bc = std::hypot(c.x - b.x, c.y - b.y), ca = std::hypot(a.x - c.x, a.y - c.y);
			if (depth == 0 || std::max({ ab, bc, ca }) <= fine)
				return add_triangle(a, b, c);
			auto middle = [](const Vec& p, const Vec& q) { return Vec{ (p.x + q.x) * 0.5, (p.y + q.y) * 0.5 }; };
			if (ab >= bc && ab >= ca)
			{
				const Vec m = middle(a, b);
				self(self, a, m, c, depth - 1), self(self, m, b, c, depth - 1);
			}
			else if (bc >= ca)
			{
				const Vec m = middle(b, c);
				self(self, a, b, m, depth - 1), self(self, a, m, c, depth - 1);
			}
			else
			{
				const Vec m = middle(c, a);
				self(self, a, b, m, depth - 1), self(self, m, b, c, depth - 1);
			}
		};
		auto triangle = [&](const Vec& a, const Vec& b, const Vec& c) {
			if (paint.kind == Paint::Kind::Radial)
				split(split, a, b, c, 10);
			else
				add_triangle(a, b, c);
		};

		struct Span { int left, right; double y0; };
		auto emit = [&](const Span& s, double y1) {
			const Edge &l = edges[s.left], &r = edges[s.right];
			// a hair more at the bottom, under the next one
			const double y2 = y1 + overlap;
			const Vec a = back({ l.x(s.y0), s.y0 }), b = back({ r.x(s.y0), s.y0 }), c = back({ r.x(y2), y2 }), d = back({ l.x(y2), y2 });
			const double flat = (path.hi.x - path.lo.x + path.hi.y - path.lo.y) * 1e-7;
			if (r.x(s.y0) - l.x(s.y0) > flat)
				triangle(a, b, c);
			if (r.x(y2) - l.x(y2) > flat)
				triangle(a, c, d);
		};

		std::vector<Span> open, now;
		std::vector<std::pair<double, int>> order;
		std::vector<int> active;
		size_t next = 0;
		for (size_t i = 0; i + 1 < ys.size(); i++)
		{
			const double y0 = ys[i], y1 = ys[i + 1], middle = (y0 + y1) * 0.5;
			active.erase(std::remove_if(active.begin(), active.end(), [&](int e) { return edges[e].y1 <= middle; }), active.end());
			for (; next < edges.size() && edges[next].y0 < middle; next++)
				if (edges[next].y1 > middle)
					active.push_back((int)next);
			order.clear();
			for (int e : active)
				order.push_back({ edges[e].x(middle), e });
			std::sort(order.begin(), order.end());
			now.clear();
			int winding = 0, left = -1;
			for (const auto& [x, e] : order)
			{
				const bool was = path.even_odd ? (winding & 1) != 0 : winding != 0;
				winding += edges[e].way;
				const bool is = path.even_odd ? (winding & 1) != 0 : winding != 0;
				if (!was && is)
					left = e;
				else if (was && !is)
					now.push_back({ left, e, y0 });
			}
			const bool cut = std::any_of(cuts.begin(), cuts.end(), [&](double c) { return std::fabs(c - y0) <= eps * 2.0; });
			for (const Span& s : open)
			{
				auto same = std::find_if(now.begin(), now.end(), [&](const Span& n) { return n.left == s.left && n.right == s.right; });
				if (same != now.end() && !cut)
					same->y0 = s.y0;
				else
					emit(s, y0);
			}
			open.swap(now);
		}
		for (const Span& s : open)
			emit(s, ys.back());
	}

	// ---- Polygons ----

	// Point in polygon, by the parity of the edges crossed on one side
	static bool contains(const std::vector<Vec>& polygon, const Vec& p)
	{
		bool in = false;
		for (size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++)
		{
			const Vec &a = polygon[i], &b = polygon[j];
			if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
				in = !in;
		}
		return in;
	}

	// The filled areas of a path: each outer ring, with the holes it contains
	std::vector<Outline> outlines(const Path& path)
	{
		struct Ring
		{
			std::vector<Vec> points;
			double area = 0.0;							// its sign is the direction
			int parent = -1;							// of a hole
			bool outer = false, hole = false;
		};
		std::vector<Ring> rings;
		for (const Contour& c : path.contours)
		{
			Ring r;
			r.points = c.points;
			for (size_t i = 0, j = c.points.size() - 1; i < c.points.size(); j = i++)
				r.area += (c.points[j].x * c.points[i].y - c.points[i].x * c.points[j].y) * 0.5;
			if (c.points.size() > 2 && r.area != 0.0)
				rings.push_back(std::move(r));
		}
		std::vector<std::vector<int>> around(rings.size());
		for (size_t i = 0; i < rings.size(); i++)
		{
			int winding = 0;
			for (size_t j = 0; j < rings.size(); j++)
				if (j != i && std::fabs(rings[j].area) > std::fabs(rings[i].area) && contains(rings[j].points, rings[i].points[0]))
					around[i].push_back((int)j), winding += path.even_odd || rings[j].area > 0.0 ? 1 : -1;
			const int own = path.even_odd || rings[i].area > 0.0 ? 1 : -1;
			const bool outside = path.even_odd ? (winding & 1) != 0 : winding != 0;
			const bool inside = path.even_odd ? ((winding + own) & 1) != 0 : winding + own != 0;
			rings[i].outer = !outside && inside, rings[i].hole = outside && !inside;
		}
		for (size_t i = 0; i < rings.size(); i++)
			for (int j : around[i])
				if (rings[i].hole && rings[j].outer && (rings[i].parent < 0 || std::fabs(rings[j].area) < std::fabs(rings[rings[i].parent].area)))
					rings[i].parent = j;

		std::vector<Outline> out;
		for (size_t i = 0; i < rings.size(); i++)
		{
			if (!rings[i].outer)
				continue;
			Outline o;
			o.points = rings[i].points;
			std::vector<int> holes;
			for (size_t j = 0; j < rings.size(); j++)
				if (rings[j].parent == (int)i)
					holes.push_back((int)j);
			while (!holes.empty())
			{
				// the nearest hole first: no other one can be crossed
				size_t best = 0, from = 0, to = 0;
				double least = DBL_MAX;
				for (size_t h = 0; h < holes.size(); h++)
					for (size_t b = 0; b < rings[holes[h]].points.size(); b++)
						for (size_t a = 0; a < o.points.size(); a++)
						{
							const Vec &p = o.points[a], &q = rings[holes[h]].points[b];
							const double d = (p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y);
							if (d < least)
								least = d, best = h, from = a, to = b;
						}
				std::vector<Vec> hole = rings[holes[best]].points;
				std::rotate(hole.begin(), hole.begin() + to, hole.end());
				hole.push_back(hole.front());
				// a hole turns the other way
				if ((rings[holes[best]].area > 0.0) == (rings[i].area > 0.0))
					std::reverse(hole.begin(), hole.end());
				hole.push_back(o.points[from]);
				o.points.insert(o.points.begin() + from + 1, hole.begin(), hole.end());
				o.bridged = true;
				holes.erase(holes.begin() + best);
			}
			out.push_back(std::move(o));
		}
		return out;
	}

	// ---- Files ----

	std::string to_utf8(const std::string& text)
	{
		// already UTF-8?
		bool valid = true;
		for (size_t i = 0; i < text.size() && valid;)
		{
			const unsigned char c = (unsigned char)text[i];
			const int n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
			valid = n > 0 && i + n <= text.size();
			for (int k = 1; k < n && valid; k++)
				valid = ((unsigned char)text[i + k] & 0xC0) == 0x80;
			i += n;
		}
		if (valid)
			return text;
		std::string out;
		for (unsigned char c : text)
		{
			// 0x80..0x9F are rare signs of Windows-1252 (quotes, dashes): the two usual ones only
			const unsigned code = c == 0x92 ? 0x2019 : c == 0x80 ? 0x20AC : c;
			if (code < 0x80)
				out += (char)code;
			else if (code < 0x800)
				out += (char)(0xC0 | code >> 6), out += (char)(0x80 | (code & 0x3F));
			else
				out += (char)(0xE0 | code >> 12), out += (char)(0x80 | (code >> 6 & 0x3F)), out += (char)(0x80 | (code & 0x3F));
		}
		return out;
	}

	// Bounds, origin at the top left corner, then the triangles
	static bool finish(Drawing& d, std::string& error)
	{
		Vec lo{ DBL_MAX, DBL_MAX }, hi{ -DBL_MAX, -DBL_MAX };
		auto add = [&](double x0, double y0, double x1, double y1) {
			lo = { std::min(lo.x, x0), std::min(lo.y, y0) }, hi = { std::max(hi.x, x1), std::max(hi.y, y1) };
		};
		std::erase_if(d.items, [](Item& item) {
			if (item.is_label)
				return item.label.text.empty() || !(item.label.size > 0.0) || !std::isfinite(item.label.position.x + item.label.position.y);
			Path& p = item.path;
			p.lo = { DBL_MAX, DBL_MAX }, p.hi = { -DBL_MAX, -DBL_MAX };
			for (Contour& c : p.contours)
				for (const Vec& q : c.points)
				{
					if (!std::isfinite(q.x) || !std::isfinite(q.y))
						return true;
					p.lo = { std::min(p.lo.x, q.x), std::min(p.lo.y, q.y) }, p.hi = { std::max(p.hi.x, q.x), std::max(p.hi.y, q.y) };
				}
			return p.lo.x > p.hi.x || (p.fill.kind == Paint::Kind::None && (p.stroke & 0xFF) == 0);
		});
		for (const Item& item : d.items)
			if (item.is_label)
			{
				// the width of the text is not known here: about half its size per letter
				const Label& l = item.label;
				const double w = l.size * 0.55 * l.text.size(), a = l.angle * 3.14159265358979 / 180.0;
				const double from = -w * l.anchor * 0.5;
				for (double x : { from, from + w })
					for (double y : { -l.size * 0.8, l.size * 0.2 })
					{
						const Vec p{ l.position.x + x * std::cos(a) - y * std::sin(a), l.position.y + x * std::sin(a) + y * std::cos(a) };
						add(p.x, p.y, p.x, p.y);
					}
			}
			else
			{
				const double h = (item.path.stroke & 0xFF) ? item.path.width * 0.5 : 0.0;
				add(item.path.lo.x - h, item.path.lo.y - h, item.path.hi.x + h, item.path.hi.y + h);
			}
		if (d.items.empty())
			return error = "nothing to draw in the file", false;
		const double size = std::max(hi.x - lo.x, hi.y - lo.y);
		if (!(size > 0.0))
			return error = "the drawing has no size", false;
		d.width = std::max(hi.x - lo.x, size * 1e-3), d.height = std::max(hi.y - lo.y, size * 1e-3);
		for (Item& item : d.items)
		{
			if (item.is_label)
			{
				item.label.position = { item.label.position.x - lo.x, item.label.position.y - lo.y };
				continue;
			}
			Path& p = item.path;
			for (Contour& c : p.contours)
				for (Vec& q : c.points)
					q = { q.x - lo.x, q.y - lo.y };
			p.lo = { p.lo.x - lo.x, p.lo.y - lo.y }, p.hi = { p.hi.x - lo.x, p.hi.y - lo.y };
			p.fill.to_unit = p.fill.to_unit * Matrix{ 1.0, 0.0, 0.0, 1.0, lo.x, lo.y };
			// the overlap would be seen through a transparent fill
			const bool opaque = p.fill.kind == Paint::Kind::Solid && (p.fill.color & 0xFF) == 0xFF;
			fill_triangles(p, opaque ? size * 3e-5 : 0.0);
		}
		return true;
	}

	bool load(const std::string& path, Drawing& drawing, std::string& error)
	{
		try
		{
			const std::filesystem::path file(std::u8string(path.begin(), path.end()));
			std::error_code ec;
			const uintmax_t size = std::filesystem::file_size(file, ec);
			std::ifstream in(file, std::ios::binary);
			if (ec || !in)
				return error = "cannot read " + path, false;
			if (size > max_file)
				return error = "the file is larger than 64 MB", false;
			std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			std::string ext = file.extension().string();
			std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			Drawing read;
			if (!(ext == ".dxf" ? read_dxf(text, read, error) : read_svg(text, read, error)) || !finish(read, error))
				return false;
			drawing = std::move(read);
			return true;
		}
		catch (const std::exception& e)
		{
			error = e.what();
			return false;
		}
	}
}
