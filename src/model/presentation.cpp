// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/presentation.h"
#include "model/widgets/form.h"
#include "imgui_app_platform.h"
#include "model/widgets/content.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/data.h"
#include <map>
#include <algorithm>
#include <ctime>
#include <filesystem>

namespace platform = imgui_app::platform;

namespace model
{
	// std::filesystem path from UTF-8 (on Windows a narrow string would be read in the ANSI code page)
	static std::filesystem::path fs_path(const std::string& utf8)
	{
		return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
	}

	Slide Slide::clone() const
	{
		Slide copy;
		copy.title = title;
		copy.notes = notes, copy.opens = opens;
		copy.x = x, copy.y = y, copy.width = width, copy.height = height, copy.placed = placed, copy.center = center;
		copy.free_placement = free_placement;
		copy.level = level, copy.angle = angle, copy.scale = scale;
		copy.transition = transition;
		copy.visible = visible, copy.locked = locked, copy.still = still;
		copy.wire_style = wire_style, copy.wire_labels = wire_labels;
		copy.guides[0] = guides[0], copy.guides[1] = guides[1];
		for (const auto& w : widgets)
			copy.widgets.push_back(w->clone());
		return copy;
	}

	static const char* const layout_names[] = { "wheel", "snake", "line", "grid", "free", "star", "spiral", "tree", "nested", "rectangle" };
	static const char* const shape_names[] = { "disc", "square", "none" };
	static const char* const background_mode_names[] = { "stretch", "fill", "tile", "center" };

	const char* Presentation::layout_name(LayoutKind kind) { return layout_names[(int)kind]; }
	const char* Presentation::shape_name(SlideShape shape) { return shape_names[(int)shape]; }
	const char* Presentation::background_mode_name(BackgroundMode mode) { return background_mode_names[(int)mode]; }

	// Index of a name in a list, `fallback` when unknown (a newer version may add names)
	template <size_t N>
	static int index_of(const std::string& name, const char* const (&names)[N], int fallback)
	{
		for (size_t i = 0; i < N; i++)
			if (name == names[i])
				return (int)i;
		return fallback;
	}

	// Calls f on every text widget of the slides
	template <typename F>
	static void for_each_text(std::vector<Slide>& slides, F f)
	{
		for (Slide& s : slides)
			for (auto& w : s.widgets)
				if (w->type() == WidgetType::Text)
					f(static_cast<TextWidget&>(*w));
	}

	int Presentation::slide_of(int id) const
	{
		for (int i = 0; id > 0 && i < (int)slides.size(); i++)
			if (slides[i].id == id)
				return i;
		return -1;
	}

	void Presentation::take_data(const Presentation& from)
	{
		script_data = from.script_data;
		projects = from.projects;
		std::map<std::string, const PollWidget*> polls;
		for (const Slide& slide : from.slides)
			for (const auto& w : slide.widgets)
				if (w->type() == WidgetType::Poll)
					polls[static_cast<const PollWidget&>(*w).id] = static_cast<const PollWidget*>(w.get());
		for (Slide& slide : slides)
			for (auto& w : slide.widgets)
				if (w->type() == WidgetType::Poll)
					if (const auto found = polls.find(static_cast<PollWidget&>(*w).id); found != polls.end())
						static_cast<PollWidget&>(*w).counts = found->second->counts;
	}

	int Presentation::identify(int index)
	{
		if (!slides[index].id)
		{
			int last = 0;
			for (const Slide& s : slides)
			{
				last = std::max(last, s.id);
				for (const SlideLink& l : s.links)
					last = std::max(last, l.to);
			}
			for (const Application& a : apps)
				last = std::max(last, a.slide);
			slides[index].id = last + 1;
		}
		return slides[index].id;
	}

	int Presentation::link_slides(int from, int to)
	{
		const int n = (int)slides.size();
		if (from < 0 || from >= n || to < 0 || to >= n || from == to)
			return -1;
		identify(to);
		std::vector<SlideLink>& links = slides[from].links;
		for (int i = 0; i < (int)links.size(); i++)
			if (links[i].to == slides[to].id)
				return i;
		SlideLink link;
		if (!links.empty())
			link = links.back();						// the same look as the one before
		link.to = slides[to].id;
		links.push_back(link);
		return (int)links.size() - 1;
	}

