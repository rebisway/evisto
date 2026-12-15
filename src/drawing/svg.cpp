// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// SVG reader. Read: groups, use, symbols, nested svg, paths and basic shapes, texts, transforms, colours (attributes, style,
// simple style sheets), opacities, gradients. Ignored: clips, masks, filters, patterns (grey), embedded images, animations.

#include "drawing/drawing.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

namespace drawing
{
	static constexpr double pi = 3.14159265358979323846;
	static constexpr int max_depth = 64;

	// ---- XML ----

	struct Node
	{
		std::string tag;							// without prefix; empty = a piece of text
		std::string text;
		std::map<std::string, std::string> attributes;
		std::vector<Node> children;
		std::string attribute(const char* name) const
		{
			const auto it = attributes.find(name);
			return it == attributes.end() ? std::string() : it->second;
		}
	};

	// Text with its XML entities replaced
	static std::string decoded(const std::string& s)
	{
		std::string out;
		for (size_t i = 0; i < s.size(); i++)
		{
			const size_t end = s[i] == '&' ? s.find(';', i) : std::string::npos;
			if (end == std::string::npos || end - i > 10)
			{
				out += s[i];
				continue;
			}
			const std::string name = s.substr(i + 1, end - i - 1);
			if (name == "lt") out += '<';
			else if (name == "gt") out += '>';
			else if (name == "amp") out += '&';
			else if (name == "quot") out += '"';
			else if (name == "apos") out += '\'';
			else if (name.size() > 1 && name[0] == '#')
			{
				const bool hex = name[1] == 'x' || name[1] == 'X';
				const unsigned long c = std::strtoul(name.c_str() + (hex ? 2 : 1), nullptr, hex ? 16 : 10);
				if (c < 0x80) out += (char)c;
				else if (c < 0x800) out += (char)(0xC0 | c >> 6), out += (char)(0x80 | (c & 0x3F));
				else if (c < 0x10000) out += (char)(0xE0 | c >> 12), out += (char)(0x80 | (c >> 6 & 0x3F)), out += (char)(0x80 | (c & 0x3F));
				else if (c < 0x110000) out += (char)(0xF0 | c >> 18), out += (char)(0x80 | (c >> 12 & 0x3F)), out += (char)(0x80 | (c >> 6 & 0x3F)), out += (char)(0x80 | (c & 0x3F));
			}
			i = end;
		}
		return out;
	}

	static std::string without_prefix(const std::string& name)
	{
		const size_t colon = name.find(':');
		return colon == std::string::npos ? name : name.substr(colon + 1);
	}

	// The elements of a document under `root`; unknown declarations are skipped, no external file is ever read
	static bool parse_xml(const std::string& s, Node& root, std::string& error)
	{
		std::vector<Node*> stack{ &root };			// a node does not move while it is on the stack: only the last one grows
		auto space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
		auto skip_to = [&](size_t from, const char* mark) {
			const size_t at = s.find(mark, from);
			return at == std::string::npos ? s.size() : at + std::strlen(mark);
		};
		auto add_text = [&](std::string text) {
			if (text.empty() || stack.size() < 2)
				return;
			Node n;
			n.text = std::move(text);
			stack.back()->children.push_back(std::move(n));
		};
		size_t i = 0, count = 0;
		while (i < s.size())
		{
			if (s[i] != '<')
			{
				const size_t end = std::min(s.find('<', i), s.size());
				add_text(decoded(s.substr(i, end - i)));
				i = end;
			}
			else if (s.compare(i, 4, "<!--") == 0)
				i = skip_to(i + 4, "-->");
			else if (s.compare(i, 9, "<![CDATA[") == 0)
			{
				const size_t end = skip_to(i + 9, "]]>");
				add_text(s.substr(i + 9, end >= i + 12 ? end - i - 12 : 0));
				i = end;
			}
			else if (s.compare(i, 2, "<?") == 0)
				i = skip_to(i, "?>");
			else if (s.compare(i, 2, "<!") == 0)
			{
				// a DOCTYPE may hold declarations between brackets
				const size_t bracket = s.find('[', i), end = s.find('>', i);
				i = bracket < end ? skip_to(skip_to(bracket, "]"), ">") : skip_to(i, ">");
			}
			else if (s.compare(i, 2, "</") == 0)
			{
				if (stack.size() > 1)
					stack.pop_back();
				i = skip_to(i, ">");
			}
			else
			{
				size_t p = i + 1;
				while (p < s.size() && !space(s[p]) && s[p] != '>' && s[p] != '/')
					p++;
				Node n;
				n.tag = without_prefix(s.substr(i + 1, p - i - 1));
				bool empty = false;
				while (p < s.size() && s[p] != '>')
				{
					if (s[p] == '/')
						empty = true, p++;
					else if (space(s[p]))
						p++;
					else
					{
						const size_t start = p;
						while (p < s.size() && s[p] != '=' && s[p] != '>' && s[p] != '/' && !space(s[p]))
							p++;
						std::string name = s.substr(start, p - start);
						while (p < s.size() && space(s[p]))
							p++;
						if (p >= s.size() || s[p] != '=')
							continue;
						p++;
						while (p < s.size() && space(s[p]))
							p++;
						if (p >= s.size() || (s[p] != '"' && s[p] != '\''))
							return error = "invalid XML", false;
						const size_t end = s.find(s[p], p + 1);
						if (end == std::string::npos)
							return error = "invalid XML", false;
						if (name == "xlink:href")
							name = "href";
						n.attributes.emplace(std::move(name), decoded(s.substr(p + 1, end - p - 1)));
						p = end + 1;
					}
				}
				if (n.tag.empty() || ++count > max_items * 4)
					return error = n.tag.empty() ? "invalid XML" : "the drawing is too complex", false;
				stack.back()->children.push_back(std::move(n));
				if (!empty)
				{
					if (stack.size() > 1000)
						return error = "invalid XML: too many levels", false;
					stack.push_back(&stack.back()->children.back());
				}
				i = p + 1;
			}
		}
		return true;
	}

