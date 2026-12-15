// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Text DXF reader, seen from above. Read: lines, polylines, circles, arcs, ellipses, splines, solids, hatches, texts, blocks,
// dimensions (by their block), with the colours and the line types of the layers. Ignored: the paper space, 3D solids, images.

#include "drawing/drawing.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>

namespace drawing
{
	static constexpr double pi = 3.14159265358979323846;
	static constexpr int by_block = 0, by_layer = 256, max_depth = 24;

	struct Group
	{
		int code = 0;
		std::string value;
		double number() const { return std::strtod(value.c_str(), nullptr); }
		int integer() const { return (int)std::strtol(value.c_str(), nullptr, 10); }
	};

	// An entity, its first group being its type
	struct Entity
	{
		const Group* first = nullptr;
		const Group* last = nullptr;
		const Group* begin() const { return first; }
		const Group* end() const { return last; }
		const std::string& type() const { return first->value; }
		const Group* find(int code) const
		{
			for (const Group& g : *this)
				if (g.code == code)
					return &g;
			return nullptr;
		}
		double number(int code, double fallback = 0.0) const { const Group* g = find(code); return g ? g->number() : fallback; }
		int integer(int code, int fallback = 0) const { const Group* g = find(code); return g ? g->integer() : fallback; }
		std::string text(int code) const { const Group* g = find(code); return g ? g->value : std::string(); }
		Vec point(int code) const { return { number(code), number(code + 10) }; }
	};

	// Colour of the AutoCAD index
	static uint32_t index_color(int index)
	{
		static const uint32_t first[10] = { 0xFFFFFFFF, 0xFF0000FF, 0xFFFF00FF, 0x00FF00FF, 0x00FFFFFF, 0x0000FFFF, 0xFF00FFFF, 0xFFFFFFFF, 0x808080FF, 0xC0C0C0FF };
		static const uint32_t greys[6] = { 0x333333FF, 0x505050FF, 0x696969FF, 0x828282FF, 0xBEBEBEFF, 0xFFFFFFFF };
		static const double values[5] = { 255.0, 189.0, 129.0, 104.0, 79.0 };
		if (index < 0 || index > 255)
			return 0xFFFFFFFF;
		if (index < 10)
			return first[index];
		if (index >= 250)
			return greys[index - 250];
		// 24 hues, each with five values, full or pale
		const double hue = (index / 10 - 1) / 4.0, value = values[index % 10 / 2], low = index % 2 ? value * 2.0 / 3.0 : 0.0;
		uint32_t color = 0;
		for (int k = 0; k < 3; k++)
		{
			double d = std::fabs(hue - k * 2.0);
			d = std::min(d, 6.0 - d);
			color = color << 8 | (uint32_t)std::lround(low + (value - low) * std::clamp(2.0 - d, 0.0, 1.0));
		}
		return color << 8 | 0xFF;
	}

	class DxfReader
	{
	public:
		explicit DxfReader(Drawing& drawing) : _drawing(drawing) {}

		bool read(const std::string& text, std::string& error)
		{
			if (text.compare(0, 18, "AutoCAD Binary DXF") == 0)
				return error = "binary DXF is not supported: save it as a text DXF", false;
			split_groups(text);
			sections();
			_drawing.technical = true;
			const Style style{ 0xFFFFFFFF, false, "0" };
			// y is upwards in a DXF
			for (size_t i = 0; i < _entities.size(); i++)
				entity(_entities, i, Matrix{ 1.0, 0.0, 0.0, -1.0, 0.0, 0.0 }, style, 0);
			if (_too_complex)
				return error = "the drawing is too complex", false;
			return true;
		}

	private:
		// What the entities of a block take from its insertion
		struct Style
		{
			uint32_t color;
			bool dashed;
			std::string layer;
		};
		struct Layer
		{
			uint32_t color = 0xFFFFFFFF;
			bool dashed = false, visible = true;
		};
		struct Block
		{
			Vec base;
			std::vector<Entity> entities;
		};

		// ---- Structure ----

