// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// PowerPoint (.pptx): an Office Open XML package. The slides are read in their order; positions come from the slide, else from
// the layout and the master that its placeholders point to, as do the sizes and the colours of the texts.

#include "import/importer.h"
#include "import/xml.h"
#include "common/logger.h"
#include "common/zip.h"
#include "model/widgets/content.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>

namespace import
{
	namespace
	{
		using xml::Node;
		constexpr double emu_per_point = 12700.0;
		constexpr double radians = 57.29577951308232;

		struct Relation
		{
			std::string type, target;				// target: a path in the package, or an address when external
			bool external = false;
		};
		using Relations = std::map<std::string, Relation>;

		// Group transform: child coordinates to page coordinates, in EMU
		struct Xf
		{
			double ox = 0.0, oy = 0.0, sx = 1.0, sy = 1.0;
		};

		struct Frame
		{
			double x = 0, y = 0, w = 0, h = 0, angle = 0;
			bool flip_h = false, flip_v = false, valid = false;
		};

		struct Hsl { double h, s, l; };

		Hsl to_hsl(double r, double g, double b)
		{
			const double mx = std::max({ r, g, b }), mn = std::min({ r, g, b }), l = (mx + mn) / 2.0, d = mx - mn;
			double h = 0.0, s = 0.0;
			if (d > 1e-9)
			{
				s = l > 0.5 ? d / (2.0 - mx - mn) : d / (mx + mn);
				h = mx == r ? (g - b) / d + (g < b ? 6.0 : 0.0) : mx == g ? (b - r) / d + 2.0 : (r - g) / d + 4.0;
				h /= 6.0;
			}
			return { h, s, l };
		}

		void from_hsl(const Hsl& c, double& r, double& g, double& b)
		{
			if (c.s < 1e-9)
				return void(r = g = b = c.l);
			auto hue = [](double p, double q, double t) {
				t = t < 0 ? t + 1 : t > 1 ? t - 1 : t;
				return t < 1.0 / 6 ? p + (q - p) * 6 * t : t < 0.5 ? q : t < 2.0 / 3 ? p + (q - p) * (2.0 / 3 - t) * 6 : p;
			};
			const double q = c.l < 0.5 ? c.l * (1 + c.s) : c.l + c.s - c.l * c.s, p = 2 * c.l - q;
			r = hue(p, q, c.h + 1.0 / 3), g = hue(p, q, c.h), b = hue(p, q, c.h - 1.0 / 3);
		}

		double number(const Node* n, const char* key, double fallback = 0.0)
		{
			return n && n->has(key) ? std::atof(n->attr(key).c_str()) : fallback;
		}

		bool ends_with(const std::string& s, const char* tail)
		{
			const size_t n = std::char_traits<char>::length(tail);
			return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
		}

		// Characters that Markdown would take for marks
		std::string escape(const std::string& t)
		{
			std::string o;
			for (char c : t)
			{
				if (std::string("\\`*_[]<>#").find(c) != std::string::npos)
					o += '\\';
				o += c;
			}
			return o;
		}

		struct Place
		{
			std::string type, index;
			bool present = false;
			bool title() const { return type == "title" || type == "ctrTitle"; }
			bool body() const { return present && !title() && type != "subTitle" && type != "dt" && type != "ftr" && type != "sldNum"; }
		};

		model::ShapeWidget::Kind geometry(const std::string& prst, int& sides, float& round)
		{
			using K = model::ShapeWidget::Kind;
			round = 0.0f;
			if (prst == "roundRect" || prst == "round2SameRect" || prst == "snipRoundRect") return round = 0.16f, K::Rectangle;
			if (prst == "ellipse" || prst == "flowChartConnector") return K::Ellipse;
			if (prst == "triangle" || prst == "rtTriangle" || prst == "flowChartMerge") return K::Triangle;
			if (prst == "diamond" || prst == "flowChartDecision") return K::Diamond;
			if (prst == "parallelogram" || prst == "flowChartInputOutput") return K::Parallelogram;
			if (prst == "trapezoid") return K::Trapezoid;
			if (prst == "pentagon") return sides = 5, K::RegularPolygon;
			if (prst == "hexagon") return sides = 6, K::RegularPolygon;
			if (prst == "heptagon") return sides = 7, K::RegularPolygon;
			if (prst == "octagon") return sides = 8, K::RegularPolygon;
			if (prst == "star4") return sides = 4, K::Star;
			if (prst == "star5") return sides = 5, K::Star;
			if (prst == "star6") return sides = 6, K::Star;
			if (prst == "star8") return sides = 8, K::Star;
			if (prst == "mathPlus" || prst == "plus") return K::Cross;
			if (prst == "rightArrow" || prst == "leftArrow" || prst == "upArrow" || prst == "downArrow") return K::BlockArrow;
			if (prst == "leftRightArrow" || prst == "upDownArrow") return K::BlockDoubleArrow;
			if (prst == "chevron" || prst == "homePlate") return K::Chevron;
			if (prst.compare(0, 5, "wedge") == 0 || prst == "cloudCallout") return K::Bubble;
			if (prst == "cloud") return K::Cloud;
			if (prst == "heart") return K::Heart;
			if (prst == "can" || prst == "flowChartMagneticDisk") return K::Cylinder;
			if (prst == "rightBrace" || prst == "leftBrace") return K::Brace;
			return K::Rectangle;
		}

