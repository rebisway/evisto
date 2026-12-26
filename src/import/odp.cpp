// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// LibreOffice Impress (.odp): an OpenDocument package. The pages are in content.xml, the named styles and the page size in
// styles.xml. Lengths are read in centimetres.

#include "import/importer.h"
#include "import/xml.h"
#include "common/logger.h"
#include "common/zip.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <sstream>
#include <memory>

namespace import
{
	namespace
	{
		using xml::Node;
		constexpr double cm_per_point = 2.54 / 72.0;
		constexpr double radians = 57.29577951308232;

		// "2.5cm", "10mm", "1in", "12pt", "6pc", "96px" in centimetres; 0 when it is not a length
		double length(const std::string& text)
		{
			if (text.empty())
				return 0.0;
			char* end = nullptr;
			const double v = std::strtod(text.c_str(), &end);
			const std::string unit = end ? end : "";
			if (unit == "mm") return v / 10.0;
			if (unit == "in") return v * 2.54;
			if (unit == "pt") return v * cm_per_point;
			if (unit == "pc") return v * cm_per_point * 12.0;
			if (unit == "px") return v * 2.54 / 96.0;
			return v;
		}

		// The values between the parentheses after a keyword of a transform, with their units read as lengths
		std::vector<double> arguments(const std::string& text, const char* keyword)
		{
			std::vector<double> out;
			const size_t k = text.find(keyword);
			const size_t open = k == std::string::npos ? k : text.find('(', k), close = open == std::string::npos ? open : text.find(')', open);
			if (close == std::string::npos)
				return out;
			std::istringstream in(text.substr(open + 1, close - open - 1));
			std::string token;
			while (in >> token)
				out.push_back(length(token));
			return out;
		}

		class Odp
		{
		public:
			Odp(const std::string& root, model::Presentation& p) : _root(root), _p(p) {}
			bool run(std::string& error);

		private:
			struct Text
			{
				std::string markdown, plain, link;
				float size = 0.0f;
				uint32_t color = 0;
				model::TextWidget::Align align = model::TextWidget::Align::Left;
				bool any = false, started = false;
			};
			struct Frame
			{
				double x = 0, y = 0, w = 0, h = 0, angle = 0;
				bool valid = false;
			};

			std::string _root;
			model::Presentation& _p;
			std::unique_ptr<Builder> _b;
			xml::Node _content, _styles;
			std::map<std::string, const Node*> _style;	// "family/name"
			int _skipped = 0;

			void index_styles(const Node& root);
			const Node* style(const std::string& family, const std::string& name) const;
			// An attribute of a property element (style:text-properties...) of a style or of the ones it comes from
			std::string property(const std::string& family, const std::string& name, const char* element, const char* key) const;
			std::string property_of(const Node& node, const char* style_attr, const char* family, const char* element, const char* key) const;
			bool color_of(const std::string& family, const std::string& name, const char* element, const char* key, uint32_t& c) const;

			Frame frame_of(const Node& n) const;
			Text read_text(const Node& holder, const Node& frame_like);
			void paragraph(const Node& p, const Node& frame_like, int level, bool bullet, bool numbered, int& counter, Text& t);
			void inline_text(const Node& n, const Node& p, const Node& frame_like, std::string& md, std::string& plain, Text& t, bool& first);
			void read_page(const Node& page);
			void read_children(const Node& parent);
			void read_frame(const Node& frame);
			void read_shape(const Node& shape);
			void read_line(const Node& line);
			std::string notes_of(const Node& page) const;
			uint32_t page_background(const Node& page) const;
		};

		void Odp::index_styles(const Node& root)
		{
			std::vector<const Node*> stack{ &root };
			while (!stack.empty())
			{
				const Node* n = stack.back();
				stack.pop_back();
				if (n->name == "style:style" || n->name == "text:list-style")
					_style[(n->name == "text:list-style" ? "list" : n->attr("style:family")) + "/" + n->attr(n->name == "text:list-style" ? "style:name" : "style:name")] = n;
				if (n->name == "style:master-page" || n->name == "style:page-layout")
					_style[(n->name == "style:master-page" ? "master" : "layout") + std::string("/") + n->attr("style:name")] = n;
				for (const Node& c : n->children)
					if (c.name != "#text")
						stack.push_back(&c);
			}
		}