		void split_groups(const std::string& text)
		{
			size_t p = 0;
			auto line = [&](std::string& out) {
				if (p >= text.size())
					return false;
				const size_t end = std::min(text.find('\n', p), text.size());
				size_t last = end;
				while (last > p && (text[last - 1] == '\r'))
					last--;
				out = text.substr(p, last - p);
				p = end + 1;
				return true;
			};
			for (std::string code, value; line(code) && line(value);)
			{
				Group g;
				g.code = (int)std::strtol(code.c_str(), nullptr, 10);
				// the names must compare whatever the blanks around them; a text keeps its own
				if (g.code != 1 && g.code != 3)
				{
					const size_t a = value.find_first_not_of(" \t"), b = value.find_last_not_of(" \t");
					value = a == std::string::npos ? std::string() : value.substr(a, b - a + 1);
				}
				g.value = std::move(value);
				_groups.push_back(std::move(g));
			}
		}

		void sections()
		{
			std::vector<Entity> all;
			for (size_t i = 0; i < _groups.size();)
			{
				size_t end = i + 1;
				while (end < _groups.size() && _groups[end].code != 0)
					end++;
				if (_groups[i].code == 0)
					all.push_back({ &_groups[i], _groups.data() + end });
				i = end;
			}
			std::string section;
			Block* block = nullptr;
			for (const Entity& e : all)
			{
				const std::string& type = e.type();
				if (type == "SECTION")
					section = e.text(2), block = nullptr;
				else if (type == "ENDSEC")
					section.clear();
				else if (section == "TABLES" && type == "LAYER")
				{
					Layer& l = _layers[e.text(2)];
					const int color = e.integer(62, 7);
					l.visible = color >= 0 && (e.integer(70) & 1) == 0;
					l.color = e.find(420) ? true_color(e.integer(420)) : index_color(std::abs(color));
					l.dashed = is_dashed(e.text(6));
				}
				else if (section == "BLOCKS" && type == "BLOCK")
				{
					block = &_blocks[e.text(2)];
					block->base = e.point(10);
				}
				else if (section == "BLOCKS" && type == "ENDBLK")
					block = nullptr;
				else if (section == "BLOCKS" && block)
					block->entities.push_back(e);
				else if (section == "ENTITIES")
					_entities.push_back(e);
			}
		}

		static uint32_t true_color(int rgb) { return (uint32_t)(rgb & 0xFFFFFF) << 8 | 0xFF; }

		static bool is_dashed(std::string type)
		{
			std::transform(type.begin(), type.end(), type.begin(), [](unsigned char c) { return (char)std::toupper(c); });
			return !type.empty() && type != "CONTINUOUS" && type != "BYLAYER" && type != "BYBLOCK";
		}

		// ---- Drawing ----

		// The entities drawn in the plane of an object seen from below are mirrored
		static Matrix seen(const Entity& e, const Matrix& m)
		{
			return e.number(230, 1.0) < 0.0 ? m * Matrix{ -1.0, 0.0, 0.0, 1.0, 0.0, 0.0 } : m;
		}

		static void arc(std::vector<Vec>& out, const Matrix& m, const Vec& c, const Vec& u, const Vec& v, double from, double to)
		{
			const int n = std::clamp((int)std::ceil(std::fabs(to - from) / (2.0 * pi) * 128.0), 2, 256);
			for (int i = 0; i <= n; i++)
			{
				const double a = from + (to - from) * i / n, x = std::cos(a), y = std::sin(a);
				out.push_back(m.apply({ c.x + u.x * x + v.x * y, c.y + u.y * x + v.y * y }));
			}
		}

		struct Corner { Vec p; double bulge = 0.0; };