		class Pptx
		{
		public:
			Pptx(const std::string& root, model::Presentation& p) : _root(root), _p(p) {}
			bool run(std::string& error);

		private:
			struct Text
			{
				std::string markdown, plain, link;
				float size = 0.0f;
				uint32_t color = 0;
				model::TextWidget::Align align = model::TextWidget::Align::Left;
				bool any = false;
			};

			std::string _root;
			model::Presentation& _p;
			std::map<std::string, std::unique_ptr<Node>> _cache;
			std::unique_ptr<Builder> _b;
			Relations _rels;						// of the slide being read
			const Node* _layout = nullptr, * _master = nullptr;	// of the slide being read: their documents
			std::map<std::string, uint32_t> _scheme;
			std::map<std::string, std::string> _clr_map;
			int _skipped = 0;

			const Node* part(const std::string& path);
			Relations relations(const std::string& path);
			static std::string resolve(const std::string& dir, const std::string& target);
			static std::string folder_of(const std::string& path);

			void read_theme(const std::string& master_path);
			uint32_t color_element(const Node& e, bool& ok) const;
			bool fill_color(const Node* holder, uint32_t& color) const;
			uint32_t background(const Node* root) const;
			uint32_t text_default() const;

			static Place placeholder(const Node& shape);
			static const Node* inherited(const Node* root, const Place& place);
			Frame frame_of(const Node* xfrm, const Xf& xf) const;
			Frame frame_for(const Node& shape, const Node* sp_pr, const Xf& xf) const;
			std::vector<const Node*> levels(const Node& shape, int lvl) const;

			Text read_text(const Node& shape, const Node* body);
			void read_slide(const std::string& path, bool hidden);
			void read_tree(const Node& tree, const Xf& xf);
			void read_shape(const Node& sp, const Xf& xf);
			void read_picture(const Node& pic, const Xf& xf);
			void read_table(const Node& frame, const Xf& xf);
			void read_connector(const Node& cx, const Xf& xf);
			std::string notes_of(const std::string& path);
		};

		const Node* Pptx::part(const std::string& path)
		{
			auto it = _cache.find(path);
			if (it != _cache.end())
				return it->second.get();
			auto node = std::make_unique<Node>();
			std::string error;
			const std::string text = read_file(_root + "/" + path);
			if (text.empty() || !xml::parse(text, *node, error))
				node.reset();
			return (_cache[path] = std::move(node)).get();
		}

		std::string Pptx::folder_of(const std::string& path)
		{
			const size_t s = path.find_last_of('/');
			return s == std::string::npos ? "" : path.substr(0, s);
		}

		// A target relative to the folder of a part, as a clean path of the package; empty when it would leave the package
		std::string Pptx::resolve(const std::string& dir, const std::string& target)
		{
			const std::string all = !target.empty() && target[0] == '/' ? target.substr(1) : (dir.empty() ? "" : dir + "/") + target;
			std::vector<std::string> parts;
			size_t i = 0;
			while (i <= all.size())
			{
				size_t j = all.find('/', i);
				if (j == std::string::npos)
					j = all.size();
				const std::string p = all.substr(i, j - i);
				if (p.find_first_of("\\:") != std::string::npos)
					return "";								// a separator or a drive on Windows, never in a package
				if (p == "..")
				{
					if (parts.empty())
						return "";
					parts.pop_back();
				}
				else if (!p.empty() && p != ".")
					parts.push_back(p);
				i = j + 1;
			}
			std::string out;
			for (const std::string& p : parts)
				out += (out.empty() ? "" : "/") + p;
			return out;
		}