	void Presentation::clean_links()
	{
		for (Slide& s : slides)
			std::erase_if(s.links, [&](const SlideLink& l) { return slide_of(l.to) < 0; });
	}

	static void apply(const TextStyle& style, TextWidget& text)
	{
		text.font = style.font;
		text.size = style.size;
		text.color = style.color;
		text.align = style.align;
	}

	TextStyle* Presentation::style(const std::string& name)
	{
		for (TextStyle& s : styles)
			if (s.name == name)
				return &s;
		return nullptr;
	}

	bool has_look(const Widget& w)
	{
		const WidgetType t = w.type();
		return t == WidgetType::Shape || t == WidgetType::Instrument || t == WidgetType::Control || t == WidgetType::Block || t == WidgetType::Code;
	}

	bool copy_look(const Widget& from, Widget& to)
	{
		if (from.type() != to.type())
			return false;
		bool changed = false;
		// copies the members named, from a source of the same class
		auto give = [&](auto& target, auto... member)
		{
			const auto& source = static_cast<const std::remove_reference_t<decltype(target)>&>(from);
			((changed |= !(target.*member == source.*member), target.*member = source.*member), ...);
		};
		switch (to.type())
		{
		case WidgetType::Text:
			give(static_cast<TextWidget&>(to), &TextWidget::style, &TextWidget::font, &TextWidget::size, &TextWidget::color, &TextWidget::align);
			break;
		case WidgetType::Shape:
			give(static_cast<ShapeWidget&>(to), &ShapeWidget::fill, &ShapeWidget::stroke, &ShapeWidget::stroke_width, &ShapeWidget::dash,
				&ShapeWidget::radius, &ShapeWidget::text_size, &ShapeWidget::text_color, &ShapeWidget::head_size);
			break;
		case WidgetType::Instrument:
			give(static_cast<InstrumentWidget&>(to), &InstrumentWidget::color, &InstrumentWidget::accent, &InstrumentWidget::background);
			break;
		case WidgetType::Control:
			give(static_cast<ControlWidget&>(to), &ControlWidget::color, &ControlWidget::accent, &ControlWidget::background);
			break;
		case WidgetType::Block:
			give(static_cast<BlockWidget&>(to), &BlockWidget::accent);
			break;
		case WidgetType::Code:
			give(static_cast<CodeWidget&>(to), &CodeWidget::size);
			break;
		default:
			break;
		}
		return changed;
	}

	const WidgetStyle* Presentation::widget_style(const std::string& name, WidgetType type) const
	{
		for (const WidgetStyle& s : widget_styles)
			if (s.name == name && s.look->type() == type)
				return &s;
		return nullptr;
	}

	void Presentation::add_widget_style(Widget& from, const std::string& base)
	{
		// a name is taken whatever the type
		auto taken = [&](const std::string& n) { return std::any_of(widget_styles.begin(), widget_styles.end(), [&](const WidgetStyle& s) { return s.name == n; }); };
		std::string name = base;
		for (int i = 2; taken(name); i++)
			name = base + " " + std::to_string(i);
		from.widget_style = name;
		widget_styles.push_back({ name, from.clone() });
	}

	void Presentation::update_widget_style(const Widget& from)
	{
		for (WidgetStyle& s : widget_styles)
			if (s.name == from.widget_style && s.look->type() == from.type())
				s.look = from.clone();
		apply_styles();
	}

	void Presentation::remove_widget_style(const std::string& name)
	{
		std::erase_if(widget_styles, [&](const WidgetStyle& s) { return s.name == name; });
		apply_styles();
	}

	void Presentation::apply_styles()
	{
		for (Slide& slide : slides)
			for (auto& w : slide.widgets)
				if (!w->widget_style.empty())
				{
					if (const WidgetStyle* s = widget_style(w->widget_style, w->type()))
						copy_look(*s->look, *w);
					else
						w->widget_style.clear();
				}
		for_each_text(slides, [&](TextWidget& t) {
			if (t.style.empty())
				return;
			if (const TextStyle* s = style(t.style))
				apply(*s, t);
			else
				t.style.clear();
		});
	}