		// Polyline whose segments may be arcs: bulge = tangent of a quarter of their angle
		static Contour polyline(const std::vector<Corner>& corners, bool closed, const Matrix& m)
		{
			Contour out;
			out.closed = closed;
			for (size_t i = 0; i < corners.size(); i++)
			{
				const Corner& a = corners[i];
				out.points.push_back(m.apply(a.p));
				if (a.bulge == 0.0 || (i + 1 == corners.size() && !closed))
					continue;
				const Vec b = corners[(i + 1) % corners.size()].p;
				const double dx = b.x - a.p.x, dy = b.y - a.p.y, k = (1.0 / a.bulge - a.bulge) * 0.25;
				const Vec c{ (a.p.x + b.x) * 0.5 - dy * k, (a.p.y + b.y) * 0.5 + dx * k };
				const double r = std::hypot(a.p.x - c.x, a.p.y - c.y), from = std::atan2(a.p.y - c.y, a.p.x - c.x);
				std::vector<Vec> points;
				arc(points, m, c, { r, 0.0 }, { 0.0, r }, from, from + 4.0 * std::atan(a.bulge));
				if (points.size() > 2)
					out.points.insert(out.points.end(), points.begin() + 1, points.end() - 1);
			}
			return out;
		}

		// Points of a B-spline (de Boor); `weights` is empty or as long as the control points
		static void spline(std::vector<Vec>& out, const Matrix& m, int degree, const std::vector<double>& knots, const std::vector<Vec>& control,
			const std::vector<double>& weights)
		{
			const int n = (int)control.size();
			if (degree < 1 || degree > 10 || n <= degree || (int)knots.size() < n + degree + 1)
			{
				for (const Vec& p : control)
					out.push_back(m.apply(p));
				return;
			}
			struct Point { double x, y, w; };
			std::vector<Point> d(degree + 1);
			const int steps = n > 2000 ? 2 : degree == 1 ? 1 : 12;
			for (int k = degree; k < n; k++)
			{
				if (!(knots[k + 1] > knots[k]))
					continue;
				for (int i = out.empty() ? 0 : 1; i <= steps; i++)
				{
					const double t = knots[k] + (knots[k + 1] - knots[k]) * i / steps;
					for (int j = 0; j <= degree; j++)
					{
						const int at = j + k - degree;
						const double w = (int)weights.size() == n ? weights[at] : 1.0;
						d[j] = { control[at].x * w, control[at].y * w, w };
					}
					for (int r = 1; r <= degree; r++)
						for (int j = degree; j >= r; j--)
						{
							const double low = knots[j + k - degree], span = knots[j + 1 + k - r] - low, a = span > 0.0 ? (t - low) / span : 0.0;
							d[j] = { d[j - 1].x + (d[j].x - d[j - 1].x) * a, d[j - 1].y + (d[j].y - d[j - 1].y) * a, d[j - 1].w + (d[j].w - d[j - 1].w) * a };
						}
					const double w = d[degree].w != 0.0 ? d[degree].w : 1.0;
					out.push_back(m.apply({ d[degree].x / w, d[degree].y / w }));
				}
			}
		}

		void add(std::vector<Contour>&& contours, uint32_t stroke, uint32_t fill, bool dashed, double width = 0.0)
		{
			std::erase_if(contours, [](const Contour& c) { return c.points.size() < 2; });
			if (contours.empty())
				return;
			for (const Contour& c : contours)
				_points += c.points.size();
			if (_points > max_points || _drawing.items.size() >= max_items)
			{
				_too_complex = true;
				return;
			}
			Item item;
			Path& p = item.path;
			p.contours = std::move(contours);
			p.even_odd = true;
			p.stroke = stroke, p.width = width, p.dashed = dashed;
			if (fill & 0xFF)
				p.fill.kind = Paint::Kind::Solid, p.fill.color = fill;
			_drawing.items.push_back(std::move(item));
		}