		Relations Pptx::relations(const std::string& path)
		{
			Relations out;
			const std::string dir = folder_of(path), name = path.substr(dir.empty() ? 0 : dir.size() + 1);
			const Node* root = part((dir.empty() ? "" : dir + "/") + "_rels/" + name + ".rels");
			const Node* list = root ? root->child("Relationships") : nullptr;
			if (!list)
				return out;
			for (const Node* r : list->all("Relationship"))
			{
				Relation rel;
				rel.type = r->attr("Type");
				rel.external = r->attr("TargetMode") == "External";
				rel.target = rel.external ? r->attr("Target") : resolve(dir, r->attr("Target"));
				out[r->attr("Id")] = rel;
			}
			return out;
		}

		void Pptx::read_theme(const std::string& master_path)
		{
			std::string path;
			for (const auto& r : relations(master_path))
				if (ends_with(r.second.type, "theme"))
					path = r.second.target;
			const Node* theme = path.empty() ? nullptr : part(path);
			if (const Node* scheme = theme ? theme->find("a:clrScheme") : nullptr)
				for (const Node& c : scheme->children)
					if (!c.children.empty())
					{
						const Node& v = c.children.front();
						_scheme[c.name.substr(c.name.find(':') + 1)] = parse_color(v.attr(v.name == "a:sysClr" ? "lastClr" : "val"), 0x000000FF);
					}
			_clr_map = { { "bg1", "lt1" }, { "tx1", "dk1" }, { "bg2", "lt2" }, { "tx2", "dk2" } };
			if (const Node* m = _master ? _master->find("p:clrMap") : nullptr)
				for (const auto& a : m->attributes)
					_clr_map[a.first] = a.second;
		}

		// A colour element (srgbClr, schemeClr...) with its modifiers; `ok` is false when the element is not a colour
		uint32_t Pptx::color_element(const Node& e, bool& ok) const
		{
			uint32_t c = 0x000000FF;
			ok = true;
			if (e.name == "a:srgbClr")
				c = parse_color(e.attr("val"), 0x000000FF);
			else if (e.name == "a:sysClr")
				c = parse_color(e.attr("lastClr"), 0x000000FF);
			else if (e.name == "a:prstClr")
			{
				const std::string v = e.attr("val");
				c = v == "white" ? 0xFFFFFFFF : v == "red" ? 0xFF0000FF : v == "blue" ? 0x0000FFFF : v == "green" ? 0x00FF00FF : v == "yellow" ? 0xFFFF00FF : 0x000000FF;
			}
			else if (e.name == "a:schemeClr")
			{
				std::string name = e.attr("val");
				if (const auto m = _clr_map.find(name); m != _clr_map.end())
					name = m->second;
				if (name == "phClr")
					name = "accent1";
				const auto s = _scheme.find(name);
				c = s != _scheme.end() ? s->second : 0x000000FF;
			}
			else
				return ok = false, 0;
			double alpha = 1.0, r = (c >> 24 & 255) / 255.0, g = (c >> 16 & 255) / 255.0, b = (c >> 8 & 255) / 255.0;
			for (const Node& m : e.children)
			{
				const double v = std::atof(m.attr("val", "0").c_str()) / 100000.0;
				if (m.name == "a:alpha")
					alpha = v;
				else if (m.name == "a:lumMod" || m.name == "a:lumOff" || m.name == "a:tint" || m.name == "a:shade")
				{
					Hsl hsl = to_hsl(r, g, b);
					hsl.l = m.name == "a:lumMod" || m.name == "a:shade" ? hsl.l * v : m.name == "a:lumOff" ? hsl.l + v : hsl.l + (1.0 - hsl.l) * (1.0 - v);
					hsl.l = std::clamp(hsl.l, 0.0, 1.0);
					from_hsl(hsl, r, g, b);
				}
			}
			auto byte = [](double v) { return (uint32_t)std::clamp((int)std::lround(v * 255.0), 0, 255); };
			return byte(r) << 24 | byte(g) << 16 | byte(b) << 8 | byte(alpha);
		}