	void Presentation::add_style(TextWidget& from, const std::string& base)
	{
		std::string name = base;
		for (int i = 2; style(name); i++)
			name = base + " " + std::to_string(i);
		styles.push_back({ name, from.font, from.size, from.color, from.align });
		from.style = name;
	}

	void Presentation::update_style(const TextWidget& from)
	{
		TextStyle* s = style(from.style);
		if (!s)
			return;
		s->font = from.font, s->size = from.size, s->color = from.color, s->align = from.align;
		apply_styles();
	}

	bool Presentation::rename_style(const std::string& name, const std::string& new_name)
	{
		TextStyle* s = style(name);
		if (!s || new_name.empty() || style(new_name))
			return false;
		const std::string old = s->name;			// `name` may refer to the string changed below
		for_each_text(slides, [&](TextWidget& t) {
			if (t.style == old)
				t.style = new_name;
		});
		s->name = new_name;
		return true;
	}

	void Presentation::remove_style(const std::string& name)
	{
		const std::string old = name;				// `name` may refer to a string cleared below
		for_each_text(slides, [&](TextWidget& t) {
			if (t.style == old)
				t.style.clear();
		});
		std::erase_if(styles, [&](const TextStyle& s) { return s.name == old; });
	}

	bool Presentation::inside(const std::string& relative)
	{
		if (relative.empty() || relative[0] == '/' || relative[0] == '\\' || relative.find(':') != std::string::npos)
			return false;
		for (size_t at = 0; at <= relative.size();)
		{
			const size_t end = std::min(relative.find_first_of("/\\", at), relative.size());
			if (relative.compare(at, end - at, "..") == 0)
				return false;
			at = end + 1;
		}
		return true;
	}

	static void bound(json::Value& v, double limit)
	{
		static constexpr double drawn = 1e7, measured = 1e15;
		if (v.type == json::Value::Number)
			v.number = std::clamp(v.number, -limit, limit);
		if (v.type == json::Value::Object)
			if (const std::string type = v.str("type"); !type.empty())
			{
				limit = drawn;
				for (const char* t : { "instrument", "control", "block", "data", "form", "connection" })
					if (type == t)
						limit = measured;
			}
		for (json::Value& i : v.items)
			bound(i, limit);
		for (auto& [key, member] : v.members)
			bound(member, key == "frame" || key == "highlight" ? drawn : limit);
	}

	void bound_numbers(json::Value& value)
	{
		bound(value, 1e7);
	}

	std::string Presentation::path_of(const std::string& relative) const
	{
		// the paths come from the file, which may come from anyone
		if (!_folder.empty() && !inside(relative))
			return {};
		return platform::combine(_folder, relative);
	}

	bool Presentation::load(const std::string& folder, std::string& error)
	{
		std::string text;
		if (!platform::read_text(platform::combine(folder, file_name), text))
		{
			error = "cannot read " + platform::combine(folder, file_name);
			return false;
		}
		json::Value root;
		if (!json::parse(text, root) || root.type != json::Value::Object)
		{
			error = "invalid JSON in " + platform::combine(folder, file_name);
			return false;
		}

		bound_numbers(root);
		Presentation p;
		p.read(root);
		p._folder = folder;
		*this = std::move(p);
		return true;
	}

	static constexpr std::pair<const char*, std::string Meta::*> meta_texts[] = {
		{ "author", &Meta::author }, { "organization", &Meta::organization }, { "description", &Meta::description }, { "comment", &Meta::comment },
		{ "copyright", &Meta::copyright }, { "license", &Meta::license }, { "version", &Meta::version }, { "keywords", &Meta::keywords },
		{ "sources", &Meta::sources }, { "created", &Meta::created }, { "modified", &Meta::modified } };

	void Meta::read(const json::Value& v)
	{
		*this = Meta();
		for (const auto& [key, value] : v.members)
		{
			const auto known = std::find_if(std::begin(meta_texts), std::end(meta_texts), [&](const auto& t) { return key == t.first; });
			if (known == std::end(meta_texts))
			{
				if (key != "dates")
					other.set(key, value);
			}
			else if (value.type == json::Value::String)
				this->*known->second = value.string;
		}
	}