	// ---- Values ----

	static std::string trimmed(const std::string& s)
	{
		const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
		return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
	}

	static std::string lower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return s;
	}

	// Next number of a list; false at the end or on another sign
	static bool next_number(const char*& p, double& value)
	{
		while (*p == ' ' || *p == ',' || *p == '\t' || *p == '\n' || *p == '\r')
			p++;
		// strtod would also take "inf", "nan" and hexadecimal numbers
		if (!(*p == '+' || *p == '-' || *p == '.' || (*p >= '0' && *p <= '9')))
			return false;
		char* end = nullptr;
		value = std::strtod(p, &end);
		if (end == p)
			return false;
		p = end;
		return true;
	}

	static std::vector<double> numbers(const std::string& s)
	{
		std::vector<double> out;
		const char* p = s.c_str();
		for (double v; next_number(p, v);)
			out.push_back(v);
		return out;
	}

	// Length in pixels; `whole` is what 100 % stands for, `em` the size of the font
	static double length(const std::string& s, double whole, double em, double fallback = 0.0)
	{
		const char* p = s.c_str();
		double v;
		if (!next_number(p, v))
			return fallback;
		const std::string unit = lower(trimmed(p));
		if (unit == "%") return v * whole / 100.0;
		if (unit == "mm") return v * 96.0 / 25.4;
		if (unit == "cm") return v * 96.0 / 2.54;
		if (unit == "in") return v * 96.0;
		if (unit == "pt") return v * 96.0 / 72.0;
		if (unit == "pc") return v * 16.0;
		if (unit == "em" || unit == "rem") return v * em;
		if (unit == "ex") return v * em * 0.5;
		return v;
	}

	// The "transform" attribute: a list of operations, combined from left to right
	static Matrix transform(const std::string& s)
	{
		Matrix m;
		for (size_t i = 0; i < s.size();)
		{
			const size_t open = s.find('(', i), close = s.find(')', i);
			if (open == std::string::npos || close == std::string::npos || close < open)
				break;
			std::string name = s.substr(i, open - i);
			name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return !std::isalpha((unsigned char)c); }), name.end());
			const std::vector<double> v = numbers(s.substr(open + 1, close - open - 1));
			auto at = [&](size_t k, double fallback) { return k < v.size() ? v[k] : fallback; };
			Matrix t;
			if (name == "matrix" && v.size() >= 6)
				t = { v[0], v[1], v[2], v[3], v[4], v[5] };
			else if (name == "translate")
				t.e = at(0, 0.0), t.f = at(1, 0.0);
			else if (name == "scale")
				t.a = at(0, 1.0), t.d = at(1, t.a);
			else if (name == "rotate")
			{
				const double a = at(0, 0.0) * pi / 180.0, c = std::cos(a), n = std::sin(a), x = at(1, 0.0), y = at(2, 0.0);
				t = { c, n, -n, c, x - c * x + n * y, y - n * x - c * y };
			}
			else if (name == "skewX")
				t.c = std::tan(at(0, 0.0) * pi / 180.0);
			else if (name == "skewY")
				t.b = std::tan(at(0, 0.0) * pi / 180.0);
			m = m * t;
			i = close + 1;
		}
		return m;
	}

	// The colours of SVG that have a name
	static const std::map<std::string, uint32_t>& color_names()
	{
		static const std::map<std::string, uint32_t> names = [] {
			std::map<std::string, uint32_t> m;
			std::istringstream in(
				"aliceblue f0f8ff antiquewhite faebd7 aqua 00ffff aquamarine 7fffd4 azure f0ffff beige f5f5dc bisque ffe4c4 black 000000 "
				"blanchedalmond ffebcd blue 0000ff blueviolet 8a2be2 brown a52a2a burlywood deb887 cadetblue 5f9ea0 chartreuse 7fff00 "
				"chocolate d2691e coral ff7f50 cornflowerblue 6495ed cornsilk fff8dc crimson dc143c cyan 00ffff darkblue 00008b "
				"darkcyan 008b8b darkgoldenrod b8860b darkgray a9a9a9 darkgreen 006400 darkgrey a9a9a9 darkkhaki bdb76b "
				"darkmagenta 8b008b darkolivegreen 556b2f darkorange ff8c00 darkorchid 9932cc darkred 8b0000 darksalmon e9967a "
				"darkseagreen 8fbc8f darkslateblue 483d8b darkslategray 2f4f4f darkslategrey 2f4f4f darkturquoise 00ced1 "
				"darkviolet 9400d3 deeppink ff1493 deepskyblue 00bfff dimgray 696969 dimgrey 696969 dodgerblue 1e90ff "
				"firebrick b22222 floralwhite fffaf0 forestgreen 228b22 fuchsia ff00ff gainsboro dcdcdc ghostwhite f8f8ff gold ffd700 "
				"goldenrod daa520 gray 808080 green 008000 greenyellow adff2f grey 808080 honeydew f0fff0 hotpink ff69b4 "
				"indianred cd5c5c indigo 4b0082 ivory fffff0 khaki f0e68c lavender e6e6fa lavenderblush fff0f5 lawngreen 7cfc00 "
				"lemonchiffon fffacd lightblue add8e6 lightcoral f08080 lightcyan e0ffff lightgoldenrodyellow fafad2 lightgray d3d3d3 "
				"lightgreen 90ee90 lightgrey d3d3d3 lightpink ffb6c1 lightsalmon ffa07a lightseagreen 20b2aa lightskyblue 87cefa "
				"lightslategray 778899 lightslategrey 778899 lightsteelblue b0c4de lightyellow ffffe0 lime 00ff00 limegreen 32cd32 "
				"linen faf0e6 magenta ff00ff maroon 800000 mediumaquamarine 66cdaa mediumblue 0000cd mediumorchid ba55d3 "
				"mediumpurple 9370db mediumseagreen 3cb371 mediumslateblue 7b68ee mediumspringgreen 00fa9a mediumturquoise 48d1cc "
				"mediumvioletred c71585 midnightblue 191970 mintcream f5fffa mistyrose ffe4e1 moccasin ffe4b5 navajowhite ffdead "
				"navy 000080 oldlace fdf5e6 olive 808000 olivedrab 6b8e23 orange ffa500 orangered ff4500 orchid da70d6 "
				"palegoldenrod eee8aa palegreen 98fb98 paleturquoise afeeee palevioletred db7093 papayawhip ffefd5 peachpuff ffdab9 "
				"peru cd853f pink ffc0cb plum dda0dd powderblue b0e0e6 purple 800080 rebeccapurple 663399 red ff0000 rosybrown bc8f8f "
				"royalblue 4169e1 saddlebrown 8b4513 salmon fa8072 sandybrown f4a460 seagreen 2e8b57 seashell fff5ee sienna a0522d "
				"silver c0c0c0 skyblue 87ceeb slateblue 6a5acd slategray 708090 slategrey 708090 snow fffafa springgreen 00ff7f "
				"steelblue 4682b4 tan d2b48c teal 008080 thistle d8bfd8 tomato ff6347 turquoise 40e0d0 violet ee82ee wheat f5deb3 "
				"white ffffff whitesmoke f5f5f5 yellow ffff00 yellowgreen 9acd32");
			for (std::string name, value; in >> name >> value;)
				m[name] = (uint32_t)std::strtoul(value.c_str(), nullptr, 16) << 8 | 0xFF;
			return m;
		}();
		return names;
	}

	// Colour as 0xRRGGBBAA; false when the text is no colour
	static bool parse_color(const std::string& text, uint32_t& out)
	{
		const std::string s = lower(trimmed(text));
		if (s.empty())
			return false;
		if (s[0] == '#')
		{
			const std::string h = s.substr(1);
			if (h.empty() || h.find_first_not_of("0123456789abcdef") != std::string::npos)
				return false;
			const uint32_t v = (uint32_t)std::strtoul(h.c_str(), nullptr, 16);
			auto twice = [](uint32_t n) { return (n & 15) * 17; };
			if (h.size() == 3) return out = twice(v >> 8) << 24 | twice(v >> 4) << 16 | twice(v) << 8 | 0xFF, true;
			if (h.size() == 4) return out = twice(v >> 12) << 24 | twice(v >> 8) << 16 | twice(v >> 4) << 8 | twice(v), true;
			if (h.size() == 6) return out = v << 8 | 0xFF, true;
			if (h.size() == 8) return out = v, true;
			return false;
		}
		if (s == "transparent")
			return out = 0, true;
		const size_t open = s.find('(');
		if (open != std::string::npos && (s.compare(0, 3, "rgb") == 0 || s.compare(0, 3, "hsl") == 0))
		{
			double v[4] = { 0.0, 0.0, 0.0, 1.0 };
			bool percent[4] = {};
			const char* p = s.c_str() + open + 1;
			int n = 0;
			for (; n < 4; n++)
			{
				while (*p == '/' || *p == ' ')
					p++;
				if (!next_number(p, v[n]))
					break;
				if (std::strncmp(p, "deg", 3) == 0)
					p += 3;
				if (*p == '%')
					percent[n] = true, p++;
			}
			if (n < 3)
				return false;
			double rgb[3];
			if (s[0] == 'r')
				for (int k = 0; k < 3; k++)
					rgb[k] = percent[k] ? v[k] / 100.0 : v[k] / 255.0;
			else
			{
				const double h = std::fmod(std::fmod(v[0], 360.0) + 360.0, 360.0) / 30.0, sat = v[1] / 100.0, l = v[2] / 100.0, a = sat * std::min(l, 1.0 - l);
				for (int k = 0; k < 3; k++)
				{
					const double t = std::fmod((k == 0 ? 0.0 : k == 1 ? 8.0 : 4.0) + h, 12.0);
					rgb[k] = l - a * std::max(-1.0, std::min({ t - 3.0, 9.0 - t, 1.0 }));
				}
			}
			const double alpha = percent[3] ? v[3] / 100.0 : v[3];
			auto byte = [](double x) { return (uint32_t)std::lround(std::clamp(x, 0.0, 1.0) * 255.0); };
			return out = byte(rgb[0]) << 24 | byte(rgb[1]) << 16 | byte(rgb[2]) << 8 | byte(alpha), true;
		}
		const auto it = color_names().find(s);
		return it == color_names().end() ? false : (out = it->second, true);
	}

	static uint32_t faded(uint32_t color, double opacity)
	{
		return (color & 0xFFFFFF00) | (uint32_t)std::lround((color & 0xFF) * std::clamp(opacity, 0.0, 1.0));
	}

	// ---- Reader ----

	class SvgReader
	{
	public:
		explicit SvgReader(Drawing& drawing) : _drawing(drawing) {}

		bool read(const Node& root, std::string& error)
		{
			const Node* svg = nullptr;
			for (const Node& n : root.children)
				if (n.tag == "svg")
					svg = &n;
			if (!svg)
				return error = "no <svg> element", false;
			index(*svg, 0);
			const std::vector<double> box = numbers(svg->attribute("viewBox"));
			if (box.size() == 4 && box[2] > 0.0 && box[3] > 0.0)
				_width = box[2], _height = box[3];
			else
				_width = length(svg->attribute("width"), 0.0, 16.0, 1000.0), _height = length(svg->attribute("height"), 0.0, 16.0, 1000.0);
			_tolerance = std::max(std::max(_width, _height), 1e-6) * 2e-5;
			State state;
			apply_style(*svg, state);
			for (const Node& n : svg->children)
				element(n, state, 0);
			if (_too_complex)
				return error = "the drawing is too complex", false;
			return true;
		}

	private:
		// What an element inherits
		struct State
		{
			Matrix matrix;
			std::string fill = "black", stroke = "none", color = "black";
			double stroke_width = 1.0, opacity = 1.0, fill_opacity = 1.0, stroke_opacity = 1.0, font_size = 16.0;
			bool even_odd = false, dashed = false, visible = true;
			int anchor = 0;
		};

		// A selector of one element: tag, classes and id; what is before it (its ancestors) is not checked
		struct Rule
		{
			std::string tag, id;
			std::vector<std::string> classes;
			std::map<std::string, std::string> values;
			int weight = 0;
		};

		static std::map<std::string, std::string> declarations(const std::string& s)
		{
			std::map<std::string, std::string> out;
			std::istringstream in(s);
			for (std::string one; std::getline(in, one, ';');)
			{
				const size_t colon = one.find(':');
				if (colon == std::string::npos)
					continue;
				std::string value = trimmed(one.substr(colon + 1));
				if (const size_t mark = value.find('!'); mark != std::string::npos)
					value = trimmed(value.substr(0, mark));
				out[lower(trimmed(one.substr(0, colon)))] = value;
			}
			return out;
		}

		void read_style_sheet(std::string css)
		{
			for (size_t a; (a = css.find("/*")) != std::string::npos;)
			{
				const size_t b = css.find("*/", a + 2);
				css.erase(a, b == std::string::npos ? std::string::npos : b + 2 - a);
			}
			for (size_t i = 0; i < css.size();)
			{
				const size_t open = css.find('{', i), close = css.find('}', i);
				if (open == std::string::npos || close == std::string::npos)
					break;
				if (close < open)
				{
					i = close + 1;								// the end of an @media block
					continue;
				}
				std::string selectors = css.substr(i, open - i);
				if (const size_t end = selectors.rfind(';'); end != std::string::npos)
					selectors = selectors.substr(end + 1);		// after an @import
				if (trimmed(selectors).rfind('@', 0) == 0)
				{
					i = open + 1;								// the rules of @media are read as the others
					continue;
				}
				const auto values = declarations(css.substr(open + 1, close - open - 1));
				std::istringstream in(selectors);
				for (std::string one; std::getline(in, one, ',');)
				{
					one = trimmed(one);
					one = one.substr(one.find_last_of(" >+~") == std::string::npos ? 0 : one.find_last_of(" >+~") + 1);
					if (one.empty() || one.find_first_of(":[") != std::string::npos)
						continue;
					Rule rule;
					rule.values = values;
					for (size_t p = 0; p < one.size();)
					{
						const size_t next = std::min(one.find_first_of(".#", p + 1), one.size());
						const std::string part = one.substr(p, next - p);
						if (part[0] == '.')
							rule.classes.push_back(part.substr(1)), rule.weight += 10;
						else if (part[0] == '#')
							rule.id = part.substr(1), rule.weight += 100;
						else if (part != "*")
							rule.tag = part, rule.weight += 1;
						p = next;
					}
					_rules.push_back(std::move(rule));
				}
				i = close + 1;
			}
		}

		void index(const Node& node, int depth)
		{
			if (depth > 1000)
				return;
			if (const std::string id = node.attribute("id"); !id.empty())
				_ids.emplace(id, &node);
			if (node.tag == "style")
			{
				std::string css;
				for (const Node& n : node.children)
					css += n.text;
				read_style_sheet(css);
			}
			for (const Node& n : node.children)
				index(n, depth + 1);
			if (depth == 0)
				std::stable_sort(_rules.begin(), _rules.end(), [](const Rule& a, const Rule& b) { return a.weight < b.weight; });
		}

		// The properties set on an element: attributes, then style sheets, then its own style
		std::map<std::string, std::string> properties(const Node& node) const
		{
			std::map<std::string, std::string> out = node.attributes;
			if (!_rules.empty())
			{
				const std::string id = node.attribute("id"), classes = " " + node.attribute("class") + " ";
				for (const Rule& r : _rules)
					if ((r.tag.empty() || r.tag == node.tag) && (r.id.empty() || r.id == id)
						&& std::all_of(r.classes.begin(), r.classes.end(), [&](const std::string& c) { return classes.find(" " + c + " ") != std::string::npos; }))
						for (const auto& [k, v] : r.values)
							out[k] = v;
			}
			for (const auto& [k, v] : declarations(node.attribute("style")))
				out[k] = v;
			return out;
		}

		static double ratio(const std::string& s)
		{
			return std::clamp(length(s, 1.0, 1.0, 1.0), 0.0, 1.0);
		}

		// False when the element is not displayed
		bool apply_style(const Node& node, State& s) const
		{
			const auto p = properties(node);
			auto get = [&](const char* name) -> const std::string* {
				const auto it = p.find(name);
				return it == p.end() || it->second == "inherit" ? nullptr : &it->second;
			};
			if (const auto* v = get("display"); v && *v == "none") return false;
			if (const auto* v = get("visibility")) s.visible = *v == "visible";
			if (const auto* v = get("color")) s.color = *v;
			if (const auto* v = get("fill")) s.fill = *v;
			if (const auto* v = get("stroke")) s.stroke = *v;
			if (const auto* v = get("opacity")) s.opacity *= ratio(*v);
			if (const auto* v = get("fill-opacity")) s.fill_opacity = ratio(*v);
			if (const auto* v = get("stroke-opacity")) s.stroke_opacity = ratio(*v);
			if (const auto* v = get("font-size")) s.font_size = length(*v, s.font_size, s.font_size, s.font_size);
			if (const auto* v = get("stroke-width")) s.stroke_width = length(*v, std::hypot(_width, _height) / std::sqrt(2.0), s.font_size, s.stroke_width);
			if (const auto* v = get("fill-rule")) s.even_odd = *v == "evenodd";
			if (const auto* v = get("text-anchor")) s.anchor = *v == "middle" ? 1 : *v == "end" ? 2 : 0;
			if (const auto* v = get("stroke-dasharray"))
			{
				const std::vector<double> dashes = numbers(*v);
				s.dashed = std::any_of(dashes.begin(), dashes.end(), [](double d) { return d > 0.0; });
			}
			if (const auto* v = get("transform")) s.matrix = s.matrix * transform(*v);
			return true;
		}

		// ---- Paints ----

		Paint paint(const std::string& text, const State& s, double opacity, const std::vector<Contour>& contours) const
		{
			Paint out;
			std::string value = trimmed(text);
			if (value.compare(0, 4, "url(") == 0)
			{
				const size_t hash = value.find('#'), close = value.find(')');
				if (hash != std::string::npos && close != std::string::npos && hash < close)
				{
					std::string id = value.substr(hash + 1, close - hash - 1);
					id.erase(std::remove_if(id.begin(), id.end(), [](char c) { return c == '"' || c == '\'' || c == ' '; }), id.end());
					const auto it = _ids.find(id);
					if (it != _ids.end() && gradient(*it->second, s, opacity, contours, out))
						return out;
					if (it != _ids.end() && it->second->tag == "pattern")
					{
						out.kind = Paint::Kind::Solid, out.color = faded(0x808080FF, opacity);
						return out;
					}
				}
				value = close == std::string::npos ? std::string() : trimmed(value.substr(close + 1));
			}
			if (lower(value) == "currentcolor")
				value = s.color;
			uint32_t color = 0;
			if (value.empty() || value == "none" || !parse_color(value, color))
				return out;
			out.color = faded(color, opacity);
			if (out.color & 0xFF)
				out.kind = Paint::Kind::Solid;
			return out;
		}

		// An attribute of a gradient, or of the one it refers to
		std::string gradient_attribute(const Node* node, const char* name) const
		{
			for (int i = 0; node && i < 8; i++)
			{
				if (const auto it = node->attributes.find(name); it != node->attributes.end())
					return it->second;
				node = referred(*node);
			}
			return "";
		}

		const Node* referred(const Node& node) const
		{
			const std::string href = node.attribute("href");
			const auto it = href.size() > 1 && href[0] == '#' ? _ids.find(href.substr(1)) : _ids.end();
			return it == _ids.end() ? nullptr : it->second;
		}

		bool gradient(const Node& node, const State& s, double opacity, const std::vector<Contour>& contours, Paint& out) const
		{
			const bool linear = node.tag == "linearGradient";
			if (!linear && node.tag != "radialGradient")
				return false;
			const Node* source = &node;
			for (int i = 0; source && i < 8; i++)
			{
				if (std::any_of(source->children.begin(), source->children.end(), [](const Node& n) { return n.tag == "stop"; }))
					break;
				source = referred(*source);
			}
			if (!source)
				return false;
			for (const Node& n : source->children)
			{
				if (n.tag != "stop")
					continue;
				const auto p = properties(n);
				auto get = [&](const char* name, const char* fallback) {
					const auto it = p.find(name);
					return it == p.end() ? std::string(fallback) : it->second;
				};
				std::string value = get("stop-color", "black");
				if (lower(value) == "currentcolor")
					value = s.color;
				Stop stop;
				parse_color(value, stop.color);
				stop.color = faded(stop.color, ratio(get("stop-opacity", "1")) * opacity);
				stop.offset = ratio(get("offset", "0"));
				if (!out.stops.empty())
					stop.offset = std::max(stop.offset, out.stops.back().offset);
				out.stops.push_back(stop);
			}
			if (out.stops.empty())
				return false;
			out.set_mean();
			if (out.stops.size() == 1)
			{
				out.kind = Paint::Kind::Solid;
				return true;
			}

			// from the space of the gradient to the drawing
			const bool box_units = gradient_attribute(&node, "gradientUnits") != "userSpaceOnUse";
			Matrix space = s.matrix;
			if (box_units)
			{
				const Matrix inverse = s.matrix.inverse();
				Vec lo{ DBL_MAX, DBL_MAX }, hi{ -DBL_MAX, -DBL_MAX };
				for (const Contour& c : contours)
					for (const Vec& q : c.points)
					{
						const Vec p = inverse.apply(q);
						lo = { std::min(lo.x, p.x), std::min(lo.y, p.y) }, hi = { std::max(hi.x, p.x), std::max(hi.y, p.y) };
					}
				if (!(hi.x > lo.x) || !(hi.y > lo.y))
				{
					out.kind = Paint::Kind::Solid;
					return true;
				}
				space = space * Matrix{ hi.x - lo.x, 0.0, 0.0, hi.y - lo.y, lo.x, lo.y };
			}
			const Matrix inverse = (space * transform(gradient_attribute(&node, "gradientTransform"))).inverse();
			auto value = [&](const char* name, const char* fallback, double whole) {
				const std::string v = gradient_attribute(&node, name);
				return length(v.empty() ? fallback : v, box_units ? 1.0 : whole, 16.0);
			};
			if (linear)
			{
				const Vec p1{ value("x1", "0%", _width), value("y1", "0%", _height) }, p2{ value("x2", "100%", _width), value("y2", "0%", _height) };
				const Vec d{ p2.x - p1.x, p2.y - p1.y };
				const double dd = d.x * d.x + d.y * d.y;
				if (dd <= 0.0)
				{
					out.kind = Paint::Kind::Solid, out.color = out.stops.back().color;
					return true;
				}
				out.to_unit = Matrix{ d.x / dd, 0.0, d.y / dd, 0.0, -(p1.x * d.x + p1.y * d.y) / dd, 0.0 } * inverse;
				out.kind = Paint::Kind::Linear;
			}
			else
			{
				const double cx = value("cx", "50%", _width), cy = value("cy", "50%", _height), r = value("r", "50%", std::hypot(_width, _height) / std::sqrt(2.0));
				if (r <= 0.0)
				{
					out.kind = Paint::Kind::Solid, out.color = out.stops.back().color;
					return true;
				}
				out.to_unit = Matrix{ 1.0 / r, 0.0, 0.0, 1.0 / r, -cx / r, -cy / r } * inverse;
				out.kind = Paint::Kind::Radial;
			}
			return true;
		}

		// ---- Outlines ----

		// Builds contours in the space of the drawing from points of the space of the element
		struct Pen
		{
			const Matrix& matrix;
			double tolerance;
			std::vector<Contour> contours;
			Vec start, current;							// in the space of the element

			void move(const Vec& p)
			{
				contours.emplace_back();
				contours.back().points.push_back(matrix.apply(p));
				start = current = p;
			}
			void begin()
			{
				if (contours.empty() || contours.back().closed)
					move(current);						// after a Z, the path goes on from its start
			}
			void line(const Vec& p)
			{
				begin();
				contours.back().points.push_back(matrix.apply(p));
				current = p;
			}
			void curve(const Vec& p1, const Vec& p2, const Vec& p3)
			{
				begin();
				add_curve(contours.back().points, matrix.apply(current), matrix.apply(p1), matrix.apply(p2), matrix.apply(p3), tolerance);
				current = p3;
			}
			void close()
			{
				if (!contours.empty())
					contours.back().closed = true;
				current = start;
			}
			// Arc of an ellipse around `c` turned by `turn` (radians), from the angle a0 over `sweep`
			void arc(const Vec& c, double rx, double ry, double turn, double a0, double sweep)
			{
				const int n = std::max((int)std::ceil(std::fabs(sweep) / (pi * 0.5) - 1e-9), 1);
				const double step = sweep / n, k = 4.0 / 3.0 * std::tan(step * 0.25), ct = std::cos(turn), st = std::sin(turn);
				auto point = [&](double x, double y) { return Vec{ c.x + x * rx * ct - y * ry * st, c.y + x * rx * st + y * ry * ct }; };
				for (int i = 0; i < n; i++)
				{
					const double a = a0 + i * step, b = a + step, ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b);
					curve(point(ca - k * sa, sa + k * ca), point(cb + k * sb, sb - k * cb), point(cb, sb));
				}
			}
			// The arc of a path (SVG specification, F.6)
			void arc_to(double rx, double ry, double degrees, bool large, bool clockwise, const Vec& p)
			{
				const Vec p0 = current;
				rx = std::fabs(rx), ry = std::fabs(ry);
				if (rx < 1e-12 || ry < 1e-12 || (p0.x == p.x && p0.y == p.y))
					return line(p);
				const double turn = degrees * pi / 180.0, ct = std::cos(turn), st = std::sin(turn);
				const double dx = (p0.x - p.x) * 0.5, dy = (p0.y - p.y) * 0.5, x = ct * dx + st * dy, y = -st * dx + ct * dy;
				const double grow = x * x / (rx * rx) + y * y / (ry * ry);
				if (grow > 1.0)
					rx *= std::sqrt(grow), ry *= std::sqrt(grow);
				const double den = rx * rx * y * y + ry * ry * x * x;
				const double k = (large == clockwise ? -1.0 : 1.0) * std::sqrt(std::max((rx * rx * ry * ry - den) / den, 0.0));
				const double cx = k * rx * y / ry, cy = -k * ry * x / rx;
				const double a0 = std::atan2((y - cy) / ry, (x - cx) / rx), a1 = std::atan2((-y - cy) / ry, (-x - cx) / rx);
				double sweep = a1 - a0;
				if (clockwise && sweep < 0.0) sweep += 2.0 * pi;
				if (!clockwise && sweep > 0.0) sweep -= 2.0 * pi;
				begin();
				arc({ ct * cx - st * cy + (p0.x + p.x) * 0.5, st * cx + ct * cy + (p0.y + p.y) * 0.5 }, rx, ry, turn, a0, sweep);
				current = p;
			}
		};

		static void read_path(const std::string& d, Pen& pen)
		{
			const char* p = d.c_str();
			char command = 0, previous = 0;
			Vec control;								// last control point, for S and T
			auto skip = [&] { while (*p == ' ' || *p == ',' || *p == '\t' || *p == '\n' || *p == '\r') p++; };
			auto flag = [&](bool& v) {
				// one digit, which may touch the next number
				skip();
				if (*p != '0' && *p != '1')
					return false;
				v = *p++ == '1';
				return true;
			};
			for (;;)
			{
				skip();
				if (!*p)
					return;
				if (std::isalpha((unsigned char)*p))
					command = *p++;
				else if (command == 'M') command = 'L';		// more points after a move are lines
				else if (command == 'm') command = 'l';
				else if (command == 'Z' || command == 'z' || !command) return;
				const bool relative = std::islower((unsigned char)command) != 0;
				const Vec o = relative ? pen.current : Vec{};
				const char c = (char)std::toupper((unsigned char)command);
				double v[6];
				auto read = [&](int n) {
					for (int i = 0; i < n; i++)
						if (!next_number(p, v[i]))
							return false;
					return true;
				};
				const Vec at = pen.current;
				switch (c)
				{
				case 'M': if (!read(2)) return; pen.move({ o.x + v[0], o.y + v[1] }); break;
				case 'L': if (!read(2)) return; pen.line({ o.x + v[0], o.y + v[1] }); break;
				case 'H': if (!read(1)) return; pen.line({ o.x + v[0], at.y }); break;
				case 'V': if (!read(1)) return; pen.line({ at.x, o.y + v[0] }); break;
				case 'C':
					if (!read(6)) return;
					control = { o.x + v[2], o.y + v[3] };
					pen.curve({ o.x + v[0], o.y + v[1] }, control, { o.x + v[4], o.y + v[5] });
					break;
				case 'S':
				{
					if (!read(4)) return;
					const Vec first = previous == 'C' || previous == 'S' ? Vec{ 2.0 * at.x - control.x, 2.0 * at.y - control.y } : at;
					control = { o.x + v[0], o.y + v[1] };
					pen.curve(first, control, { o.x + v[2], o.y + v[3] });
					break;
				}
				case 'Q':
				case 'T':
				{
					Vec end;
					if (c == 'Q')
					{
						if (!read(4)) return;
						control = { o.x + v[0], o.y + v[1] }, end = { o.x + v[2], o.y + v[3] };
					}
					else
					{
						if (!read(2)) return;
						control = previous == 'Q' || previous == 'T' ? Vec{ 2.0 * at.x - control.x, 2.0 * at.y - control.y } : at;
						end = { o.x + v[0], o.y + v[1] };
					}
					pen.curve({ at.x + (control.x - at.x) * 2.0 / 3.0, at.y + (control.y - at.y) * 2.0 / 3.0 },
						{ end.x + (control.x - end.x) * 2.0 / 3.0, end.y + (control.y - end.y) * 2.0 / 3.0 }, end);
					break;
				}
				case 'A':
				{
					bool large = false, clockwise = false;
					if (!read(3) || !flag(large) || !flag(clockwise) || !next_number(p, v[3]) || !next_number(p, v[4])) return;
					pen.arc_to(v[0], v[1], v[2], large, clockwise, { o.x + v[3], o.y + v[4] });
					break;
				}
				case 'Z': pen.close(); break;
				default: return;
				}
				previous = c;
			}
		}

		void add_path(std::vector<Contour>&& contours, const State& s)
		{
			std::erase_if(contours, [](const Contour& c) { return c.points.size() < 2; });
			if (!s.visible || contours.empty())
				return;
			for (const Contour& c : contours)
				_points += c.points.size();
			if (_points > max_points || _drawing.items.size() >= max_items)
			{
				_too_complex = true;
				return;
			}
			Item item;
			item.path.fill = paint(s.fill, s, s.opacity * s.fill_opacity, contours);
			if (s.stroke_width > 0.0)
				item.path.stroke = paint(s.stroke, s, s.opacity * s.stroke_opacity, contours).color;
			item.path.width = s.stroke_width * s.matrix.scale();
			item.path.dashed = s.dashed;
			item.path.even_odd = s.even_odd;
			item.path.contours = std::move(contours);
			_drawing.items.push_back(std::move(item));
		}

		// ---- Texts ----

		// The pieces of a text follow each other in one label until one has a place of its own
		void text(const Node& node, const State& s, Vec& at, int depth)
		{
			for (const Node& n : node.children)
			{
				if (n.tag.empty())
				{
					Label& l = _drawing.items.back().label;
					for (char c : n.text)
					{
						const bool space = c == ' ' || c == '\t' || c == '\n' || c == '\r';
						if (!space || (!l.text.empty() && l.text.back() != ' '))
							l.text += space ? ' ' : c;
					}
				}
				else if ((n.tag == "tspan" || n.tag == "a" || n.tag == "textPath") && depth < max_depth)
				{
					State inner = s;
					if (!apply_style(n, inner) || !inner.visible)
						continue;
					if (n.attributes.count("x") || n.attributes.count("y") || n.attributes.count("dy"))
						start_label(n, inner, at);
					text(n, inner, at, depth + 1);
				}
			}
		}

		void start_label(const Node& node, const State& s, Vec& at)
		{
			auto place = [&](const char* name, double whole, double fallback) { return length(node.attribute(name), whole, s.font_size, fallback); };
			at.x = place("x", _width, at.x) + place("dx", _width, 0.0);
			at.y = place("y", _height, at.y) + place("dy", _height, 0.0);
			Item item;
			item.is_label = true;
			Label& l = item.label;
			l.position = s.matrix.apply(at);
			l.size = s.font_size * s.matrix.scale();
			l.angle = std::atan2(s.matrix.b, s.matrix.a) * 180.0 / pi;
			l.anchor = s.anchor;
			l.color = paint(s.fill, s, s.opacity * s.fill_opacity, {}).color;
			_drawing.items.push_back(std::move(item));
		}

		// ---- Elements ----

		// The space inside an element with a viewBox
		void enter_box(const Node& node, const Node& size, State& s) const
		{
			const std::vector<double> box = numbers(node.attribute("viewBox"));
			if (box.size() != 4 || box[2] <= 0.0 || box[3] <= 0.0)
				return;
			const double w = length(size.attribute("width"), _width, s.font_size, length(node.attribute("width"), _width, s.font_size, box[2]));
			const double h = length(size.attribute("height"), _height, s.font_size, length(node.attribute("height"), _height, s.font_size, box[3]));
			const double k = std::min(w / box[2], h / box[3]);
			s.matrix = s.matrix * Matrix{ k, 0.0, 0.0, k, (w - box[2] * k) * 0.5 - box[0] * k, (h - box[3] * k) * 0.5 - box[1] * k };
		}

		void element(const Node& node, State s, int depth)
		{
			if (node.tag.empty() || depth > max_depth || _too_complex || !apply_style(node, s))
				return;
			const std::string& t = node.tag;
			auto x = [&](const char* name, double fallback = 0.0) { return length(node.attribute(name), _width, s.font_size, fallback); };
			auto y = [&](const char* name, double fallback = 0.0) { return length(node.attribute(name), _height, s.font_size, fallback); };
			Pen pen{ s.matrix, _tolerance };
			if (t == "g" || t == "a" || t == "switch" || t == "svg")
			{
				if (t == "svg")
				{
					s.matrix = s.matrix * Matrix{ 1.0, 0.0, 0.0, 1.0, x("x"), y("y") };
					enter_box(node, node, s);
				}
				for (const Node& n : node.children)
					element(n, s, depth + 1);
				return;
			}
			if (t == "use")
			{
				const Node* target = referred(node);
				// a use inside a use multiplies the elements: their number is watched
				if (!target || ++_uses > max_items)
					return;
				s.matrix = s.matrix * Matrix{ 1.0, 0.0, 0.0, 1.0, x("x"), y("y") };
				if (target->tag != "symbol")
					return element(*target, s, depth + 1);
				if (!apply_style(*target, s))
					return;
				enter_box(*target, node, s);
				for (const Node& n : target->children)
					element(n, s, depth + 1);
				return;
			}
			if (t == "text")
			{
				if (!s.visible)
					return;
				Vec at;
				start_label(node, s, at);
				text(node, s, at, depth);
				return;
			}
			if (t == "path")
				read_path(node.attribute("d"), pen);
			else if (t == "rect")
			{
				const double rx0 = x("rx", -1.0), ry0 = y("ry", -1.0), l = x("x"), u = y("y"), w = x("width"), h = y("height");
				if (w <= 0.0 || h <= 0.0)
					return;
				const double rx = std::clamp(rx0 >= 0.0 ? rx0 : std::max(ry0, 0.0), 0.0, w * 0.5), ry = std::clamp(ry0 >= 0.0 ? ry0 : std::max(rx0, 0.0), 0.0, h * 0.5);
				pen.move({ l + rx, u });
				pen.line({ l + w - rx, u });
				if (rx > 0.0 && ry > 0.0) pen.arc({ l + w - rx, u + ry }, rx, ry, 0.0, -pi * 0.5, pi * 0.5);
				pen.line({ l + w, u + h - ry });
				if (rx > 0.0 && ry > 0.0) pen.arc({ l + w - rx, u + h - ry }, rx, ry, 0.0, 0.0, pi * 0.5);
				pen.line({ l + rx, u + h });
				if (rx > 0.0 && ry > 0.0) pen.arc({ l + rx, u + h - ry }, rx, ry, 0.0, pi * 0.5, pi * 0.5);
				pen.line({ l, u + ry });
				if (rx > 0.0 && ry > 0.0) pen.arc({ l + rx, u + ry }, rx, ry, 0.0, pi, pi * 0.5);
				pen.close();
			}
			else if (t == "circle" || t == "ellipse")
			{
				const double rx = t == "circle" ? x("r") : x("rx"), ry = t == "circle" ? rx : y("ry"), cx = x("cx"), cy = y("cy");
				if (rx <= 0.0 || ry <= 0.0)
					return;
				pen.move({ cx + rx, cy });
				pen.arc({ cx, cy }, rx, ry, 0.0, 0.0, 2.0 * pi);
				pen.close();
			}
			else if (t == "line")
			{
				pen.move({ x("x1"), y("y1") });
				pen.line({ x("x2"), y("y2") });
			}
			else if (t == "polyline" || t == "polygon")
			{
				const std::vector<double> v = numbers(node.attribute("points"));
				for (size_t i = 0; i + 1 < v.size(); i += 2)
					i ? pen.line({ v[i], v[i + 1] }) : pen.move({ v[i], v[i + 1] });
				if (t == "polygon")
					pen.close();
			}
			else
				return;
			add_path(std::move(pen.contours), s);
		}

		Drawing& _drawing;
		std::map<std::string, const Node*> _ids;
		std::vector<Rule> _rules;
		double _width = 0.0, _height = 0.0, _tolerance = 0.01;
		size_t _points = 0, _uses = 0;
		bool _too_complex = false;
	};

	bool read_svg(const std::string& text, Drawing& drawing, std::string& error)
	{
		if (text.size() > 2 && (unsigned char)text[0] == 0x1F && (unsigned char)text[1] == 0x8B)
			return error = "compressed SVG (svgz) is not supported", false;
		Node root;
		if (!parse_xml(to_utf8(text), root, error))
			return false;
		return SvgReader(drawing).read(root, error);
	}
}