		// The colour of a container of fills (spPr, a:ln, a:rPr...): its solid fill, or the first stop of a gradient
		bool Pptx::fill_color(const Node* holder, uint32_t& color) const
		{
			const Node* fill = holder ? holder->child("a:solidFill") : nullptr;
			if (!fill && holder)
				if (const Node* grad = holder->child("a:gradFill"))
					if (const Node* stops = grad->child("a:gsLst"); stops && !stops->children.empty())
						fill = &stops->children.front();
			if (!fill)
				return false;
			for (const Node& c : fill->children)
			{
				bool ok = false;
				const uint32_t v = color_element(c, ok);
				if (ok)
					return color = v, true;
			}
			return false;
		}

		uint32_t Pptx::text_default() const
		{
			const auto m = _clr_map.find("tx1");
			const auto s = _scheme.find(m != _clr_map.end() ? m->second : "dk1");
			return s != _scheme.end() ? s->second : 0x000000FF;
		}

		// The background of a slide, a layout or a master; 0 when it has none
		uint32_t Pptx::background(const Node* root) const
		{
			const Node* bg = root ? root->find("p:bg") : nullptr;
			uint32_t c = 0;
			if (!bg)
				return 0;
			if (fill_color(bg->child("p:bgPr"), c))
				return c;
			if (const Node* ref = bg->child("p:bgRef"))
				for (const Node& e : ref->children)
				{
					bool ok = false;
					c = color_element(e, ok);
					if (ok)
						return c;
				}
			return 0;
		}

		Place Pptx::placeholder(const Node& shape)
		{
			Place p;
			const Node* nv = shape.path({ shape.name == "p:pic" ? "p:nvPicPr" : "p:nvSpPr", "p:nvPr" });
			if (const Node* ph = nv ? nv->child("p:ph") : nullptr)
				p.present = true, p.type = ph->attr("type"), p.index = ph->attr("idx");
			return p;
		}

		// The shape of a layout or a master that a placeholder points to
		const Node* Pptx::inherited(const Node* root, const Place& place)
		{
			const Node* t = root ? root->find("p:spTree") : nullptr;
			if (!t || !place.present)
				return nullptr;
			const Node* by_type = nullptr;
			for (const Node& c : t->children)
			{
				if (c.name != "p:sp")
					continue;
				const Place q = placeholder(c);
				if (!q.present)
					continue;
				if (!place.index.empty() && q.index == place.index)
					return &c;
				if (!by_type && q.type == place.type)
					by_type = &c;
			}
			return by_type;
		}

		Frame Pptx::frame_of(const Node* xfrm, const Xf& xf) const
		{
			Frame f;
			const Node* off = xfrm ? xfrm->child("a:off") : nullptr, * ext = xfrm ? xfrm->child("a:ext") : nullptr;
			if (!off || !ext)
				return f;
			f.valid = true;
			f.x = xf.ox + xf.sx * number(off, "x"), f.y = xf.oy + xf.sy * number(off, "y");
			f.w = xf.sx * number(ext, "cx"), f.h = xf.sy * number(ext, "cy");
			f.angle = number(xfrm, "rot") / 60000.0;
			f.flip_h = xfrm->attr("flipH") == "1", f.flip_v = xfrm->attr("flipV") == "1";
			return f;
		}

		// The frame of a shape: its own, else the one of its placeholder in the layout, then in the master
		Frame Pptx::frame_for(const Node& shape, const Node* sp_pr, const Xf& xf) const
		{
			Frame f = frame_of(sp_pr ? sp_pr->child("a:xfrm") : nullptr, xf);
			if (f.valid)
				return f;
			const Place place = placeholder(shape);
			for (const Node* root : { _layout, _master })
				if (const Node* s = inherited(root, place))
				{
					f = frame_of(s->path({ "p:spPr", "a:xfrm" }), Xf());
					if (f.valid)
						return f;
				}
			return f;
		}

		// Where the properties of a text at level `lvl` come from, most specific first: the list style of the shape, of its
		// placeholder in the layout and in the master, then the styles of the master for its kind of text
		std::vector<const Node*> Pptx::levels(const Node& shape, int lvl) const
		{
			std::vector<const Node*> out;
			const std::string tag = "a:lvl" + std::to_string(lvl + 1) + "pPr";
			auto add = [&](const Node* holder) {
				if (const Node* ls = holder ? holder->path({ "p:txBody", "a:lstStyle" }) : nullptr)
					if (const Node* l = ls->child(tag))
						out.push_back(l);
			};
			const Place place = placeholder(shape);
			add(&shape);
			add(inherited(_layout, place));
			add(inherited(_master, place));
			const char* kind = place.title() ? "p:titleStyle" : place.body() ? "p:bodyStyle" : "p:otherStyle";
			if (const Node* style = _master ? _master->find(kind) : nullptr)
				if (const Node* l = style->child(tag))
					out.push_back(l);
			return out;
		}