	json::Value Meta::to_json() const
	{
		json::Value v = json::Value::object();
		for (const auto& [key, text] : meta_texts)
			if (!(this->*text).empty())
				v.set(key, this->*text);
		for (const auto& [key, value] : other.members)
			v.set(key, value);
		return v;
	}

	std::string Meta::today()
	{
		const std::time_t now = std::time(nullptr);
		std::tm local{};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif
		char text[16];
		std::strftime(text, sizeof(text), "%Y-%m-%d", &local);
		return text;
	}

	void Presentation::read(const json::Value& root)
	{
		Presentation& p = *this;
		p.slides.clear();
		p.title = root.str("title");
		p.sample_type = root.str("sample_type");
		if (!root.str("language").empty())
			p.language = root.str("language");
		p.layout = (LayoutKind)index_of(root.str("layout"), layout_names, (int)LayoutKind::Wheel);
		p.layout_columns = (int)root.num("columns", 0);
		p.layout_spacing = (float)root.num("spacing", p.layout_spacing);
		p.slide_shape = (SlideShape)index_of(root.str("slide_shape"), shape_names, (int)SlideShape::Disc);
		p.slide_diameter = (float)root.num("slide_diameter", p.slide_diameter);
		p.wheel_radius = (float)root.num("wheel_radius", p.wheel_radius);
		p.slide_color = color_from_text(root.str("slide_color"), p.slide_color);
		p.title_color = color_from_text(root.str("title_color"), p.title_color);
		p.title_scale = std::clamp((float)root.num("title_scale", p.title_scale), 0.2f, 10.0f);
		p.slide_border = (float)root.num("slide_border", p.slide_border);
		p.slide_border_color = color_from_text(root.str("slide_border_color"), p.slide_border_color);
		p.ring = (float)root.num("ring", p.ring);
		p.ring_color = color_from_text(root.str("ring_color"), p.ring_color);
		p.highlight.read(root, "highlight_");
		p.free_links = root.flag("free_links", p.free_links);
		p.slide_numbers = root.flag("slide_numbers", p.slide_numbers);
		p.talk_wires = wire_mode_from_json(root.get("talk_wires"), p.talk_wires);
		for (const json::Value& name : root.get("hidden_layers").items)
			p.hidden_layers.insert(name.string);
		for (const json::Value& name : root.get("locked_layers").items)
			p.locked_layers.insert(name.string);
		p.loop = root.flag("loop", p.loop);
		p.autostart = root.flag("autostart", p.autostart);
		p.full_script = root.flag("full_script", p.full_script);
		p.duration = (float)root.num("duration", 0.0);
		p.after = root.str("after");
		p.theme = root.str("theme");
		p.before = root.str("before");
		p.tree_across = root.flag("tree_across", p.tree_across);
		p.background_image = root.str("background_image");
		p.background_mode = (BackgroundMode)index_of(root.str("background_mode"), background_mode_names, (int)BackgroundMode::Fill);
		p.background_opacity = std::clamp((float)root.num("background_opacity", 1.0), 0.0f, 1.0f);
		p.transition = transition_from_name(root.str("transition"), p.transition);
		if (p.transition == Transition::Default)
			p.transition = Transition::Fly;
		p.transition_duration = (float)root.num("transition_duration", p.transition_duration);
		const std::vector<json::Value>& curve = root.get("transition_curve").items;
		if (p.transition_curve.set = curve.size() == 4; p.transition_curve.set)
		{
			p.transition_curve.x1 = (float)std::clamp(curve[0].number, 0.0, 1.0);
			p.transition_curve.y1 = std::clamp((float)curve[1].number, Curve::min_y, Curve::max_y);
			p.transition_curve.x2 = (float)std::clamp(curve[2].number, 0.0, 1.0);
			p.transition_curve.y2 = std::clamp((float)curve[3].number, Curve::min_y, Curve::max_y);
		}
		p.opening = opening_from_name(root.str("opening"), Opening::None);
		p.opening_duration = std::clamp((float)root.num("opening_duration", p.opening_duration), 0.5f, 20.0f);
		p.script_data = root.str("script_data");
		p.initial_values.clear();
		for (const auto& [name, value] : root.get("initial_values").members)
			if (value.type == json::Value::String)
				p.initial_values[name] = value.string;
		p.channel_rules.clear();
		for (const auto& [name, value] : root.get("channel_rules").members)
			if (value.type == json::Value::String)
				p.channel_rules[name] = value.string;
		p.channel_limits.clear();
		for (const auto& [name, value] : root.get("channel_limits").members)
			if (value.items.size() == 2)
				p.channel_limits[name] = { std::max(value.items[0].number, 0.0), std::max(value.items[1].number, 0.0) };
		p.model_file = root.str("model");
		p.app_mode = root.flag("app_mode");
		p.apps.clear();
		p.translations.clear();
		p.text_languages.clear();
		for (const auto& value : root.get("languages").items)
			if (!value.str("code").empty())
				p.text_languages.push_back({ value.str("code"), value.str("name") });
		for (const auto& [language, texts] : root.get("translations").members)
			for (const auto& [key, text] : texts.members)
				p.translations[language][key] = text.string;
		// translations written without a declared list: their languages
		if (p.text_languages.empty())
			for (const auto& [language, texts] : p.translations)
				p.text_languages.push_back({ language, language });
		for (const auto& value : root.get("apps").items)
			if (const int slide = (int)value.num("slide"); slide > 0)
				p.apps.push_back({ value.str("name"), slide, value.flag("at_start"), value.flag("fixed") });
		p.projects.clear();
		for (const auto& value:root.get("projects").items) { auto project=Project::read(value); if(project.id>0 && !p.project(project.id)) p.projects.push_back(std::move(project)); }
		p.meta.read(root.get("meta"));
		p.styles.clear();
		for (const json::Value& v : root.get("styles").items)
		{
			TextStyle s;
			s.name = v.str("name");
			if (s.name.empty() || p.style(s.name))
				continue;
			s.font = v.str("font");
			s.size = (float)v.num("size", s.size);
			s.color = color_from_text(v.str("color"), s.color);
			s.align = TextWidget::align_from_name(v.str("align"), s.align);
			p.styles.push_back(std::move(s));
		}
		p.widget_styles.clear();
		for (const json::Value& v : root.get("widget_styles").items)
			if (auto look = Widget::from_json(v.get("look")); look && !v.str("name").empty())
				p.widget_styles.push_back({ v.str("name"), std::move(look) });
		for (const json::Value& s : root.get("slides").items)
			p.slides.push_back(Slide::from_json(s));
		p.apply_styles();
	}