		// The boundary of a hatch: its groups are read in order
		static std::vector<Contour> hatch(const Entity& e, const Matrix& m)
		{
			std::vector<Contour> out;
			const Group* g = e.begin();
			while (g != e.end() && g->code != 91)
				g++;
			if (g == e.end())
				return out;
			// the value of the next group with this code, which must come before any of the other paths
			auto next = [&](int code) {
				while (g != e.end() && g->code != code && g->code != 92 && g->code != 75)
					g++;
				return g != e.end() && g->code == code ? (g++)->number() : 0.0;
			};
			auto has = [&](int code) { return g != e.end() && g->code == code; };
			g++;
			while (g != e.end() && g->code != 75)
			{
				if (g->code != 92)
				{
					g++;
					continue;
				}
				const int flags = (g++)->integer();
				Contour c;
				if (flags & 2)
				{
					next(72);
					const bool closed = next(73) != 0.0;
					const int n = (int)next(93);
					std::vector<Corner> corners;
					for (int i = 0; i < n && g != e.end() && g->code != 92 && g->code != 75; i++)
					{
						Corner one;
						one.p.x = next(10), one.p.y = next(20);
						if (has(42))
							one.bulge = (g++)->number();
						corners.push_back(one);
					}
					c = polyline(corners, closed, m);
				}
				else
				{
					const int n = (int)next(93);
					for (int i = 0; i < n && g != e.end() && g->code != 92 && g->code != 75; i++)
					{
						const int type = (int)next(72);
						if (type == 1)
						{
							Vec a, b;
							a.x = next(10), a.y = next(20), b.x = next(11), b.y = next(21);
							c.points.push_back(m.apply(a)), c.points.push_back(m.apply(b));
						}
						else if (type == 2 || type == 3)
						{
							Vec center, u;
							center.x = next(10), center.y = next(20);
							double ratio = 1.0;
							if (type == 3)
								u.x = next(11), u.y = next(21), ratio = next(40);
							else
								u.x = next(40);
							const double from = next(50) * pi / 180.0, to = next(51) * pi / 180.0;
							const double sign = next(73) != 0.0 ? 1.0 : -1.0;	// the angles of an indirect arc are counted clockwise
							arc(c.points, m, center, u, { -u.y * ratio, u.x * ratio }, from * sign, to * sign);
						}
						else if (type == 4)
						{
							const int degree = (int)next(94);
							next(73), next(74);
							const int knot_count = (int)next(95), control_count = (int)next(96);
							std::vector<double> knots, weights;
							std::vector<Vec> control;
							for (int k = 0; k < knot_count && g != e.end() && g->code != 92; k++)
								knots.push_back(next(40));
							for (int k = 0; k < control_count && g != e.end() && g->code != 92; k++)
							{
								Vec p;
								p.x = next(10), p.y = next(20);
								control.push_back(p);
								if (has(42))
									weights.push_back((g++)->number());
							}
							std::vector<Vec> points;
							spline(points, m, degree, knots, control, weights);
							c.points.insert(c.points.end(), points.begin(), points.end());
						}
						else
							break;
					}
				}
				c.closed = true;
				if (c.points.size() > 2)
					out.push_back(std::move(c));
			}
			return out;
		}

		// ---- Texts ----

		static void append_utf8(std::string& out, unsigned c)
		{
			if (c < 0x80) out += (char)c;
			else if (c < 0x800) out += (char)(0xC0 | c >> 6), out += (char)(0x80 | (c & 0x3F));
			else out += (char)(0xE0 | c >> 12), out += (char)(0x80 | (c >> 6 & 0x3F)), out += (char)(0x80 | (c & 0x3F));
		}

		// Without the codes of the format; the lines are separated by \n
		static std::string plain(const std::string& s, bool multiline)
		{
			std::string out;
			for (size_t i = 0; i < s.size(); i++)
			{
				const char c = s[i], n = i + 1 < s.size() ? s[i + 1] : 0;
				if (c == '%' && n == '%' && i + 2 < s.size())
				{
					const char k = (char)std::tolower((unsigned char)s[i + 2]);
					if (k == 'd') append_utf8(out, 0xB0);
					else if (k == 'p') append_utf8(out, 0xB1);
					else if (k == 'c') append_utf8(out, 0xD8);
					else if (k == '%') out += '%';
					i += 2;
				}
				else if (c == '\\' && n == 'U' && i + 6 < s.size() && s[i + 2] == '+')
				{
					append_utf8(out, (unsigned)std::strtoul(s.substr(i + 3, 4).c_str(), nullptr, 16));
					i += 6;
				}
				else if (!multiline)
					out += c;
				else if (c == '\\' && n)
				{
					if (n == 'P') out += '\n', i++;
					else if (n == '~') out += ' ', i++;
					else if (n == '\\' || n == '{' || n == '}') out += n, i++;
					else if (std::string("LlOoKk").find(n) != std::string::npos) i++;
					else if (n == 'S')
					{
						// stacked fraction
						const size_t end = std::min(s.find(';', i), s.size());
						for (size_t k = i + 2; k < end; k++)
							out += s[k] == '^' || s[k] == '#' ? '/' : s[k];
						i = end;
					}
					else
						i = std::min(s.find(';', i), s.size());		// font, height, colour...
				}
				else if (c != '{' && c != '}')
					out += c;
			}
			return out;
		}