		const Node* Odp::style(const std::string& family, const std::string& name) const
		{
			const auto it = _style.find(family + "/" + name);
			return it == _style.end() ? nullptr : it->second;
		}

		std::string Odp::property(const std::string& family, const std::string& name, const char* element, const char* key) const
		{
			std::string current = name;
			for (int depth = 0; depth < 12 && !current.empty(); depth++)
			{
				const Node* s = style(family, current);
				if (!s)
					break;
				if (const Node* e = s->child(element); e && e->has(key))
					return e->attr(key);
				current = s->attr("style:parent-style-name");
			}
			return "";
		}

		std::string Odp::property_of(const Node& node, const char* style_attr, const char* family, const char* element, const char* key) const
		{
			return property(family, node.attr(style_attr), element, key);
		}

		bool Odp::color_of(const std::string& family, const std::string& name, const char* element, const char* key, uint32_t& c) const
		{
			const std::string v = property(family, name, element, key);
			c = parse_color(v, 0);
			return c != 0;
		}

		Odp::Frame Odp::frame_of(const Node& n) const
		{
			Frame f;
			f.w = length(n.attr("svg:width")), f.h = length(n.attr("svg:height"));
			f.x = length(n.attr("svg:x")), f.y = length(n.attr("svg:y"));
			f.valid = f.w > 0.0 && f.h > 0.0;
			// "rotate (a) translate (x y)": the turn is clockwise when a is negative, and the translation is where the corner of the
			// turned rectangle goes
			const std::string t = n.attr("draw:transform");
			const std::vector<double> turn = arguments(t, "rotate"), move = arguments(t, "translate");
			if (f.valid && !turn.empty() && move.size() >= 2)
			{
				const double a = -turn[0], c = std::cos(a), sn = std::sin(a);
				f.angle = a * radians;
				f.x = move[0] + (f.w / 2.0 * c - f.h / 2.0 * sn) - f.w / 2.0;
				f.y = move[1] + (f.w / 2.0 * sn + f.h / 2.0 * c) - f.h / 2.0;
			}
			return f;
		}

		// One run of text: its Markdown with the marks of its styles, taking the size and the colour of the first one
		void Odp::inline_text(const Node& n, const Node& p, const Node& frame_like, std::string& md, std::string& plain, Text& t, bool& first)
		{
			for (const Node& c : n.children)
			{
				if (c.name == "#text")
				{
					if (c.text.empty())
						continue;
					const std::string span = n.name == "text:span" || n.name == "text:a" ? n.attr("text:style-name") : "";
					const std::string pstyle = p.attr("text:style-name");
					auto prop = [&](const char* key) {
						std::string v = property("text", span, "style:text-properties", key);
						if (v.empty())
							v = property("paragraph", pstyle, "style:text-properties", key);
						if (v.empty())
							v = property("paragraph", frame_like.attr("draw:text-style-name"), "style:text-properties", key);
						if (v.empty())
							v = property("presentation", frame_like.attr("presentation:style-name"), "style:text-properties", key);
						if (v.empty())
							v = property("graphic", frame_like.attr("draw:style-name"), "style:text-properties", key);
						return v;
					};
					if (first)
					{
						const double pt = std::atof(prop("fo:font-size").c_str());
						t.size = _b->length((pt > 0 ? pt : 18.0) * cm_per_point);
						t.color = parse_color(prop("fo:color"), 0x000000FF);
						first = false;
					}
					const bool bold = prop("fo:font-weight") == "bold", italic = prop("fo:font-style") == "italic";
					std::string piece;
					for (char ch : c.text)
					{
						if (ch == '\n')
							continue;
						if (std::string("\\`*_[]<>#").find(ch) != std::string::npos)
							piece += '\\';
						piece += ch;
					}
					const size_t lead = piece.find_first_not_of(' '), trail = piece.find_last_not_of(' ');
					if ((bold || italic) && lead != std::string::npos)
					{
						const std::string mark = std::string(bold ? "**" : "") + (italic ? "*" : ""), rev(mark.rbegin(), mark.rend());
						piece = piece.substr(0, lead) + mark + piece.substr(lead, trail - lead + 1) + rev + piece.substr(trail + 1);
					}
					md += piece, plain += c.text;
				}
				else if (c.name == "text:s")
				{
					const int count = std::max(1, std::atoi(c.attr("text:c", "1").c_str()));
					md.append((size_t)count, ' '), plain.append((size_t)count, ' ');
				}
				else if (c.name == "text:tab")
					md += "    ", plain += "\t";
				else if (c.name == "text:line-break")
					md += "  \n", plain += "\n";
				else if (c.name == "text:span" || c.name == "text:a")
				{
					if (c.name == "text:a" && t.link.empty())
						t.link = c.attr("xlink:href");
					inline_text(c, p, frame_like, md, plain, t, first);
				}
			}
		}