	Slide Slide::from_json(const json::Value& s)
	{
		Slide slide;
		slide.title = s.str("title");
		slide.notes = s.str("notes");
		slide.routes = s.str("routes");
		slide.rehearsed = (float)s.num("rehearsed", 0.0);
		for (const json::Value& v : s.get("comments").items)
		{
			Comment c;
			c.x = (float)v.num("x", 0.0), c.y = (float)v.num("y", 0.0);
			c.done = v.flag("done");
			for (const json::Value& m : v.get("messages").items)
				c.messages.push_back({ m.str("author"), m.str("date"), m.str("text") });
			if (!c.messages.empty())
				slide.comments.push_back(std::move(c));
		}
		slide.opens = s.str("opens");
		slide.transition = transition_from_name(s.str("transition"), Transition::Default);
		slide.id = std::max((int)s.num("id", 0.0), 0);
		slide.wire_style = std::clamp((int)s.num("wire_style", -1.0), -1, 3);
		slide.wire_labels = std::clamp((int)s.num("wire_labels", -1.0), -1, 1);
		for (int axis = 0; axis < 2; axis++)
			for (const json::Value& v : s.get(axis == 0 ? "guides_x" : "guides_y").items)
				if (v.type == json::Value::Number)
					slide.guides[axis].push_back((float)v.number);
		for (const json::Value& v : s.get("links").items)
		{
			SlideLink l;
			l.to = (int)v.num("to", 0.0);
			if (l.to <= 0)
				continue;
			l.bend = std::clamp((float)v.num("bend", l.bend), -1.0f, 1.0f);
			l.color = color_from_text(v.str("color"), l.color);
			l.width = std::clamp((float)v.num("width", l.width), 0.0f, 1000.0f);
			l.dash = ShapeWidget::dash_from_name(v.str("dash"), l.dash);
			l.heads[0] = ShapeWidget::head_from_name(v.str("head_start"), l.heads[0]);
			l.heads[1] = ShapeWidget::head_from_name(v.str("head_end"), l.heads[1]);
			slide.links.push_back(l);
		}
		slide.visible = s.flag("visible", true);
		slide.locked = s.flag("locked", false);
		slide.still = s.flag("still", false);
		slide.center = s.flag("center", false);
		slide.gravity = std::clamp((float)s.num("gravity", slide.gravity), -100.0f, 100.0f);
		slide.closed = s.flag("closed", true);
		slide.level = std::clamp((int)s.num("level", 1.0), 1, 20);
		slide.angle = (float)s.num("angle", 0.0);
		slide.scale = std::clamp((float)s.num("scale", 1.0), min_scale, max_scale);
		slide.free_placement = s.str("placement") == "free";
		slide.width = (float)std::clamp(s.num("width", 0.0), 0.0, 10000.0);
		slide.height = (float)std::clamp(s.num("height", 0.0), 0.0, 10000.0);
		slide.placed = s.get("x").type == json::Value::Number && s.get("y").type == json::Value::Number;
		slide.x = (float)s.num("x", 0.0), slide.y = (float)s.num("y", 0.0);
		for (const json::Value& w : s.get("widgets").items)
			if (auto widget = Widget::from_json(w))			// an unknown type (newer version) is skipped
				slide.widgets.push_back(std::move(widget));
		return slide;
	}