		Pptx::Text Pptx::read_text(const Node& shape, const Node* body)
		{
			Text t;
			if (!body)
				return t;
			const Place place = placeholder(shape);
			double fscale = 1.0;
			if (const Node* fit = body->path({ "a:bodyPr", "a:normAutofit" }))
				fscale = fit->has("fontScale") ? std::atof(fit->attr("fontScale").c_str()) / 100000.0 : 1.0;
			bool first_run = true, first_par = true, previous_item = false;
			int numbered = 0, last_level = -1;
			t.color = text_default();
			for (const Node* p : body->all("a:p"))
			{
				const Node* ppr = p->child("a:pPr");
				const int lvl = (int)number(ppr, "lvl");
				const auto chain = levels(shape, lvl);
				std::string line, plain;
				for (const Node& r : p->children)
				{
					if (r.name == "a:br")
					{
						line += "  \n", plain += "\n";
						continue;
					}
					const Node* tn = r.name == "a:r" || r.name == "a:fld" ? r.child("a:t") : nullptr;
					const std::string text = tn ? tn->content() : "";
					if (text.empty())
						continue;
					const Node* rpr = r.child("a:rPr");
					auto attr = [&](const char* key) {
						if (rpr && rpr->has(key))
							return rpr->attr(key);
						for (const Node* l : chain)
							if (const Node* d = l->child("a:defRPr"); d && d->has(key))
								return d->attr(key);
						return std::string();
					};
					if (first_run)
					{
						const double sz = std::atof(attr("sz").c_str());
						t.size = _b->length((sz > 0 ? sz / 100.0 : 18.0) * fscale * emu_per_point);
						uint32_t c = 0;
						bool found = fill_color(rpr, c);
						for (size_t k = 0; !found && k < chain.size(); k++)
							found = fill_color(chain[k]->child("a:defRPr"), c);
						if (found)
							t.color = c;
						first_run = false;
					}
					if (t.link.empty() && rpr)
						if (const Node* h = rpr->child("a:hlinkClick"))
							if (const auto it = _rels.find(h->attr("r:id")); it != _rels.end() && it->second.external)
								t.link = it->second.target;
					std::string piece = escape(text);
					const size_t lead = piece.find_first_not_of(' '), trail = piece.find_last_not_of(' ');
					const bool bold = attr("b") == "1", italic = attr("i") == "1";
					if ((bold || italic) && lead != std::string::npos)
					{
						// the spaces stay outside the marks, which a space would break
						const std::string mark = std::string(bold ? "**" : "") + (italic ? "*" : ""), rev(mark.rbegin(), mark.rend());
						piece = piece.substr(0, lead) + mark + piece.substr(lead, trail - lead + 1) + rev + piece.substr(trail + 1);
					}
					line += piece, plain += text;
				}
				if (plain.empty())
				{
					previous_item = false;
					continue;
				}
				if (first_par)
				{
					std::string algn = ppr ? ppr->attr("algn") : "";
					for (size_t k = 0; algn.empty() && k < chain.size(); k++)
						algn = chain[k]->attr("algn");
					t.align = algn == "ctr" ? model::TextWidget::Align::Center : algn == "r" ? model::TextWidget::Align::Right : model::TextWidget::Align::Left;
					first_par = false;
				}
				// a bullet, a number, or none: the placeholders of a body are bulleted unless the paragraph says otherwise
				std::string prefix;
				if (!(ppr && ppr->child("a:buNone")))
				{
					if (ppr && ppr->child("a:buAutoNum"))
						prefix = std::to_string(lvl == last_level && numbered > 0 ? ++numbered : (numbered = 1)) + ". ";
					else if ((ppr && ppr->child("a:buChar")) || place.body())
						prefix = "- ";
				}
				if (prefix.empty() || prefix[0] == '-')
					numbered = 0;
				last_level = lvl;
				if (!t.markdown.empty())
					t.markdown += !prefix.empty() && previous_item ? "\n" : "\n\n";
				t.markdown += std::string((size_t)lvl * 2, ' ') + prefix + line;
				t.plain += (t.plain.empty() ? "" : "\n") + plain;
				previous_item = !prefix.empty();
				t.any = true;
			}
			return t;
		}