		void Odp::paragraph(const Node& p, const Node& frame_like, int level, bool bullet, bool numbered, int& counter, Text& t)
		{
			std::string md, plain;
			bool first = !t.started;
			inline_text(p, p, frame_like, md, plain, t, first);
			if (plain.empty())
				return;
			if (!t.started)
			{
				std::string algn = property("paragraph", p.attr("text:style-name"), "style:paragraph-properties", "fo:text-align");
				if (algn.empty())
					algn = property("paragraph", frame_like.attr("draw:text-style-name"), "style:paragraph-properties", "fo:text-align");
				t.align = algn == "center" ? model::TextWidget::Align::Center : algn == "end" || algn == "right" ? model::TextWidget::Align::Right : model::TextWidget::Align::Left;
				t.started = true;
			}
			const std::string prefix = numbered ? std::to_string(++counter) + ". " : bullet ? "- " : "";
			if (!t.markdown.empty())
				t.markdown += !prefix.empty() && t.markdown.find_last_of('\n') != std::string::npos && !t.plain.empty() ? "\n" : "\n\n";
			t.markdown += std::string((size_t)level * 2, ' ') + prefix + md;
			t.plain += (t.plain.empty() ? "" : "\n") + plain;
			t.any = true;
		}

		// The text of a frame or a shape: its paragraphs and lists
		Odp::Text Odp::read_text(const Node& holder, const Node& frame_like)
		{
			Text t;
			t.color = 0x000000FF;
			std::function<void(const Node&, int, bool, bool)> walk = [&](const Node& n, int level, bool bullet, bool numbered) {
				int counter = 0;
				for (const Node& c : n.children)
				{
					if (c.name == "text:p" || c.name == "text:h")
						paragraph(c, frame_like, level, bullet, numbered, counter, t);
					else if (c.name == "text:list")
					{
						const Node* ls = style("list", c.attr("text:style-name"));
						const bool numbers = ls && ls->child("text:list-level-style-number");
						for (const Node& item : c.children)
							if (item.name == "text:list-item" || item.name == "text:list-header")
								walk(item, level + (n.name == "text:list-item" ? 1 : 0), !numbers, numbers);
					}
				}
			};
			walk(holder, 0, false, false);
			return t;
		}

		// The tag of the geometry of a shape, for the preset it stands for
		static model::ShapeWidget::Kind shape_kind(const Node& shape, int& sides, float& round)
		{
			using K = model::ShapeWidget::Kind;
			round = 0.0f;
			const Node* g = shape.child("draw:enhanced-geometry");
			const std::string type = g ? g->attr("draw:type") : "";
			if (type.compare(0, 6, "ooxml-") == 0)
				return preset_shape(type.substr(6), sides, round);
			if (shape.name == "draw:ellipse" || type == "ellipse" || type == "circle") return K::Ellipse;
			if (type == "round-rectangle") return round = 0.16f, K::Rectangle;
			if (shape.name == "draw:rect") return std::atof(shape.attr("draw:corner-radius").c_str()) > 0.0 ? (round = 0.16f, K::Rectangle) : K::Rectangle;
			if (type == "diamond") return K::Diamond;
			if (type == "isosceles-triangle" || type == "triangle" || type == "right-triangle") return K::Triangle;
			if (type == "parallelogram") return K::Parallelogram;
			if (type == "trapezoid") return K::Trapezoid;
			if (type == "star5" || type == "star4" || type == "star6" || type == "star8")
				return sides = std::atoi(type.c_str() + 4), K::Star;
			if (type == "right-arrow" || type == "left-arrow" || type == "up-arrow" || type == "down-arrow") return K::BlockArrow;
			if (type == "left-right-arrow" || type == "up-down-arrow") return K::BlockDoubleArrow;
			if (type == "heart") return K::Heart;
			if (type == "cloud") return K::Cloud;
			if (type == "can") return K::Cylinder;
			return K::Rectangle;
		}