	json::Value Slide::to_json() const
	{
		json::Value list = json::Value::array();
		for (const auto& w : widgets)
			list.add(w->to_json());
		json::Value slide = json::Value::object().set("title", title).set("notes", notes);
		if (!routes.empty())
			slide.set("routes", routes);
		if (placed)
			slide.set("x", x).set("y", y);
		if (width > 0.0f)
			slide.set("width", width);
		if (height > 0.0f)
			slide.set("height", height);
		if (free_placement)
			slide.set("placement", "free");
		if (rehearsed > 0.0f)
			slide.set("rehearsed", std::round(rehearsed * 10.0f) / 10.0f);
		json::Value notes_list = json::Value::array();
		for (const Comment& c : comments)
		{
			if (c.messages.empty())
				continue;
			json::Value messages = json::Value::array();
			for (const Comment::Message& m : c.messages)
				messages.add(json::Value::object().set("author", m.author).set("date", m.date).set("text", m.text));
			json::Value v = json::Value::object().set("x", std::round(c.x)).set("y", std::round(c.y));
			if (c.done)
				v.set("done", true);
			notes_list.add(v.set("messages", messages));
		}
		if (!notes_list.items.empty())
			slide.set("comments", notes_list);
		if (!visible)
			slide.set("visible", false);
		if (locked)
			slide.set("locked", true);
		if (still)
			slide.set("still", true);
		if (center)
			slide.set("center", true);
		if (gravity != Slide().gravity)
			slide.set("gravity", gravity);
		if (!closed)
			slide.set("closed", false);
		if (!opens.empty())
			slide.set("opens", opens);
		if (id)
			slide.set("id", id);
		if (!links.empty())
		{
			json::Value lines = json::Value::array();
			for (const SlideLink& l : links)
				lines.add(json::Value::object().set("to", l.to).set("bend", std::round(l.bend * 1000.0) / 1000.0).set("color", color_to_text(l.color)).set("width", l.width)
					.set("dash", ShapeWidget::dash_name(l.dash)).set("head_start", ShapeWidget::head_name(l.heads[0]))
					.set("head_end", ShapeWidget::head_name(l.heads[1])));
			slide.set("links", std::move(lines));
		}
		if (level != 1)
			slide.set("level", level);
		if (angle != 0.0f)
			slide.set("angle", angle);
		if (scale != 1.0f)
			slide.set("scale", scale);
		if (transition != Transition::Default)
			slide.set("transition", transition_name(transition));
		if (wire_style >= 0)
			slide.set("wire_style", wire_style);
		if (wire_labels >= 0)
			slide.set("wire_labels", wire_labels);
		for (int axis = 0; axis < 2; axis++)
			if (!guides[axis].empty())
			{
				json::Value lines = json::Value::array();
				for (const float at : guides[axis])
					lines.add(json::Value::of((double)at));
				slide.set(axis == 0 ? "guides_x" : "guides_y", std::move(lines));
			}
		slide.set("widgets", std::move(list));
		return slide;
	}