		void Pptx::read_shape(const Node& sp, const Xf& xf)
		{
			const Node* pr = sp.child("p:spPr");
			const Frame f = frame_for(sp, pr, xf);
			if (!f.valid)
				return;
			const Text text = read_text(sp, sp.child("p:txBody"));
			const Place place = placeholder(sp);
			const Node* geom = pr ? pr->child("a:prstGeom") : nullptr;
			const std::string prst = geom ? geom->attr("prst") : "";
			if (prst == "line" || prst == "straightConnector1")
				return;
			// fill and outline: the shape itself, else the style it refers to
			uint32_t fill = 0, line = 0;
			bool has_fill = false, has_line = false;
			const Node* ln = pr ? pr->child("a:ln") : nullptr;
			const Node* style = sp.child("p:style");
			auto from_style = [&](const char* ref_name, uint32_t& color) {
				const Node* ref = style ? style->child(ref_name) : nullptr;
				bool ok = false;
				if (ref && number(ref, "idx") > 0 && !ref->children.empty())
					color = color_element(ref->children.front(), ok);
				return ok;
			};
			if (pr && !pr->child("a:noFill"))
				has_fill = fill_color(pr, fill) || (!pr->child("a:gradFill") && from_style("a:fillRef", fill));
			if (!(ln && ln->child("a:noFill")))
				has_line = fill_color(ln, line) || (!ln && from_style("a:lnRef", line));
			const Node* cnv = sp.path({ "p:nvSpPr", "p:cNvSpPr" });
			const bool text_box = cnv && cnv->attr("txBox") == "1";
			model::Slide& slide = _p.slides.back();
			if (place.title() && text.any && slide.title.empty())
				slide.title = text.plain.substr(0, text.plain.find('\n'));
			if (text.any && !has_fill && !has_line && (text_box || place.present || prst.empty() || prst == "rect"))
			{
				_b->text(_b->rect(f.x, f.y, f.w, f.h), (float)f.angle, text.markdown, text.size, text.color, text.align, text.link);
				return;
			}
			if (!has_fill && !has_line && !text.any)
				return;
			int sides = 5;
			float round = 0.0f;
			const auto kind = geometry(prst, sides, round);
			const float width = has_line ? std::max(_b->length(number(ln, "w", 12700.0)), 1.0f) : 0.0f;
			model::ShapeWidget& s = _b->shape(kind, _b->rect(f.x, f.y, f.w, f.h), (float)f.angle, has_fill ? fill : 0, has_line ? line : 0, width);
			s.sides = sides;
			s.radius = round * std::min(s.frame.w, s.frame.h);
			if (text.any)
			{
				s.text = text.plain, s.text_size = text.size, s.text_color = text.color;
				if (text.link.find("://") != std::string::npos)
					s.link = model::LinkKind::Url, s.target = text.link;
			}
		}

		void Pptx::read_connector(const Node& cx, const Xf& xf)
		{
			const Node* pr = cx.child("p:spPr");
			const Frame f = frame_of(pr ? pr->path({ "a:xfrm" }) : nullptr, xf);
			if (!f.valid)
				return;
			const Node* ln = pr->child("a:ln");
			uint32_t color = 0x000000FF;
			if (!fill_color(ln, color))
				if (const Node* style = cx.child("p:style"))
					if (const Node* ref = style->child("a:lnRef"); ref && !ref->children.empty())
					{
						bool ok = false;
						color = color_element(ref->children.front(), ok);
					}
			// a line crosses its frame from the middle of its left edge to the middle of its right edge: the frame is as long as
			// the diagonal of the one of the file, and turned to follow it
			const double dx = f.flip_h ? -f.w : f.w, dy = f.flip_v ? -f.h : f.h, length = std::hypot(dx, dy);
			const double mx = f.x + f.w / 2.0, my = f.y + f.h / 2.0;
			const float width = std::max(_b->length(number(ln, "w", 12700.0)), 1.0f);
			const model::Rect frame = _b->rect(mx - length / 2.0, my, length, 0.0);
			model::ShapeWidget& s = _b->shape(model::ShapeWidget::Kind::Line, { frame.x, frame.y - width, frame.w, width * 2.0f }, (float)(std::atan2(dy, dx) * radians), 0, color, width);
			if (const Node* dash = ln ? ln->child("a:prstDash") : nullptr)
				s.dash = dash->attr("val").find("dash") != std::string::npos ? model::ShapeWidget::Dash::Dashed : model::ShapeWidget::Dash::Dotted;
			auto arrow = [&](const char* tag) {
				const Node* e = ln ? ln->child(tag) : nullptr;
				return e && e->attr("type", "none") != "none";
			};
			if (arrow("a:headEnd"))
				s.heads[0] = model::ShapeWidget::Head::Triangle;
			if (arrow("a:tailEnd"))
				s.heads[1] = model::ShapeWidget::Head::Triangle;
		}