		void Odp::read_shape(const Node& shape)
		{
			const Frame f = frame_of(shape);
			if (!f.valid)
				return;
			const std::string name = shape.attr("draw:style-name");
			const bool filled = property("graphic", name, "style:graphic-properties", "draw:fill") == "solid";
			const bool stroked = [&] { const std::string s = property("graphic", name, "style:graphic-properties", "draw:stroke"); return !s.empty() && s != "none"; }();
			uint32_t fill = 0, line = 0;
			if (filled)
				color_of("graphic", name, "style:graphic-properties", "draw:fill-color", fill);
			if (stroked && !color_of("graphic", name, "style:graphic-properties", "svg:stroke-color", line))
				line = 0x000000FF;
			const Text text = read_text(shape, shape);
			if (!filled && !stroked && !text.any)
				return;
			if (!filled && !stroked)
			{
				_b->text(_b->rect(f.x, f.y, f.w, f.h), (float)f.angle, text.markdown, text.size, text.color, text.align, text.link);
				return;
			}
			int sides = 5;
			float round = 0.0f;
			const auto kind = shape_kind(shape, sides, round);
			const float width = stroked ? std::max(_b->length(length(property("graphic", name, "style:graphic-properties", "svg:stroke-width"))), 1.0f) : 0.0f;
			model::ShapeWidget& s = _b->shape(kind, _b->rect(f.x, f.y, f.w, f.h), (float)f.angle, fill, line, width);
			s.sides = sides;
			s.radius = round * std::min(s.frame.w, s.frame.h);
			if (text.any)
			{
				s.text = text.plain, s.text_size = text.size, s.text_color = text.color;
				if (text.link.find("://") != std::string::npos)
					s.link = model::LinkKind::Url, s.target = text.link;
			}
		}

		void Odp::read_line(const Node& n)
		{
			const double x1 = length(n.attr("svg:x1")), y1 = length(n.attr("svg:y1")), x2 = length(n.attr("svg:x2")), y2 = length(n.attr("svg:y2"));
			const double dx = x2 - x1, dy = y2 - y1, len = std::hypot(dx, dy);
			if (len <= 0.0)
				return;
			const std::string name = n.attr("draw:style-name");
			uint32_t color = 0x000000FF;
			color_of("graphic", name, "style:graphic-properties", "svg:stroke-color", color);
			const float width = std::max(_b->length(length(property("graphic", name, "style:graphic-properties", "svg:stroke-width"))), 1.0f);
			const model::Rect frame = _b->rect((x1 + x2) / 2.0 - len / 2.0, (y1 + y2) / 2.0, len, 0.0);
			model::ShapeWidget& s = _b->shape(model::ShapeWidget::Kind::Line, { frame.x, frame.y - width, frame.w, width * 2.0f }, (float)(std::atan2(dy, dx) * radians), 0, color, width);
			if (!property("graphic", name, "style:graphic-properties", "draw:marker-start").empty())
				s.heads[0] = model::ShapeWidget::Head::Triangle;
			if (!property("graphic", name, "style:graphic-properties", "draw:marker-end").empty())
				s.heads[1] = model::ShapeWidget::Head::Triangle;
		}

		void Odp::read_frame(const Node& frame)
		{
			const Frame f = frame_of(frame);
			if (!f.valid || frame.attr("presentation:class") == "notes")
				return;
			if (const Node* image = frame.child("draw:image"))
			{
				const std::string href = image->attr("xlink:href");
				if (href.empty() || href.find("..") != std::string::npos || href.find(':') != std::string::npos || href[0] == '/')
					return void(_skipped++);
				if (!_b->image(_root + "/" + href, _b->rect(f.x, f.y, f.w, f.h), (float)f.angle, { 0.0f, 0.0f, 1.0f, 1.0f }))
					_skipped++;
				return;
			}
			const Node* box = frame.child("draw:text-box");
			if (!box)
			{
				_skipped++;								// tables, charts, objects
				return;
			}
			const Text text = read_text(*box, frame);
			if (!text.any)
				return;
			const std::string cls = frame.attr("presentation:class");
			model::Slide& slide = _p.slides.back();
			if (cls == "title" && slide.title.empty())
				slide.title = text.plain.substr(0, text.plain.find('\n'));
			_b->text(_b->rect(f.x, f.y, f.w, f.h), (float)f.angle, text.markdown, text.size, text.color, text.align, text.link);
		}