	std::string Presentation::import_asset(const std::string& source, std::string& error)
	{
		if (_folder.empty())
		{
			error = "the presentation has no folder yet";
			return "";
		}
		// a name not used yet in assets/: "photo.png", then "photo-2.png"...
		const std::string name = platform::file_name(source);
		const size_t dot = name.rfind('.');
		const std::string stem = dot == std::string::npos ? name : name.substr(0, dot), ext = dot == std::string::npos ? "" : name.substr(dot);
		std::string relative = std::string(assets_folder) + "/" + name;
		for (int i = 2; platform::exists(path_of(relative)); i++)
			relative = std::string(assets_folder) + "/" + stem + "-" + std::to_string(i) + ext;
		platform::make_directories(path_of(assets_folder));
		std::error_code ec;
		std::filesystem::copy_file(fs_path(source), fs_path(path_of(relative)), ec);
		if (ec)
		{
			error = "cannot copy " + source + ": " + ec.message();
			return "";
		}
		return relative;
	}

	json::Value Presentation::to_json() const
	{
		json::Value root = json::Value::object();
		if (!sample_type.empty())
			root.set("sample_type", sample_type);
		root.set("format", format_version).set("title", title).set("language", language)
			.set("layout", layout_name(layout)).set("columns", layout_columns).set("spacing", layout_spacing)
			.set("slide_shape", shape_name(slide_shape)).set("slide_diameter", slide_diameter)
			.set("wheel_radius", wheel_radius).set("slide_color", color_to_text(slide_color)).set("title_color", color_to_text(title_color))
				.set("title_scale", title_scale)
			.set("slide_border", slide_border).set("slide_border_color", color_to_text(slide_border_color))
			.set("ring", ring).set("ring_color", color_to_text(ring_color));
		highlight.write(root, "highlight_");
		if (tree_across)
			root.set("tree_across", true);
		if (loop)
			root.set("loop", true);
		if (autostart)
			root.set("autostart", true);
		if (full_script)
			root.set("full_script", true);
		if (duration > 0.0f)
			root.set("duration", duration);
		if (!after.empty())
			root.set("after", after);
		if (!theme.empty())
			root.set("theme", theme);
		if (!before.empty())
			root.set("before", before);
		root.set("free_links", free_links).set("slide_numbers", slide_numbers).set("talk_wires", wire_mode_json(talk_wires))
			.set("background_image", background_image).set("background_mode", background_mode_names[(int)background_mode])
			.set("background_opacity", background_opacity)
			.set("transition", transition_name(transition)).set("transition_duration", transition_duration)
			.set("opening", opening_name(opening)).set("opening_duration", opening_duration);
		for (const auto& [key, names] : { std::pair{ "hidden_layers", &hidden_layers }, std::pair{ "locked_layers", &locked_layers } })
			if (!names->empty())
			{
				json::Value list = json::Value::array();
				for (const std::string& name : *names)
					list.add(json::Value::of(name));
				root.set(key, std::move(list));
			}
		if (transition_curve.set)
		{
			json::Value curve = json::Value::array();
			for (const float v : { transition_curve.x1, transition_curve.y1, transition_curve.x2, transition_curve.y2 })
				curve.add(json::Value::of(std::round(v * 1000.0) / 1000.0));
			root.set("transition_curve", curve);
		}
		if (json::Value info = meta.to_json(); !info.members.empty())
			root.set("meta", std::move(info));
		// a text: every number is read back as it was
		if (!script_data.empty())
			root.set("script_data", script_data);
		if (!initial_values.empty())
		{
			json::Value values = json::Value::object();
			for (const auto& [name, value] : initial_values)
				values.set(name, value);
			root.set("initial_values", std::move(values));
		}
		if (!channel_rules.empty())
		{
			json::Value values = json::Value::object();
			for (const auto& [name, rule] : channel_rules)
				values.set(name, rule);
			root.set("channel_rules", std::move(values));
		}
		if (!channel_limits.empty())
		{
			json::Value values = json::Value::object();
			for (const auto& [name, limit] : channel_limits)
				values.set(name, json::Value::array().add(json::Value::of(limit[0])).add(json::Value::of(limit[1])));
			root.set("channel_limits", std::move(values));
		}
		if (!model_file.empty())
			root.set("model", model_file);
		if (app_mode)
			root.set("app_mode", true);
		if (!text_languages.empty())
		{
			json::Value values = json::Value::array();
			for (const auto& [code, name] : text_languages)
				values.add(json::Value::object().set("code", code).set("name", name));
			root.set("languages", std::move(values));
		}
		if (!translations.empty())
		{
			json::Value languages = json::Value::object();
			for (const auto& [language, texts] : translations)
			{
				json::Value values = json::Value::object();
				for (const auto& [key, text] : texts)
					values.set(key, json::Value::of(text));
				languages.set(language, std::move(values));
			}
			root.set("translations", std::move(languages));
		}
		if (!apps.empty())
		{
			json::Value values = json::Value::array();
			for (const Application& a : apps)
				values.add(json::Value::object().set("name", a.name).set("slide", a.slide).set("at_start", a.at_start).set("fixed", a.fixed));
			root.set("apps", std::move(values));
		}
		if (!projects.empty()) { json::Value values=json::Value::array(); for(const auto& p:projects) values.add(p.to_json()); root.set("projects",values); }
		json::Value styles_value = json::Value::array();
		for (const TextStyle& s : styles)
			styles_value.add(json::Value::object().set("name", s.name).set("font", s.font).set("size", s.size)
				.set("color", color_to_text(s.color)).set("align", TextWidget::align_name(s.align)));
		root.set("styles", std::move(styles_value));
		if (!widget_styles.empty())
		{
			json::Value values = json::Value::array();
			for (const WidgetStyle& s : widget_styles)
				values.add(json::Value::object().set("name", s.name).set("look", s.look->to_json()));
			root.set("widget_styles", std::move(values));
		}
		json::Value slides_value = json::Value::array();
		for (const Slide& s : slides)
			slides_value.add(s.to_json());
		root.set("slides", std::move(slides_value));
		return root;
	}