		void Pptx::read_picture(const Node& pic, const Xf& xf)
		{
			const Node* pr = pic.child("p:spPr");
			const Frame f = frame_for(pic, pr, xf);
			const Node* blip = pic.path({ "p:blipFill", "a:blip" });
			if (!f.valid || !blip)
				return;
			const auto it = _rels.find(blip->attr("r:embed"));
			if (it == _rels.end() || it->second.external || it->second.target.empty())
				return;
			model::Rect crop{ 0.0f, 0.0f, 1.0f, 1.0f };
			if (const Node* src = pic.path({ "p:blipFill", "a:srcRect" }))
			{
				const float l = (float)number(src, "l") / 100000.0f, t = (float)number(src, "t") / 100000.0f, r = (float)number(src, "r") / 100000.0f, b = (float)number(src, "b") / 100000.0f;
				crop = { l, t, std::max(1.0f - l - r, 0.01f), std::max(1.0f - t - b, 0.01f) };
			}
			if (!_b->image(_root + "/" + it->second.target, _b->rect(f.x, f.y, f.w, f.h), (float)f.angle, crop))
				_skipped++;
		}

		// A table becomes a Markdown table in a text
		void Pptx::read_table(const Node& frame_node, const Xf& xf)
		{
			const Frame f = frame_of(frame_node.child("p:xfrm"), xf);
			const Node* tbl = frame_node.find("a:tbl");
			if (!f.valid || !tbl)
				return;
			std::string md;
			float size = 0.0f;
			bool header = true;
			for (const Node* tr : tbl->all("a:tr"))
			{
				std::string row = "|";
				size_t cells = 0;
				for (const Node* tc : tr->all("a:tc"))
				{
					std::string cell;
					const Node* body = tc->child("a:txBody");
					for (const Node* p : body ? body->all("a:p") : std::vector<const Node*>())
					{
						for (const Node& r : p->children)
							if (const Node* tn = r.name == "a:r" ? r.child("a:t") : nullptr)
							{
								cell += escape(tn->content());
								if (size == 0.0f)
								{
									const Node* rpr = r.child("a:rPr");
									size = _b->length((rpr && rpr->has("sz") ? std::atof(rpr->attr("sz").c_str()) / 100.0 : 18.0) * emu_per_point);
								}
							}
						cell += " ";
					}
					while (!cell.empty() && cell.back() == ' ')
						cell.pop_back();
					row += " " + cell + " |", cells++;
				}
				md += row + "\n";
				if (header)
				{
					md += "|";
					for (size_t k = 0; k < cells; k++)
						md += " --- |";
					md += "\n";
					header = false;
				}
			}
			if (!md.empty())
				_b->text(_b->rect(f.x, f.y, f.w, f.h), 0.0f, md, size > 0 ? size : _b->length(18.0 * emu_per_point), text_default(), model::TextWidget::Align::Left, "");
		}

		void Pptx::read_tree(const Node& t, const Xf& xf)
		{
			for (const Node& c : t.children)
			{
				if (c.name == "p:sp")
					read_shape(c, xf);
				else if (c.name == "p:pic")
					read_picture(c, xf);
				else if (c.name == "p:cxnSp")
					read_connector(c, xf);
				else if (c.name == "p:graphicFrame")
				{
					if (c.find("a:tbl"))
						read_table(c, xf);
					else
						_skipped++;
				}
				else if (c.name == "p:grpSp")
				{
					const Node* x = c.path({ "p:grpSpPr", "a:xfrm" });
					const Node* off = x ? x->child("a:off") : nullptr, * ext = x ? x->child("a:ext") : nullptr;
					const Node* co = x ? x->child("a:chOff") : nullptr, * ce = x ? x->child("a:chExt") : nullptr;
					Xf g = xf;
					if (off && ext && co && ce && number(ce, "cx") > 0 && number(ce, "cy") > 0)
					{
						const double rx = number(ext, "cx") / number(ce, "cx"), ry = number(ext, "cy") / number(ce, "cy");
						g.ox = xf.ox + xf.sx * (number(off, "x") - number(co, "x") * rx);
						g.oy = xf.oy + xf.sy * (number(off, "y") - number(co, "y") * ry);
						g.sx = xf.sx * rx, g.sy = xf.sy * ry;
					}
					read_tree(c, g);
				}
			}
		}