		void Odp::read_children(const Node& parent)
		{
			for (const Node& c : parent.children)
			{
				if (c.name == "draw:frame")
					read_frame(c);
				else if (c.name == "draw:custom-shape" || c.name == "draw:rect" || c.name == "draw:ellipse")
					read_shape(c);
				else if (c.name == "draw:line" || c.name == "draw:connector")
					read_line(c);
				else if (c.name == "draw:g")
					read_children(c);
			}
		}

		std::string Odp::notes_of(const Node& page) const
		{
			const Node* notes = page.child("presentation:notes");
			std::string out;
			for (const Node* frame : notes ? notes->all("draw:frame") : std::vector<const Node*>())
				if (frame->attr("presentation:class") == "notes")
					if (const Node* box = frame->child("draw:text-box"))
						for (const Node* p : box->all("text:p"))
						{
							std::string line = p->content();
							out += (out.empty() ? "" : "\n") + line;
						}
			return out;
		}

		uint32_t Odp::page_background(const Node& page) const
		{
			uint32_t c = 0;
			std::string fill = property("drawing-page", page.attr("draw:style-name"), "style:drawing-page-properties", "draw:fill");
			if (fill == "solid" && color_of("drawing-page", page.attr("draw:style-name"), "style:drawing-page-properties", "draw:fill-color", c))
				return c;
			if (const Node* master = style("master", page.attr("draw:master-page-name")))
			{
				fill = property("drawing-page", master->attr("draw:style-name"), "style:drawing-page-properties", "draw:fill");
				if (fill == "solid" && color_of("drawing-page", master->attr("draw:style-name"), "style:drawing-page-properties", "draw:fill-color", c))
					return c;
			}
			return 0xFFFFFFFF;
		}

		void Odp::read_page(const Node& page)
		{
			model::Slide& slide = _b->add_slide(page_background(page));
			slide.visible = property("drawing-page", page.attr("draw:style-name"), "style:drawing-page-properties", "presentation:visibility") != "hidden";
			read_children(page);
			model::Slide& done = _p.slides.back();
			if (done.title.empty())
			{
				const std::string name = page.attr("draw:name");
				if (!name.empty() && name.compare(0, 4, "page") != 0)
					done.title = name;
			}
			done.notes = notes_of(page);
		}

		bool Odp::run(std::string& error)
		{
			std::string text = read_file(_root + "/content.xml");
			if (text.empty() || !xml::parse(text, _content, error))
				return error = "not an OpenDocument presentation", false;
			text = read_file(_root + "/styles.xml");
			if (!text.empty())
				xml::parse(text, _styles, error);
			index_styles(_styles);
			index_styles(_content);
			const Node* doc = _content.child("office:document-content");
			const Node* presentation = doc ? doc->path({ "office:body", "office:presentation" }) : nullptr;
			if (!presentation)
				return error = "not an OpenDocument presentation", false;
			const auto pages = presentation->all("draw:page");
			if (pages.empty())
				return error = "the presentation has no slide", false;
			// the size of the page: the layout of the master page of the first slide
			double width = 28.0, height = 15.75;
			if (const Node* master = style("master", pages.front()->attr("draw:master-page-name")))
				if (const Node* layout = style("layout", master->attr("style:page-layout-name")))
					if (const Node* props = layout->child("style:page-layout-properties"))
						width = length(props->attr("fo:page-width", "28cm")), height = length(props->attr("fo:page-height", "15.75cm"));
			_b = std::make_unique<Builder>(_p, width, height);
			for (const Node* page : pages)
				read_page(*page);
			if (_skipped)
				Logger::log("Impress import: " + std::to_string(_skipped) + " element(s) left out (tables, charts, objects)");
			return true;
		}
	}

	bool import_odp(const std::string& file, const std::string& scratch, model::Presentation& out, std::string& error)
	{
		if (!zip::unpack(file, scratch, "content.xml", error))
			return false;
		return Odp(scratch, out).run(error);
	}
}