	bool Presentation::save(const std::string& folder, std::string& error)
	{
		// saved elsewhere: the assets go along
		if (!_folder.empty() && folder != _folder && platform::is_directory(path_of(assets_folder)))
		{
			platform::make_directories(folder);		// the copy below does not create the parents
			std::error_code ec;
			std::filesystem::copy(fs_path(path_of(assets_folder)), fs_path(platform::combine(folder, assets_folder)),
				std::filesystem::copy_options::recursive | std::filesystem::copy_options::skip_existing, ec);
			if (ec)
			{
				error = "cannot copy the assets to " + folder + ": " + ec.message();
				return false;
			}
		}
		// and the Python modules, the newer ones replacing those of the folder
		if (!_folder.empty() && folder != _folder && platform::is_directory(path_of("packages")))
		{
			platform::make_directories(folder);
			std::error_code ec;
			std::filesystem::copy(fs_path(path_of("packages")), fs_path(platform::combine(folder, "packages")),
				std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
			if (ec)
			{
				error = "cannot copy the packages to " + folder + ": " + ec.message();
				return false;
			}
		}
		platform::make_directories(platform::combine(folder, assets_folder));
		// so do the files of the File instruments
		if (!_folder.empty() && folder != _folder)
			for (const auto& slide : slides)
				for (const auto& widget : slide.widgets)
					if (widget->type() == WidgetType::Instrument)
					{
						const std::string& file = static_cast<const InstrumentWidget&>(*widget).file;
						std::error_code ec;
						if (!file.empty() && inside(file) && std::filesystem::is_regular_file(fs_path(path_of(file)), ec))
						{
							const std::filesystem::path to = fs_path(platform::combine(folder, file));
							std::filesystem::create_directories(to.parent_path(), ec);
							std::filesystem::copy_file(fs_path(path_of(file)), to, std::filesystem::copy_options::skip_existing, ec);
						}
					}
		const std::string path = platform::combine(folder, file_name);
		if (!platform::write_text(path, json::dump(to_json()) + "\n"))
		{
			error = "cannot write " + path;
			return false;
		}
		_folder = folder;
		return true;
	}
}
