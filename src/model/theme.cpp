// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/theme.h"
#include "model/presentation.h"
#include "model/widgets/content.h"
#include "model/widgets/drawing.h"
#include "model/widgets/generative.h"
#include "model/widgets/physics.h"
#include "model/widgets/clock.h"
#include "model/widgets/data.h"
#include <cmath>

namespace model
{
	const std::vector<Theme>& themes()
	{
		static const std::vector<Theme> all = {
			{ "evisto", 0x2A2E38, 0x000000, 0x454B5A, 0xEBEBF0, 0xFFFFFF, 0xAAB0BC, { 0x5AA0FF, 0x4CC38A, 0xFFC84A, 0xFF7A7A, 0xA98BF0 } },
			{ "night", 0x151A2E, 0x2E3A66, 0x2E3A66, 0xE8ECFF, 0xF2F4FF, 0x8C96B8, { 0x7AA2FF, 0x5EEAD4, 0xFDE68A, 0xF472B6, 0xC4B5FD } },
			{ "ocean", 0x0F2A3A, 0x1F5068, 0x1F5068, 0xE6F4F1, 0xF0FAF8, 0x8FB3BD, { 0x3FB8C9, 0x6CD4A2, 0xF2C14E, 0xF2785C, 0x9C8CF2 } },
			{ "forest", 0x1E2B22, 0x3C5A40, 0x3C5A40, 0xEEF2E6, 0xF4F7EF, 0x9DAE98, { 0x8DC63F, 0x4CAF7D, 0xE9C46A, 0xE76F51, 0xB8A1E3 } },
			{ "sunset", 0x2D1E2F, 0x5A3550, 0x5A3550, 0xFFEDE1, 0xFFF5EE, 0xC2A3B0, { 0xFF8C61, 0x4ECDC4, 0xFFC15E, 0xF25F5C, 0x9B5DE5 } },
			{ "mono", 0x1C1C1C, 0x3A3A3A, 0x3A3A3A, 0xF2F2F2, 0xFFFFFF, 0x9A9A9A, { 0xE6E6E6, 0xC4C4C4, 0xA6A6A6, 0x888888, 0xD5D5D5 } },
			{ "paper", 0xF6F1E7, 0xD8CFBF, 0xC9BEA9, 0x2A2520, 0x2A2520, 0x7A7064, { 0x2F6DB5, 0x2E8B57, 0xC98A12, 0xC0392B, 0x7B4FA0 } },
			{ "light", 0xFFFFFF, 0xDADDE3, 0xC5CAD3, 0x1F2430, 0x1F2430, 0x6B7280, { 0x2563EB, 0x16A34A, 0xD97706, 0xDC2626, 0x7C3AED } },
		};
		return all;
	}

	const Theme& theme_named(const std::string& name)
	{
		for (const Theme& t : themes())
			if (name == t.name)
				return t;
		return themes().front();
	}

	namespace
	{
		struct Recolor
		{
			std::vector<uint32_t> from, to;			// the roles of the two themes, in the same order

			// The colour of the new theme for an RGBA colour, its alpha kept; unchanged when no role is close
			uint32_t operator()(uint32_t rgba) const
			{
				const uint32_t rgb = rgba >> 8;
				int best = -1;
				double nearest = 14.0;				// further than that, the colour was chosen by hand
				for (size_t i = 0; i < from.size(); i++)
				{
					const double dr = (double)(rgb >> 16 & 0xFF) - (from[i] >> 16 & 0xFF), dg = (double)(rgb >> 8 & 0xFF) - (from[i] >> 8 & 0xFF),
						db = (double)(rgb & 0xFF) - (from[i] & 0xFF), d = std::sqrt(dr * dr + dg * dg + db * db);
					if (d < nearest)
						nearest = d, best = (int)i;
				}
				return best < 0 ? rgba : to[best] << 8 | (rgba & 0xFF);
			}
			void operator()(uint32_t* c) const { *c = (*this)(*c); }
		};

		// The roles a colour of a widget may have: the accents, and for a text the colours of the texts. Never the colour of
		// the slides, which a white card or a dark ink would match on another theme
		std::vector<uint32_t> roles(const Theme& t, bool texts)
		{
			std::vector<uint32_t> all = { t.accents[0], t.accents[1], t.accents[2], t.accents[3], t.accents[4] };
			if (texts)
				all.insert(all.end(), { t.text, t.title, t.muted });
			return all;
		}

		// r for the colours of texts and figures, f for fills, strokes and backgrounds
		void recolor(Widget& w, const Recolor& r, const Recolor& f)
		{
			if (w.own_highlight)
				f(&w.highlight.frame_color), f(&w.highlight.glow_color);
			switch (w.type())
			{
			case WidgetType::Text: r(&static_cast<TextWidget&>(w).color); break;
			case WidgetType::Image: f(&static_cast<ImageWidget&>(w).background); break;
			case WidgetType::Shape:
			{
				auto& s = static_cast<ShapeWidget&>(w);
				f(&s.fill), f(&s.stroke), r(&s.text_color);
				break;
			}
			case WidgetType::Drawing:
			{
				auto& d = static_cast<DrawingWidget&>(w);
				f(&d.background);
				if (d.tint & 0xFF)
					f(&d.tint);
				break;
			}
			case WidgetType::Data:
			{
				auto& d = static_cast<DataWidget&>(w);
				r(&d.color), f(&d.background);
				for (auto& s : d.y)
					if (s.color & 0xFF)
						f(&s.color);
				break;
			}
			case WidgetType::Clock:
			{
				auto& c = static_cast<ClockWidget&>(w);
				r(&c.color), f(&c.accent), f(&c.background);
				break;
			}
			case WidgetType::Generative:
			{
				auto& g = static_cast<GenerativeWidget&>(w);
				f(&g.color), f(&g.accent), f(&g.background);
				break;
			}
			case WidgetType::Physics: f(&static_cast<PhysicsWidget&>(w).background); break;
			case WidgetType::Camera: f(&static_cast<CameraWidget&>(w).border_color); break;
			default: break;							// a QR code keeps the contrast that the readers need
			}
		}
	}

	void apply_theme(Presentation& p, const Theme& to)
	{
		const Theme& from = theme_named(p.theme);
		const Recolor r{ roles(from, true), roles(to, true) }, f{ roles(from, false), roles(to, false) };
		auto set = [](uint32_t& c, uint32_t rgb) { c = rgb << 8 | (c & 0xFF); };
		set(p.slide_color, to.slide);
		set(p.slide_border_color, to.border);
		set(p.ring_color, to.ring);
		set(p.title_color, to.title);
		set(p.highlight.frame_color, to.accents[0]);
		set(p.highlight.glow_color, to.accents[2]);
		for (TextStyle& s : p.styles)
			r(&s.color);
		for (WidgetStyle& s : p.widget_styles)
		{
			auto look = s.look->clone();
			recolor(*look, r, f);
			s.look = std::move(look);
		}
		for (Slide& slide : p.slides)
		{
			for (SlideLink& l : slide.links)
				f(&l.color);
			for (auto& w : slide.widgets)
				recolor(*w, r, f);
		}
		p.theme = to.name;
		p.apply_styles();
	}
}