		void label(const std::string& text, const Matrix& m, Vec at, double size, double angle, int anchor, uint32_t color)
		{
			if (_drawing.items.size() >= max_items)
			{
				_too_complex = true;
				return;
			}
			const Vec u{ m.a * std::cos(angle) + m.c * std::sin(angle), m.b * std::cos(angle) + m.d * std::sin(angle) };
			Item item;
			item.is_label = true;
			item.label.text = text;
			item.label.position = m.apply(at);
			item.label.size = size * 1.4 * m.scale();			// the height of a DXF is that of a capital letter
			item.label.angle = std::atan2(u.y, u.x) * 180.0 / pi;
			item.label.anchor = anchor;
			item.label.color = color;
			_drawing.items.push_back(std::move(item));
		}

		void texts(const Entity& e, const Matrix& m, uint32_t color)
		{
			const double size = e.number(40);
			if (e.type() != "MTEXT")
			{
				const int h = e.integer(72), v = e.integer(e.type() == "TEXT" ? 73 : 74);
				const bool second = (h != 0 || v != 0) && e.find(11);
				Vec at = e.point(second && h != 3 && h != 5 ? 11 : 10);
				const double angle = e.number(50) * pi / 180.0;
				const double down = h == 4 || v == 2 ? 0.5 : v == 3 ? 1.0 : 0.0;
				at.x += std::sin(angle) * size * down, at.y -= std::cos(angle) * size * down;
				label(plain(e.text(1), false), m, at, size, angle, h == 1 || h == 4 ? 1 : h == 2 ? 2 : 0, color);
				return;
			}
			std::string text;
			for (const Group& g : e)
				if (g.code == 3 || g.code == 1)
					text += g.value;
			text = plain(text, true);
			const int attachment = std::clamp(e.integer(71, 1), 1, 9) - 1;
			double angle = e.number(50) * pi / 180.0;
			if (e.find(11))
				angle = std::atan2(e.number(21), e.number(11));
			const int lines = (int)std::count(text.begin(), text.end(), '\n') + 1;
			const double step = size * 5.0 / 3.0 * e.number(44, 1.0), height = size + step * (lines - 1);
			double y = -size + height * (attachment / 3) * 0.5;		// of the base line of the first line
			const Vec at = e.point(10);
			for (size_t from = 0; from <= text.size(); y -= step)
			{
				const size_t end = std::min(text.find('\n', from), text.size());
				if (end > from)
					label(text.substr(from, end - from), m, { at.x - y * std::sin(angle), at.y + y * std::cos(angle) }, size, angle, attachment % 3, color);
				from = end + 1;
			}
		}

		// ---- Entities ----