		std::string Pptx::notes_of(const std::string& path)
		{
			for (const auto& r : relations(path))
			{
				if (!ends_with(r.second.type, "notesSlide"))
					continue;
				const Node* notes = part(r.second.target);
				const Node* t = notes ? notes->find("p:spTree") : nullptr;
				std::string out;
				for (const Node* sp : t ? t->all("p:sp") : std::vector<const Node*>())
				{
					const Node* body = sp->child("p:txBody");
					if (placeholder(*sp).type != "body" || !body)
						continue;
					for (const Node* p : body->all("a:p"))
					{
						std::string line;
						for (const Node& run : p->children)
							if (const Node* tn = run.name == "a:r" ? run.child("a:t") : nullptr)
								line += tn->content();
						out += (out.empty() ? "" : "\n") + line;
					}
				}
				return out;
			}
			return "";
		}

		void Pptx::read_slide(const std::string& path, bool hidden)
		{
			const Node* root = part(path);
			if (!root)
				return;
			_rels = relations(path);
			_layout = nullptr;
			for (const auto& r : _rels)
				if (ends_with(r.second.type, "slideLayout"))
					_layout = part(r.second.target);
			uint32_t bg = background(root);
			if (!bg)
				bg = background(_layout);
			if (!bg)
				bg = background(_master);
			if (!bg)
			{
				const auto m = _clr_map.find("bg1");
				const auto s = _scheme.find(m != _clr_map.end() ? m->second : "lt1");
				bg = s != _scheme.end() ? s->second : 0xFFFFFFFF;
			}
			model::Slide& slide = _b->add_slide(bg);
			slide.visible = !hidden;
			if (const Node* t = root->find("p:spTree"))
				read_tree(*t, Xf());
			_p.slides.back().notes = notes_of(path);
		}

		bool Pptx::run(std::string& error)
		{
			const Node* doc = part("ppt/presentation.xml");
			const Node* root = doc ? doc->child("p:presentation") : nullptr;
			const Node* size = root ? root->child("p:sldSz") : nullptr;
			if (!root || !size)
				return error = "not a PowerPoint presentation", false;
			const Relations rels = relations("ppt/presentation.xml");
			// the theme and the colour map come from the first master
			std::string master_path;
			if (const Node* list = root->child("p:sldMasterIdLst"); list && !list->children.empty())
				if (const auto it = rels.find(list->children.front().attr("r:id")); it != rels.end())
					master_path = it->second.target;
			_master = master_path.empty() ? nullptr : part(master_path);
			read_theme(master_path);
			_b = std::make_unique<Builder>(_p, number(size, "cx", 12192000), number(size, "cy", 6858000));
			if (const Node* core = part("docProps/core.xml"))
				if (const Node* title = core->find("dc:title"))
					_p.title = title->content();
			const Node* list = root->child("p:sldIdLst");
			for (const Node* id : list ? list->all("p:sldId") : std::vector<const Node*>())
			{
				const auto it = rels.find(id->attr("r:id"));
				if (it == rels.end() || it->second.target.empty())
					continue;
				const Node* slide = part(it->second.target);
				const Node* s = slide ? slide->child("p:sld") : nullptr;
				read_slide(it->second.target, s && s->attr("show") == "0");
			}
			if (_p.slides.empty())
				return error = "the presentation has no slide", false;
			if (_skipped)
				Logger::log("PowerPoint import: " + std::to_string(_skipped) + " element(s) left out (charts, diagrams, pictures of another format)");
			return true;
		}
	}

	bool import_pptx(const std::string& file, const std::string& scratch, model::Presentation& out, std::string& error)
	{
		if (!zip::unpack(file, scratch, "[Content_Types].xml", error))
			return false;
		return Pptx(scratch, out).run(error);
	}

	model::ShapeWidget::Kind preset_shape(const std::string& preset, int& sides, float& round)
	{
		return geometry(preset, sides, round);
	}
}