		// `i` moves over the entities that belong to this one
		void entity(const std::vector<Entity>& list, size_t& i, const Matrix& space, const Style& outer, int depth)
		{
			const Entity& e = list[i];
			const std::string& type = e.type();
			if (_too_complex)
				return;
			// an entity of the layer 0 in a block is on the layer of its insertion
			std::string name = e.text(8);
			if (name.empty() || (name == "0" && depth > 0))
				name = outer.layer;
			const auto it = _layers.find(name);
			const Layer layer = it == _layers.end() ? Layer{} : it->second;
			const bool hidden = !layer.visible || e.integer(60) != 0 || (depth == 0 && e.integer(67) == 1);

			Style style{ layer.color, layer.dashed, name };
			const int index = e.integer(62, by_layer);
			if (e.find(420))
				style.color = true_color(e.integer(420));
			else if (index == by_block)
				style.color = outer.color;
			else if (index != by_layer)
				style.color = index_color(index);
			const std::string line_type = e.text(6);
			if (line_type == "BYBLOCK" || line_type == "ByBlock")
				style.dashed = outer.dashed;
			else if (!line_type.empty() && line_type != "BYLAYER" && line_type != "ByLayer")
				style.dashed = is_dashed(line_type);

			if (type == "POLYLINE")
			{
				// its points are the entities up to SEQEND
				std::vector<Corner> corners;
				const int flags = e.integer(70);
				for (i++; i < list.size() && list[i].type() == "VERTEX"; i++)
					if ((list[i].integer(70) & 16) == 0)					// 16: control point of a spline, which is not on it
						corners.push_back({ list[i].point(10), list[i].number(42) });
				if (i >= list.size() || list[i].type() != "SEQEND")
					i--;
				if (!hidden && (flags & (16 | 64)) == 0)					// no mesh
					add({ polyline(corners, (flags & 1) != 0, seen(e, space)) }, style.color, 0, style.dashed, constant_width(e, space));
				return;
			}
			if (hidden)
				return;
			const Matrix m = seen(e, space);
			if (type == "LINE")
				add({ { { space.apply(e.point(10)), space.apply(e.point(11)) }, false } }, style.color, 0, style.dashed);
			else if (type == "LWPOLYLINE")
			{
				std::vector<Corner> corners;
				for (const Group& g : e)
					if (g.code == 10) corners.push_back({ { g.number(), 0.0 }, 0.0 });
					else if (g.code == 20 && !corners.empty()) corners.back().p.y = g.number();
					else if (g.code == 42 && !corners.empty()) corners.back().bulge = g.number();
				add({ polyline(corners, (e.integer(70) & 1) != 0, m) }, style.color, 0, style.dashed, constant_width(e, space));
			}
			else if (type == "CIRCLE" || type == "ARC")
			{
				const double r = e.number(40), from = type == "ARC" ? e.number(50) * pi / 180.0 : 0.0;
				double to = type == "ARC" ? e.number(51) * pi / 180.0 : 2.0 * pi;
				while (to <= from + 1e-9)
					to += 2.0 * pi;
				Contour c;
				c.closed = type == "CIRCLE";
				arc(c.points, m, e.point(10), { r, 0.0 }, { 0.0, r }, from, to);
				if (c.closed)
					c.points.pop_back();
				add({ std::move(c) }, style.color, 0, style.dashed);
			}
			else if (type == "ELLIPSE")
			{
				// its points are in the space of the drawing: no mirror, but the other way round
				const Vec u = e.point(11);
				const double ratio = e.number(40, 1.0) * (e.number(230, 1.0) < 0.0 ? -1.0 : 1.0), from = e.number(41);
				double to = e.number(42, 2.0 * pi);
				while (to <= from + 1e-9)
					to += 2.0 * pi;
				Contour c;
				c.closed = to - from > 2.0 * pi - 1e-6;
				arc(c.points, space, e.point(10), u, { -u.y * ratio, u.x * ratio }, from, to);
				if (c.closed)
					c.points.pop_back();
				add({ std::move(c) }, style.color, 0, style.dashed);
			}
			else if (type == "SPLINE")
			{
				std::vector<double> knots, weights;
				std::vector<Vec> control, fit;
				for (const Group& g : e)
					if (g.code == 40) knots.push_back(g.number());
					else if (g.code == 41) weights.push_back(g.number());
					else if (g.code == 10) control.push_back({ g.number(), 0.0 });
					else if (g.code == 20 && !control.empty()) control.back().y = g.number();
					else if (g.code == 11) fit.push_back({ g.number(), 0.0 });
					else if (g.code == 21 && !fit.empty()) fit.back().y = g.number();
				Contour c;
				spline(c.points, space, e.integer(71, 3), knots, control.empty() ? fit : control, weights);
				add({ std::move(c) }, style.color, 0, style.dashed);
			}
			else if (type == "SOLID" || type == "TRACE" || type == "3DFACE")
			{
				const bool face = type == "3DFACE";
				const Matrix& used = face ? space : m;
				const Vec a = used.apply(e.point(10)), b = used.apply(e.point(11)), c = used.apply(e.point(12)), d = used.apply(e.find(13) ? e.point(13) : e.point(12));
				// the last two corners of a solid are crossed
				add({ { face ? std::vector<Vec>{ a, b, c, d } : std::vector<Vec>{ a, b, d, c }, true } }, face ? style.color : 0, face ? 0 : style.color, false);
			}
			else if (type == "HATCH")
			{
				// lines of a pattern: shown as a veil
				const bool solid = e.integer(70) != 0;
				add(hatch(e, m), 0, solid ? style.color : (style.color & 0xFFFFFF00) | 0x40, false);
			}
			else if (type == "TEXT" || type == "MTEXT" || type == "ATTRIB")
			{
				if (type != "ATTRIB" || (e.integer(70) & 1) == 0)
					texts(e, type == "MTEXT" ? space : m, style.color);
			}
			else if (type == "LEADER")
			{
				Contour c;
				for (const Group& g : e)
					if (g.code == 10) c.points.push_back({ g.number(), 0.0 });
					else if (g.code == 20 && !c.points.empty()) c.points.back().y = g.number();
				for (Vec& p : c.points)
					p = space.apply(p);
				add({ std::move(c) }, style.color, 0, style.dashed);
			}
			else if (type == "INSERT" || type == "DIMENSION")
			{
				const auto found = _blocks.find(e.text(2));
				if (found == _blocks.end() || depth >= max_depth)
					return;
				const Block& b = found->second;
				const bool insert = type == "INSERT";
				const int columns = insert ? std::clamp(e.integer(70, 1), 1, 1000) : 1, rows = insert ? std::clamp(e.integer(71, 1), 1, 1000) : 1;
				const double a = insert ? e.number(50) * pi / 180.0 : 0.0;
				const Vec at = insert ? e.point(10) : Vec{};
				const Matrix place = Matrix{ 1.0, 0.0, 0.0, 1.0, at.x, at.y } * Matrix{ std::cos(a), std::sin(a), -std::sin(a), std::cos(a), 0.0, 0.0 };
				const Matrix size = insert ? Matrix{ e.number(41, 1.0), 0.0, 0.0, e.number(42, 1.0), 0.0, 0.0 } : Matrix{};
				for (int row = 0; row < rows; row++)
					for (int column = 0; column < columns; column++)
					{
						// blocks inside blocks multiply each other: their number is watched
						if (++_inserts > max_items)
							_too_complex = true;
						if (_too_complex)
							return;
						const Matrix cell{ 1.0, 0.0, 0.0, 1.0, column * e.number(44), row * e.number(45) };
						const Matrix inner = (insert ? m : space) * place * cell * size * Matrix{ 1.0, 0.0, 0.0, 1.0, -b.base.x, -b.base.y };
						for (size_t k = 0; k < b.entities.size(); k++)
							entity(b.entities, k, inner, style, depth + 1);
					}
			}
		}

		static double constant_width(const Entity& e, const Matrix& m)
		{
			const double w = e.type() == "LWPOLYLINE" ? e.number(43) : e.number(40) == e.number(41) ? e.number(40) : 0.0;
			return std::max(w, 0.0) * m.scale();
		}

		Drawing& _drawing;
		std::vector<Group> _groups;
		std::map<std::string, Layer> _layers;
		std::map<std::string, Block> _blocks;
		std::vector<Entity> _entities;
		size_t _points = 0, _inserts = 0;
		bool _too_complex = false;
	};

	bool read_dxf(const std::string& text, Drawing& drawing, std::string& error)
	{
		return DxfReader(drawing).read(to_utf8(text), error);
	}
}
