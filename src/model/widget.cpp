// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "model/widget.h"
#include "common/secret.h"
#include "model/widgets/content.h"
#include "model/widgets/script.h"
#include "model/widgets/algorithm.h"
#include "model/widgets/project.h"
#include "model/widgets/media.h"
#include "model/widgets/audio.h"
#include "model/widgets/drawing.h"
#include "model/widgets/form.h"
#include "model/widgets/generative.h"
#include "model/widgets/clock.h"
#include "model/widgets/instrument.h"
#include "model/widgets/control.h"
#include "model/widgets/logic.h"
#include "model/widgets/physics.h"
#include "model/widgets/connection.h"
#include "model/widgets/data.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace model
{
	static const char* align_names[] = { "left", "center", "right" };
	static const char* type_names[] = { "text", "image", "code", "shape", "script", "media", "drawing", "data", "form", "qr", "camera", "clock", "poll", "instrument", "control", "block", "gear", "connection", "truth_table", "speaker", "audio", "algorithm", "gantt", "kanban", "generative", "physics" };

	const char* type_name(WidgetType type)
	{
		return type_names[(int)type];
	}

	std::unique_ptr<Widget> Widget::create(WidgetType type)
	{
		switch (type)
		{
		case WidgetType::Text: return std::make_unique<TextWidget>();
		case WidgetType::Image: return std::make_unique<ImageWidget>();
		case WidgetType::Code: return std::make_unique<CodeWidget>();
		case WidgetType::Shape: return std::make_unique<ShapeWidget>();
		case WidgetType::Script: return std::make_unique<ScriptWidget>();
		case WidgetType::Media: return std::make_unique<MediaWidget>();
		case WidgetType::Drawing: return std::make_unique<DrawingWidget>();
		case WidgetType::Data: return std::make_unique<DataWidget>();
		case WidgetType::Form: return std::make_unique<FormWidget>();
		case WidgetType::Qr: return std::make_unique<QrWidget>();
		case WidgetType::Clock: return std::make_unique<ClockWidget>();
		case WidgetType::Generative: return std::make_unique<GenerativeWidget>();
		case WidgetType::Physics: return std::make_unique<PhysicsWidget>();
		case WidgetType::Camera: return std::make_unique<CameraWidget>();
		case WidgetType::Poll: return std::make_unique<PollWidget>();
		case WidgetType::Instrument: return std::make_unique<InstrumentWidget>();
		case WidgetType::Control: return std::make_unique<ControlWidget>();
		case WidgetType::Block: return std::make_unique<BlockWidget>();
		case WidgetType::Gear: return std::make_unique<GearWidget>();
		case WidgetType::Connection: return std::make_unique<ConnectionWidget>();
		case WidgetType::TruthTable: return std::make_unique<TruthTableWidget>();
		case WidgetType::Speaker: return std::make_unique<SpeakerWidget>();
		case WidgetType::Audio: return std::make_unique<AudioWidget>();
		case WidgetType::Algorithm: return std::make_unique<AlgorithmWidget>();
		case WidgetType::Gantt: return std::make_unique<ProjectWidget>();
		case WidgetType::Kanban: { auto w=std::make_unique<ProjectWidget>(); w->gantt=false; return w; }
		}
		return nullptr;
	}

	static const char* link_names[] = { "none", "url", "file", "command", "presentation", "action" };
	static const char* appear_names[] = { "none", "fade", "rise", "left", "right", "zoom", "pop" };

	const char* appear_name(Appear a)
	{
		return appear_names[(int)a];
	}

	static constexpr const char* body_names[] = { "none", "fixed", "free" };

	const char* body_name(Body b) { return body_names[(int)b]; }

	Body body_from_name(const std::string& name)
	{
		for (int i = 0; i < (int)std::size(body_names); i++)
			if (name == body_names[i])
				return (Body)i;
		return Body::None;
	}

	bool Widget::can_be_body() const
	{
		switch (type())
		{
		case WidgetType::Text: case WidgetType::Image: case WidgetType::Code: case WidgetType::Drawing: case WidgetType::Qr:
		case WidgetType::Clock: case WidgetType::Generative:
			return true;
		case WidgetType::Shape:
			return !is_connector(*this);
		default:
			return false;
		}
	}

	Appear appear_from_name(const std::string& name, Appear fallback)
	{
		for (int i = 0; i < (int)std::size(appear_names); i++)
			if (name == appear_names[i])
				return (Appear)i;
		return fallback;
	}

	static const char* transition_names[] = { "default", "fly", "fade", "page", "flip", "zoom" };

	const char* transition_name(Transition t)
	{
		return transition_names[(int)t];
	}

	Transition transition_from_name(const std::string& name, Transition fallback)
	{
		for (int i = 0; i < (int)std::size(transition_names); i++)
			if (name == transition_names[i])
				return (Transition)i;
		return fallback;
	}

	static const char* opening_names[] = { "none", "auto", "zoom_out", "grow", "spin", "enter", "appear", "deal",
		"follow", "unfold", "drop", "gather", "tour" };

	const char* opening_name(Opening o)
	{
		return opening_names[(int)o];
	}

	Opening opening_from_name(const std::string& name, Opening fallback)
	{
		for (int i = 0; i < (int)std::size(opening_names); i++)
			if (name == opening_names[i])
				return (Opening)i;
		return fallback;
	}

	const char* link_name(LinkKind kind)
	{
		return link_names[(int)kind];
	}

	void Highlight::read(const json::Value& v, const std::string& prefix)
	{
		auto number = [&](const char* name, float& x, float hi) { x = std::clamp((float)v.num((prefix + name).c_str(), x), 0.0f, hi); };
		number("dim", dim, 1.0f), number("shadow", shadow, 1.0f), number("frame", frame, 200.0f), number("glow", glow, 0.5f);
		number("zoom", zoom, max_zoom), number("blur", blur, 1.0f);
		frame_color = color_from_text(v.str((prefix + "frame_color").c_str()), frame_color);
		glow_color = color_from_text(v.str((prefix + "glow_color").c_str()), glow_color);
	}

	void Highlight::write(json::Value& v, const std::string& prefix) const
	{
		v.set(prefix + "dim", dim).set(prefix + "shadow", shadow).set(prefix + "frame", frame).set(prefix + "frame_color", color_to_text(frame_color))
			.set(prefix + "glow", glow).set(prefix + "glow_color", color_to_text(glow_color)).set(prefix + "zoom", zoom).set(prefix + "blur", blur);
	}

	// The File instrument of older presentations, as the connection it is now
	static json::Value file_connection(const json::Value& old)
	{
		json::Value v = json::Value::object();
		for (const auto& [key, member] : old.members)
			if (key != "type" && key != "kind" && key != "file_mode" && key != "options" && key != "channel" && key != "channel_y" && key != "shown")
				v.set(key, member);
		// 0 text, 1 log, 2 JSON read, 3 JSON written
		const int mode = (int)old.num("file_mode", 0.0);
		v.set("type", "connection").set("protocol", "file").set("file_mode", mode >= 2 ? 2 : mode).set("shown", true);
		json::Value rows = json::Value::array();
		auto row = [&](const std::string& topic, const std::string& channel, bool send) {
			rows.add(json::Value::object().set("topic", topic).set("channel", channel).set("direction", send ? "send" : "receive"));
		};
		if (mode >= 2)
			for (const json::Value& option : old.get("options").items)
			{
				const size_t equals = option.string.find('=');
				const std::string key = option.string.substr(0, equals);
				row(key, equals == std::string::npos ? key : option.string.substr(equals + 1), mode == 3);
			}
		else
			row({}, old.str("channel"), mode == 1);
		if (mode == 1)
			v.set("trigger", old.str("channel_y"));
		v.set("rows", std::move(rows));
		return v;
	}

	std::unique_ptr<Widget> Widget::from_json(const json::Value& value)
	{
		if (value.str("type") == "instrument" && value.str("kind") == "file")
			return from_json(file_connection(value));
		const std::string name = value.str("type");
		for (int i = 0; i < (int)std::size(type_names); i++)
		{
			if (name != type_names[i])
				continue;
			std::unique_ptr<Widget> widget = create((WidgetType)i);
			const json::Value& f = value.get("frame");
			widget->frame = { (float)f.num("x"), (float)f.num("y"), (float)f.num("w", 400), (float)f.num("h", 300) };
			widget->angle = (float)value.num("angle", 0.0);
			widget->widget_style = value.str("widget_style");
			widget->transition = transition_from_name(value.str("transition"), Transition::Default);
			if (widget->own_highlight = value.get("highlight").type == json::Value::Object; widget->own_highlight)
				widget->highlight.read(value.get("highlight"), "");
			const std::string link = value.str("link");
			for (int k = 0; k < (int)std::size(link_names); k++)
				if (link == link_names[k])
					widget->link = (LinkKind)k;
			widget->target = value.str("target");
			widget->tooltip = value.str("tooltip");
			if (value.get("plugin").type == json::Value::Object)
				widget->plugin = value.get("plugin");
			widget->focusable = value.flag("focus", true);
			widget->step = std::max((int)value.num("step"), 0);
			widget->visible_if = value.str("visible_if", "on");
		widget->anchors = (int)value.num("anchors", 0.0) & 15;
			widget->enabled_if = value.str("enabled_if", value.flag("enabled", true) ? "on" : "off");
			widget->appear = appear_from_name(value.str("appear"), Appear::None);
			widget->appear_delay = std::clamp((float)value.num("appear_delay"), 0.0f, 30.0f);
			widget->appear_duration = std::clamp((float)value.num("appear_duration", 0.6), 0.05f, 10.0f);
			widget->body = body_from_name(value.str("body"));
			widget->friction = std::clamp((float)value.num("friction", widget->friction), 0.0f, 1.0f);
			widget->bounce = std::clamp((float)value.num("bounce", widget->bounce), 0.0f, 1.0f);
			if (!value.flag("visible", true))
				widget->set_visibility(false);
			widget->visible = widget->visible_if != "off" && widget->visible_if != "false";
			widget->active = widget->enabled_if != "off" && widget->enabled_if != "false";
			widget->mirror_ports = value.flag("mirror_ports");
			for (const auto& [slot, points] : value.get("wire_points").members)
			{
				std::vector<float>& list = widget->wire_points[std::atoi(slot.c_str())];
				for (const json::Value& number : points.items)
					list.push_back((float)number.number);
				list.resize(list.size() & ~size_t(1));
			}
			for (const auto& [slot, mode] : value.get("wire_modes").members)
				widget->wire_modes[std::atoi(slot.c_str())] = wire_mode_from_json(mode, WireMode::Permanent);
			widget->locked = value.flag("locked", false);
			widget->layer = value.str("layer");
			widget->id = std::max(0, (int)value.num("id", 0.0));
			widget->group = std::max(0, (int)value.num("group", 0.0));
			widget->read(value);
			return widget;
		}
		return nullptr;
	}

	std::vector<float*> Widget::lengths()
	{
		switch (type())
		{
		case WidgetType::Text: return { &static_cast<TextWidget*>(this)->size };
		case WidgetType::Code: return { &static_cast<CodeWidget*>(this)->size };
		case WidgetType::Script: return { &static_cast<ScriptWidget*>(this)->size };
		case WidgetType::Data: return { &static_cast<DataWidget*>(this)->size };
		case WidgetType::Form: return { &static_cast<FormWidget*>(this)->size };
		case WidgetType::Drawing: return { &static_cast<DrawingWidget*>(this)->line_width };
		case WidgetType::Shape:
		{
			auto& s = static_cast<ShapeWidget&>(*this);
			return { &s.stroke_width, &s.radius, &s.text_size };
		}
		case WidgetType::Camera: return { &static_cast<CameraWidget*>(this)->radius, &static_cast<CameraWidget*>(this)->border };
		case WidgetType::Image:
		case WidgetType::Media:
		case WidgetType::Qr:
		case WidgetType::Clock:
		case WidgetType::Generative:
		case WidgetType::Physics:
		case WidgetType::Poll:
		case WidgetType::Instrument:
		case WidgetType::Control:
		case WidgetType::Block:
		case WidgetType::Gear:
		case WidgetType::Connection:
		case WidgetType::TruthTable:
		case WidgetType::Speaker:
		case WidgetType::Audio:
			break;
		}
		return {};
	}

	json::Value Widget::to_json() const
	{
		json::Value value = json::Value::object();
		value.set("type", type_name(type()));
		value.set("frame", json::Value::object().set("x", frame.x).set("y", frame.y).set("w", frame.w).set("h", frame.h));
		if (angle != 0.0f)
			value.set("angle", angle);
		if (transition != Transition::Default)
			value.set("transition", transition_name(transition));
		if (own_highlight)
		{
			json::Value own = json::Value::object();
			highlight.write(own, "");
			value.set("highlight", own);
		}
		if (link != LinkKind::None)
		{
			value.set("link", link_name(link));
			value.set("target", target);
		}
		if (!tooltip.empty())
			value.set("tooltip", tooltip);
		if (plugin.type == json::Value::Object)
			value.set("plugin", plugin);
		if (!focusable)
			value.set("focus", false);
		if (step > 0)
			value.set("step", step);
		if (anchors)
			value.set("anchors", anchors);
		if (!widget_style.empty())
			value.set("widget_style", widget_style);
		value.set("visible_if", visible_if.empty() ? "on" : visible_if);
		value.set("enabled_if", enabled_if.empty() ? "on" : enabled_if);
		if (appear != Appear::None)
			value.set("appear", appear_name(appear)).set("appear_duration", appear_duration);
			if (appear_delay > 0.0f)
				value.set("appear_delay", appear_delay);
		if (body != Body::None)
			value.set("body", body_name(body)).set("friction", friction).set("bounce", bounce);
		if (mirror_ports) value.set("mirror_ports", true);
		json::Value wires = json::Value::object();
		for (const auto& [slot, points] : wire_points)
			if (!points.empty())
			{
				json::Value list = json::Value::array();
				for (const float number : points)
					list.add(json::Value::of((double)number));
				wires.set(std::to_string(slot).c_str(), std::move(list));
			}
		if (!wires.members.empty())
			value.set("wire_points", std::move(wires));
		if (!wire_modes.empty())
		{
			json::Value modes = json::Value::object();
			for (const auto& [slot, mode] : wire_modes)
				modes.set(std::to_string(slot).c_str(), wire_mode_json(mode));
			value.set("wire_modes", std::move(modes));
		}
		if (!layer.empty())
			value.set("layer", layer);
		if (locked)
			value.set("locked", true);
		if (id)
			value.set("id", id);
		if (group)
			value.set("group", group);
		write(value);
		return value;
	}

	// ---- Text ----

	const char* TextWidget::align_name(Align a)
	{
		return align_names[(int)a];
	}

	TextWidget::Align TextWidget::align_from_name(const std::string& name, Align fallback)
	{
		for (int i = 0; i < (int)std::size(align_names); i++)
			if (name == align_names[i])
				return (Align)i;
		return fallback;
	}

		void TextWidget::read(const json::Value& value)
	{
		markdown = value.str("markdown");
		style = value.str("style");
		font = value.str("font");
		size = (float)value.num("size", size);
		color = color_from_text(value.str("color"), color);
		align = align_from_name(value.str("align"), align);
	}

	void TextWidget::write(json::Value& value) const
	{
		value.set("markdown", markdown).set("font", font).set("size", size).set("color", color_to_text(color))
			.set("align", align_names[(int)align]);
		if (!style.empty())
			value.set("style", style);
	}

	// ---- Image ----

	void ImageWidget::read(const json::Value& value)
	{
		file = value.str("file");
		pdf = value.str("pdf");
		page = std::max((int)value.num("page", 1.0), 1);
		const json::Value& c = value.get("crop");
		if (c.type == json::Value::Object)
			crop = { (float)c.num("x"), (float)c.num("y"), (float)c.num("w", 1), (float)c.num("h", 1) };
		rotation = (float)value.num("rotation");
		const json::Value& k = value.get("corners");
		for (size_t i = 0; i < corners.size() && i < k.items.size(); i++)
			corners[i] = { (float)k.items[i].num("x"), (float)k.items[i].num("y") };
		background = color_from_text(value.str("background"), background);
		thumbnail = value.flag("thumbnail", false);
		mask = (Mask)std::clamp((int)value.num("mask"), 0, 5);
		opacity = std::clamp((float)value.num("opacity", 1.0), 0.0f, 1.0f);
	}

	void ImageWidget::write(json::Value& value) const
	{
		value.set("file", file);
		if (!pdf.empty())
			value.set("pdf", pdf).set("page", page);
		value.set("crop", json::Value::object().set("x", crop.x).set("y", crop.y).set("w", crop.w).set("h", crop.h));
		value.set("rotation", rotation);
		json::Value k = json::Value::array();
		for (const Point& p : corners)
			k.add(json::Value::object().set("x", p.x).set("y", p.y));
		value.set("corners", std::move(k));
		if (background & 0xFF)
			value.set("background", color_to_text(background));
		if (thumbnail)
			value.set("thumbnail", true);
		if (mask != Mask::None)
			value.set("mask", (int)mask);
		if (opacity < 1.0f)
			value.set("opacity", opacity);
	}

	// ---- Code ----

	void CodeWidget::read(const json::Value& value)
	{
		code = value.str("code");
		language = value.str("language");
		size = (float)value.num("size", size);
	}

	void CodeWidget::write(json::Value& value) const
	{
		value.set("code", code).set("language", language).set("size", size);
	}
	// ---- Shape ----

	static const char* shape_names[] = { "rectangle", "ellipse", "line", "arrow", "double_arrow",
		"triangle", "diamond", "parallelogram", "trapezoid", "regular_polygon", "star", "cross", "block_arrow",
		"block_double_arrow", "chevron", "bubble", "cloud", "heart", "cylinder", "brace",
		"resistor", "capacitor", "inductor", "diode", "ground", "source", "switch", "valve", "pump", "tank",
		"arc", "sector", "ring", "curved_arrow", "circular_arrow", "elbow_arrow", "u_turn_arrow", "t_arrow", "four_way_arrow", "y_arrow", "three_way_arrow", "freehand", "connector" };
	static const char* head_names[] = { "none", "triangle", "stealth", "open", "circle", "diamond", "bar" };
	static const char* route_names[] = { "straight", "elbow", "curve" };
	static const char* side_names[] = { "auto", "left", "right", "top", "bottom" };

	// Value of an enumeration from its name, `fallback` when it is unknown
	template <typename T, size_t N>
	static T from_name(const char* (&names)[N], const std::string& name, T fallback)
	{
		for (size_t i = 0; i < N; i++)
			if (name == names[i])
				return (T)i;
		return fallback;
	}

	static const char* dash_names[] = { "solid", "dashed", "dotted" };

	const char* ShapeWidget::kind_name(Kind k)
	{
		return shape_names[(int)k];
	}

	const char* ShapeWidget::dash_name(Dash d)
	{
		return dash_names[(int)d];
	}

	ShapeWidget::Dash ShapeWidget::dash_from_name(const std::string& name, Dash fallback)
	{
		return from_name(dash_names, name, fallback);
	}

	const char* ShapeWidget::head_name(Head h)
	{
		return head_names[(int)h];
	}

	ShapeWidget::Head ShapeWidget::head_from_name(const std::string& name, Head fallback)
	{
		return from_name(head_names, name, fallback);
	}

	void ShapeWidget::set_kind(Kind k)
	{
		kind = k;
		heads[0] = k == Kind::DoubleArrow ? Head::Triangle : Head::None;
		heads[1] = k == Kind::DoubleArrow || k == Kind::Arrow || k == Kind::Connector ? Head::Triangle : Head::None;
		switch (k)
		{
		case Kind::RegularPolygon: sides = 6; break;
		case Kind::Star: sides = 5, ratio = 0.4f; break;
		case Kind::Parallelogram: ratio = 0.25f; break;
		case Kind::Trapezoid: ratio = 0.4f; break;
		case Kind::Cross: ratio = 0.34f; break;
		case Kind::BlockArrow:
		case Kind::BlockDoubleArrow: ratio = 0.6f; break;
		case Kind::Chevron: ratio = 0.4f; break;
		case Kind::Bubble: ratio = 0.15f, radius = 30.0f; break;
		case Kind::Cylinder: ratio = 0.3f; break;
		case Kind::Arc: arc_start = 195.0f, arc_sweep = 150.0f; break;
		case Kind::Sector: arc_start = 290.0f, arc_sweep = 120.0f; break;
		case Kind::Ring: arc_start = 0.0f, arc_sweep = 360.0f, ring_thickness = 30.0f; break;
		case Kind::CurvedArrow: arc_start = 180.0f, arc_sweep = 150.0f, arrow_thickness = 22.0f; break;
		case Kind::CircularArrow: arc_start = 30.0f, arc_sweep = 315.0f, arrow_thickness = 22.0f; break;
		case Kind::ElbowArrow: arrow_thickness = 22.0f, bend_radius = 40.0f; break;
		case Kind::UTurnArrow: arrow_thickness = 18.0f, bend_radius = 65.0f; break;
		case Kind::TArrow:
		case Kind::FourWayArrow:
		case Kind::YArrow:
		case Kind::ThreeWayArrow: arrow_thickness = 18.0f, arrowhead_size = 50.0f; break;
		default: ratio = 0.5f; break;
		}
	}

	void ShapeWidget::read(const json::Value& value)
	{
		const std::string k = value.str("shape");
		for (int i = 0; i < (int)std::size(shape_names); i++)
			if (k == shape_names[i])
				set_kind((Kind)i);
		fill = color_from_text(value.str("fill"), fill);
		stroke = color_from_text(value.str("stroke"), stroke);
		stroke_width = (float)value.num("stroke_width", stroke_width);
		radius = (float)value.num("radius", radius);
		const std::string d = value.str("dash");
		for (int i = 0; i < (int)std::size(dash_names); i++)
			if (d == dash_names[i])
				dash = (Dash)i;
		text = value.str("text");
		text_size = (float)value.num("text_size", text_size);
		text_color = color_from_text(value.str("text_color"), text_color);
		sides = (int)value.num("sides", sides);
		ratio = (float)value.num("ratio", ratio);
		if (has_arc_angles())
		{
			arc_start = std::clamp((float)value.num("arc_start", arc_start), 0.0f, 360.0f);
			arc_sweep = std::clamp((float)value.num("arc_sweep", arc_sweep), min_arc_sweep(), max_arc_sweep());
		}
		if (kind == Kind::Ring)
			ring_thickness = std::clamp((float)value.num("ring_thickness", ring_thickness), 1.0f, 99.0f);
		if (has_arrow_thickness())
			arrow_thickness = std::clamp((float)value.num("arrow_thickness", arrow_thickness), min_arrow_thickness, max_arrow_thickness());
		if (is_bend_arrow())
			bend_radius = std::clamp((float)value.num("bend_radius", bend_radius), 0.0f, 100.0f);
		if (is_branch_arrow())
			arrowhead_size = std::clamp((float)value.num("arrowhead_size", arrowhead_size), 0.0f, 100.0f);
		closed = value.flag("closed", closed);
		smooth = value.flag("smooth", smooth);
		points.clear();
		for (const json::Value& p : value.get("points").items)
			if (p.items.size() == 2)
				points.push_back({ (float)p.items[0].number, (float)p.items[1].number });
		breaks.clear();
		for (const json::Value& b : value.get("breaks").items)
		{
			// increasing, a contour being three points at least
			const int at = (int)b.number, last = breaks.empty() ? 0 : breaks.back();
			if (at >= last + 3 && at + 3 <= (int)points.size())
				breaks.push_back(at);
		}
		heads[0] = from_name(head_names, value.str("head_start"), heads[0]);
		heads[1] = from_name(head_names, value.str("head_end"), heads[1]);
		head_size = std::clamp((float)value.num("head_size", head_size), 0.1f, 20.0f);
		route = from_name(route_names, value.str("route"), route);
		const char* keys[2] = { "from", "to" };
		for (int i = 0; i < 2; i++)
		{
			const json::Value& e = value.get(keys[i]);
			ends[i].id = (int)e.num("id", 0.0);
			ends[i].side = from_name(side_names, e.str("side"), Side::Auto);
			ends[i].at = { (float)e.num("x", 0.0), (float)e.num("y", 0.0) };
		}
	}

	void ShapeWidget::write(json::Value& value) const
	{
		value.set("shape", shape_names[(int)kind]).set("fill", color_to_text(fill)).set("stroke", color_to_text(stroke))
			.set("stroke_width", stroke_width).set("radius", radius)
			.set("dash", dash_names[(int)dash]).set("sides", sides).set("ratio", ratio);
		if (has_arc_angles())
			value.set("arc_start", arc_start).set("arc_sweep", arc_sweep);
		if (kind == Kind::Ring)
			value.set("ring_thickness", ring_thickness);
		if (has_arrow_thickness())
			value.set("arrow_thickness", arrow_thickness);
		if (is_bend_arrow())
			value.set("bend_radius", bend_radius);
		if (is_branch_arrow())
			value.set("arrowhead_size", arrowhead_size);
		if (!text.empty())
			value.set("text", text).set("text_size", text_size).set("text_color", color_to_text(text_color));
		if (kind == Kind::Freehand)
		{
			// pairs [x, y], rounded: a drawing has many points
			json::Value list = json::Value::array();
			for (const Point& p : points)
				list.add(json::Value::array().add(json::Value::of(std::round(p.x * 10000.0) / 10000.0)).add(json::Value::of(std::round(p.y * 10000.0) / 10000.0)));
			value.set("closed", closed).set("smooth", smooth).set("points", std::move(list));
			if (!breaks.empty())
			{
				json::Value starts = json::Value::array();
				for (int b : breaks)
					starts.add(json::Value::of((double)b));
				value.set("breaks", std::move(starts));
			}
		}
		if (has_heads())
			value.set("head_start", head_names[(int)heads[0]]).set("head_end", head_names[(int)heads[1]]).set("head_size", head_size);
		if (kind == Kind::Connector)
		{
			value.set("route", route_names[(int)route]);
			const char* keys[2] = { "from", "to" };
			for (int i = 0; i < 2; i++)
			{
				json::Value e = json::Value::object();
				if (ends[i].id)
					e.set("id", ends[i].id).set("side", side_names[(int)ends[i].side]);
				e.set("x", ends[i].at.x).set("y", ends[i].at.y);
				value.set(keys[i], std::move(e));
			}
		}
	}
	// ---- Script ----

	const char* AlgorithmWidget::kind_key(Kind kind)
	{
		static const char* keys[] = { "ALGO_START", "ALGO_END", "ALGO_ASSIGN", "ALGO_CONDITION", "ALGO_LOOP", "ALGO_LOOP_END", "ALGO_CONTROLLER", "ALGO_FUNCTION", "ALGO_CALL", "ALGO_RETURN", "ALGO_DELAY", "ALGO_WAIT", "ALGO_FOR", "ALGO_REPEAT", "ALGO_BREAK", "ALGO_CONTINUE", "ALGO_LIST", "ALGO_APPEND", "ALGO_LIST_SET", "ALGO_INPUT", "ALGO_OUTPUT", "GRAFCET_STEP", "GRAFCET_TRANSITION", "GRAFCET_ACTION" };
		return keys[(int)kind];
	}

	bool AlgorithmWidget::accepts_flow(int slot, Kind target) const
	{
		if (kind == Kind::GrafcetStep) return target == Kind::GrafcetTransition || target == Kind::GrafcetAction;
		if (kind == Kind::GrafcetTransition) return target == Kind::GrafcetStep;
		if (target >= Kind::GrafcetStep) return false;
		if (kind == Kind::Controller) return target == Kind::Start;
		if (kind == Kind::LoopEnd || kind == Kind::Break || kind == Kind::Continue) return target == Kind::Loop || target == Kind::For || target == Kind::Repeat;
		if (kind == Kind::Call && slot == 1) return target == Kind::Function;
		return target != Kind::Controller && target != Kind::Start && target != Kind::Function;
	}

	const char* AlgorithmWidget::flow_label(int slot) const
	{
		if (kind == Kind::Condition || kind == Kind::Loop || kind == Kind::For || kind == Kind::Repeat) return slot == 0 ? "ALGO_TRUE" : "ALGO_FALSE";
		if (kind == Kind::Call && slot == 1) return "ALGO_FUNCTION";
		return "ALGO_NEXT";
	}

	void AlgorithmWidget::flow_port(bool output, int slot, float& x, float& y, int& side_x, int& side_y) const
	{
		const int right = mirror_ports ? -1 : 1;
		const bool vertical = flowchart || kind == Kind::GrafcetStep || kind == Kind::GrafcetTransition;
		if (vertical && (!output || slot == 0))
		{
			x = 0.5f, y = output ? 1.0f : 0.0f;
			side_x = 0, side_y = output ? 1 : -1;
			return;
		}
		side_x = output ? right : -right, side_y = 0;
		x = side_x > 0 ? 1.0f : 0.0f;
		y = flowchart || !output ? 0.5f : slot == 0 ? 0.25f : 0.75f;
	}

	// The names of "a, b"
	static std::vector<std::string> listed(const std::string& list)
	{
		std::vector<std::string> names;
		std::string name;
		for (const char c : list + ",")
			if (c != ',')
				name += c;
			else
			{
				const size_t first = name.find_first_not_of(' '), last = name.find_last_not_of(' ');
				if (first != std::string::npos)
					names.push_back(name.substr(first, last - first + 1));
				name.clear();
			}
		return names;
	}

	bool AlgorithmWidget::flow_has(int slot, const std::string& target) const
	{
		if (!grafcet())
			return flow_target(slot) == target;
		const std::vector<std::string> names = listed(flow_target(slot));
		return std::find(names.begin(), names.end(), target) != names.end();
	}

	void AlgorithmWidget::flow_add(int slot, const std::string& target)
	{
		if (!grafcet() || flow_target(slot).empty())
			flow_target(slot) = target;
		else if (!flow_has(slot, target))
			flow_target(slot) += ", " + target;
	}

	void AlgorithmWidget::flow_remove(int slot, const std::string& target)
	{
		std::string kept;
		if (grafcet())
			for (const std::string& name : listed(flow_target(slot)))
				if (name != target)
					kept += (kept.empty() ? "" : ", ") + name;
		flow_target(slot) = kept;
	}

	std::unique_ptr<Widget> AlgorithmWidget::clone() const
	{
		return Widget::from_json(to_json());
	}

	void AlgorithmWidget::read(const json::Value& v)
	{
		kind = (Kind)std::clamp((int)v.num("kind", 0), 0, (int)Kind::GrafcetAction);
		flowchart = v.flag("flowchart", false);
		program = v.str("program", "main"); name = v.str("name", "start");
		next = v.str("next"); otherwise = v.str("otherwise");
		variable = v.str("variable", "x"); left = v.str("left", "0"); right = v.str("right", "1");
		operation = std::clamp((int)v.num("operation", 0), 0, 5); output = v.str("output");
		left_channel = v.str("left_channel"); right_channel = v.str("right_channel");
		speed = std::clamp((int)v.num("speed", 2), 0, 3);
		parameter = v.str("parameter"); argument = v.str("argument"); result_variable = v.str("result_variable"); return_value = v.str("return_value");
		increment = v.str("increment", "1"); breakpoint = v.flag("breakpoint", false);
	}

	void AlgorithmWidget::write(json::Value& v) const
	{
		v.set("kind", (int)kind).set("program", program).set("name", name).set("next", next)
			.set("otherwise", otherwise).set("variable", variable).set("left", left).set("right", right)
			.set("operation", operation).set("output", output).set("left_channel", left_channel).set("right_channel", right_channel).set("speed", speed)
			.set("parameter", parameter).set("argument", argument).set("result_variable", result_variable).set("return_value", return_value).set("increment", increment).set("breakpoint", breakpoint);
		if (flowchart)
			v.set("flowchart", true);
	}

	void ProjectWidget::read(const json::Value& v)
	{
		project_id=(int)v.num("project_id",1); group=(int)v.num("group"); grouping=std::clamp((int)v.num("grouping"),0,3); lanes=std::clamp((int)v.num("lanes"),0,3); chrome=v.flag("chrome",true); commands=v.str("commands");
		state_filter=std::clamp((int)v.num("state_filter",-1),-1,3); timeline_scale=std::clamp((int)v.num("timeline_scale",1),0,4);
		filter=v.str("filter"); editable=v.flag("editable",true); show_archived=v.flag("show_archived");
		for(const auto& item:v.get("collapsed_groups").items) if(item.type==json::Value::Number) collapsed_groups.push_back((int)item.number);
	}
	void ProjectWidget::write(json::Value& v) const
	{
		json::Value groups=json::Value::array(); for(int id:collapsed_groups) groups.add(json::Value::of(id));
		v.set("project_id",project_id).set("group",group).set("grouping",grouping).set("lanes",lanes).set("chrome",chrome).set("commands",commands).set("state_filter",state_filter).set("timeline_scale",timeline_scale).set("filter",filter).set("editable",editable).set("show_archived",show_archived).set("collapsed_groups",groups);
	}

	void ScriptWidget::read(const json::Value& value)
	{
		code = value.str("code");
		size = (float)value.num("size", size);
		properties.clear();
		for (const auto& [name, v] : value.get("properties").members)
			properties[name] = v;
	}

	void ScriptWidget::write(json::Value& value) const
	{
		value.set("code", code).set("size", size);
		if (!properties.empty())
		{
			json::Value kept = json::Value::object();
			for (const auto& [name, v] : properties)
				kept.set(name, v);
			value.set("properties", std::move(kept));
		}
	}

	static const char* const field_kinds[] = { "text", "number", "choice", "check", "slider", "button", "copy" };

	const char* FormWidget::Field::kind_name(Kind k) { return field_kinds[(int)k]; }

	json::Value FormWidget::Field::initial() const
	{
		switch (kind)
		{
		case Kind::Text: return json::Value::of(text);
		case Kind::Choice: return json::Value::of(text.empty() && !options.empty() ? options[0] : text);
		case Kind::Check: return json::Value::of(value != 0.0);
		case Kind::Copy:
		case Kind::Button: return json::Value::of(0);
		default: return json::Value::of(std::clamp(value, std::min(min, max), std::max(min, max)));
		}
	}

	void FormWidget::read(const json::Value& value)
	{
		size = std::clamp((float)value.num("size", size), 1.0f, 5000.0f);
		fields.clear();
		for (const json::Value& f : value.get("fields").items)
		{
			Field field;
			const std::string kind = f.str("kind", "text");
			for (int k = 0; k < Field::kinds; k++)
				if (kind == field_kinds[k])
					field.kind = (Field::Kind)k;
			field.name = f.str("name");
			field.label = f.str("label");
			for (const json::Value& o : f.get("options").items)
				if (o.type == json::Value::String)
					field.options.push_back(o.string);
			field.min = f.num("min", field.min);
			field.max = f.num("max", field.max);
			field.step = f.num("step", field.step);
			field.value = f.num("value", field.value);
			field.text = f.str("text");
			if (!field.name.empty())			// a field with no name has nowhere to write
				fields.push_back(std::move(field));
		}
	}

	void FormWidget::write(json::Value& value) const
	{
		json::Value list = json::Value::array();
		for (const Field& f : fields)
		{
			json::Value o = json::Value::object().set("kind", field_kinds[(int)f.kind]).set("name", f.name);
			if (!f.label.empty())
				o.set("label", f.label);
			if (f.kind == Field::Kind::Choice)
			{
				json::Value options = json::Value::array();
				for (const std::string& s : f.options)
					options.add(json::Value::of(s));
				o.set("options", std::move(options));
			}
			if (f.kind == Field::Kind::Number || f.kind == Field::Kind::Slider)
				o.set("min", f.min).set("max", f.max).set("step", f.step);
			if (f.kind == Field::Kind::Number || f.kind == Field::Kind::Slider || f.kind == Field::Kind::Check)
				o.set("value", f.value);
			if (f.kind == Field::Kind::Text || f.kind == Field::Kind::Choice)
				o.set("text", f.text);
			list.add(std::move(o));
		}
		value.set("size", size).set("fields", std::move(list));
	}

	void MediaWidget::read(const json::Value& value)
	{
		file = value.str("file");
		autoplay = value.flag("autoplay", autoplay);
		loop = value.flag("loop", loop);
		volume = std::clamp((float)value.num("volume", volume), 0.0f, 1.0f);
	}

	void MediaWidget::write(json::Value& value) const
	{
		value.set("file", file).set("autoplay", autoplay).set("loop", loop).set("volume", volume);
	}

	void SpeakerWidget::read(const json::Value& v)
	{
		const std::string mode = v.str("source");
		source = mode == "bus" ? Source::Bus : mode == "tone" ? Source::Tone : mode == "midi" ? Source::Midi : Source::File;
		device = v.str("device");
		audio_in = v.str("audio_in"), audio_out = v.str("audio_out");
		file = v.str("file");
		gate = v.str("gate", "off");
		pitch = v.str("pitch");
		volume_channel = v.str("volume_channel");
		pitch_value = std::clamp(v.num("pitch_value", source == Source::Midi ? 0.0 : 440.0), 0.0, 20000.0);
		volume = std::clamp(v.num("volume", volume), 0.0, 100.0);
		wave = std::clamp((int)v.num("wave"), 0, 4);
		loop = v.flag("loop");
		channels = std::clamp((int)v.num("channels"), 0, 3);
	}

	void SpeakerWidget::write(json::Value& v) const
	{
		static const char* names[] = { "file", "tone", "midi", "bus" };
		v.set("source", names[(int)source]).set("file", file).set("audio_in", audio_in).set("audio_out", audio_out).set("device", device).set("gate", gate).set("pitch", pitch).set("volume_channel", volume_channel)
			.set("pitch_value", pitch_value).set("volume", volume).set("wave", wave).set("loop", loop).set("channels", channels);
	}

	int AudioWidget::input_count() const
	{
		switch (kind)
		{
		case Kind::Cabinet:
		case Kind::Convolution: return 2;
		case Kind::Tremolo:
		case Kind::Crusher: return 3;
		case Kind::Filter:
		case Kind::Compressor:
		case Kind::Gate:
		case Kind::Flanger:
		case Kind::Wah:
		case Kind::Saturation:
		case Kind::Phaser:
		case Kind::DeEsser: return 4;
		default: break;
		}
		return kind == Kind::Echo || kind == Kind::Chorus || kind == Kind::Equalizer ? 4 : kind == Kind::Player || kind == Kind::Amplifier || kind == Kind::Recorder || kind == Kind::AudioInput ? 2 : 3;
	}

	PortType AudioWidget::input_type(int slot) const
	{
		if (slot != 0) return PortType::Control;
		if (kind == Kind::Synth || kind >= Kind::Sampler) return PortType::Midi;
		if (kind == Kind::Player || kind == Kind::Buzzer || kind == Kind::AudioInput) return PortType::Control;
		return PortType::Audio;
	}

	const char* AudioWidget::input_name(int slot) const
	{
		if (kind == Kind::Player || kind == Kind::AudioInput) return slot == 0 ? "EN" : "VOL";
		if (kind == Kind::Synth || kind >= Kind::Sampler) return slot == 0 ? "MIDI" : slot == 1 ? "EN" : "VOL";
		if (kind == Kind::Buzzer) return slot == 0 ? "EN" : slot == 1 ? "Hz" : "VOL";
		if (slot == 0) return "IN";
		if (kind == Kind::Amplifier) return "dB";
		if (kind == Kind::Recorder) return "REC";
		if (kind == Kind::Distortion) return slot == 1 ? "DRIVE" : "MIX";
		if (slot + 1 == input_count() && kind >= Kind::Filter) return "MIX";
		if (kind == Kind::Filter) return slot == 1 ? "Hz" : "Q";
		if (kind == Kind::Compressor) return slot == 1 ? "THR" : "RATIO";
		if (kind == Kind::Gate) return slot == 1 ? "THR" : "ms";
		if (kind == Kind::Tremolo) return "RATE";
		if (kind == Kind::Flanger || kind == Kind::Phaser) return slot == 1 ? "RATE" : "DEPTH";
		if (kind == Kind::DeEsser) return slot == 1 ? "Hz" : "THR";
		if (kind == Kind::Wah) return slot == 1 ? "SENS" : "Q";
		if (kind == Kind::Crusher) return "BITS";
		if (kind == Kind::Saturation) return slot == 1 ? "DRIVE" : "TONE";
		if (kind == Kind::Reverb) return slot == 1 ? "DECAY" : "MIX";
		if (kind == Kind::Chorus) return slot == 1 ? "RATE" : slot == 2 ? "DEPTH" : "MIX";
		if (kind == Kind::Equalizer) return slot == 1 ? "LOW" : slot == 2 ? "MID" : "HIGH";
		return slot == 1 ? "ms" : kind == Kind::Echo && slot == 2 ? "FB" : "MIX";
	}

	std::string& AudioWidget::input_channel(int slot)
	{
		if (kind == Kind::Player || kind == Kind::AudioInput) return slot == 0 ? gate : gain_channel;
		if (kind == Kind::Synth || kind >= Kind::Sampler) return slot == 0 ? midi_in : slot == 1 ? gate : gain_channel;
		if (kind == Kind::Buzzer) return slot == 0 ? gate : slot == 1 ? frequency_channel : gain_channel;
		if (slot == 0) return audio_in;
		if (kind == Kind::Amplifier) return gain_channel;
		if (kind == Kind::Recorder) return gate;
		if (kind == Kind::Distortion) return slot == 1 ? drive_channel : mix_channel;
		if (slot + 1 == input_count() && kind >= Kind::Filter) return mix_channel;
		if (kind == Kind::Filter) return slot == 1 ? frequency_channel : q_channel;
		if (kind == Kind::Compressor) return slot == 1 ? threshold_channel : ratio_channel;
		if (kind == Kind::Gate) return slot == 1 ? threshold_channel : time_channel;
		if (kind == Kind::Tremolo) return rate_channel;
		if (kind == Kind::Flanger || kind == Kind::Phaser) return slot == 1 ? rate_channel : depth_channel;
		if (kind == Kind::DeEsser) return slot == 1 ? frequency_channel : threshold_channel;
		if (kind == Kind::Wah) return slot == 1 ? depth_channel : q_channel;
		if (kind == Kind::Crusher) return ratio_channel;
		if (kind == Kind::Saturation) return slot == 1 ? ratio_channel : frequency_channel;
		if (kind == Kind::Reverb) return slot == 1 ? decay_channel : mix_channel;
		if (kind == Kind::Chorus) return slot == 1 ? rate_channel : slot == 2 ? depth_channel : mix_channel;
		if (kind == Kind::Equalizer) return slot == 1 ? low_channel : slot == 2 ? mid_channel : high_channel;
		return slot == 1 ? time_channel : kind == Kind::Echo && slot == 2 ? feedback_channel : mix_channel;
	}

	void AudioWidget::read(const json::Value& v)
	{
		kind = (Kind)std::clamp((int)v.num("kind"), 0, (int)Kind::SoundFont);
		file = v.str("file"), audio_in = v.str("audio_in"), audio_out = v.str("audio_out"), midi_in = v.str("midi_in");
		device = v.str("device");
		root = std::clamp((int)v.num("root", 60.0), 0, 127);
		instrument = std::max((int)v.num("instrument"), 0);
		gate = v.str("gate", kind == Kind::Synth || kind >= Kind::Sampler || kind == Kind::AudioInput ? "on" : "off"), frequency_channel = v.str("frequency_channel"), gain_channel = v.str("gain_channel");
		drive_channel = v.str("drive_channel"), time_channel = v.str("time_channel"), feedback_channel = v.str("feedback_channel"), mix_channel = v.str("mix_channel");
		frequency = v.num("frequency", frequency), gain = v.num("gain", kind == Kind::Amplifier ? 0.0 : gain), drive = v.num("drive", drive);
		delay_ms = v.num("delay_ms", delay_ms), feedback = v.num("feedback", feedback), mix = v.num("mix", mix);
		decay_channel = v.str("decay_channel"), rate_channel = v.str("rate_channel"), depth_channel = v.str("depth_channel");
		low_channel = v.str("low_channel"), mid_channel = v.str("mid_channel"), high_channel = v.str("high_channel");
		decay = v.num("decay", decay), rate = v.num("rate", rate), depth = v.num("depth", depth);
		low = v.num("low", low), mid = v.num("mid", mid), high = v.num("high", high);
		wave = std::clamp((int)v.num("wave"), 0, 5), loop = v.flag("loop");
		speed = std::clamp(v.num("speed", 1.0), 0.25, 4.0);
		channels = std::clamp((int)v.num("channels"), 0, 3);
		threshold_channel = v.str("threshold_channel"), ratio_channel = v.str("ratio_channel"), q_channel = v.str("q_channel");
		threshold = v.num("threshold", threshold), ratio = v.num("ratio", ratio), q = v.num("q", q);
		speed_channel = v.str("speed_channel"), position_channel = v.str("position_channel");
		patch = v.str("patch");
	}

	void AudioWidget::write(json::Value& v) const
	{
		if (!patch.empty())
			v.set("patch", patch);
		if (kind == Kind::Sampler)
			v.set("root", root);
		if (kind == Kind::SoundFont)
			v.set("instrument", instrument);
		v.set("kind", (int)kind).set("file", file).set("audio_in", audio_in).set("audio_out", audio_out).set("midi_in", midi_in)
			.set("device", device).set("gate", gate).set("frequency_channel", frequency_channel).set("gain_channel", gain_channel).set("drive_channel", drive_channel)
			.set("time_channel", time_channel).set("feedback_channel", feedback_channel).set("mix_channel", mix_channel)
			.set("decay_channel", decay_channel).set("rate_channel", rate_channel).set("depth_channel", depth_channel)
			.set("low_channel", low_channel).set("mid_channel", mid_channel).set("high_channel", high_channel)
			.set("threshold_channel", threshold_channel).set("ratio_channel", ratio_channel).set("q_channel", q_channel)
			.set("threshold", threshold).set("ratio", ratio).set("q", q)
			.set("channels", channels).set("speed", speed).set("speed_channel", speed_channel).set("position_channel", position_channel)
			.set("decay", decay).set("rate", rate).set("depth", depth).set("low", low).set("mid", mid).set("high", high)
			.set("frequency", frequency).set("gain", gain).set("drive", drive).set("delay_ms", delay_ms).set("feedback", feedback).set("mix", mix).set("wave", wave).set("loop", loop);
	}

	void DrawingWidget::read(const json::Value& value)
	{
		file = value.str("file");
		background = color_from_text(value.str("background"), background);
		tint = color_from_text(value.str("tint"), tint);
		line_width = std::max((float)value.num("line_width", line_width), 0.0f);
	}

	void DrawingWidget::write(json::Value& value) const
	{
		value.set("file", file).set("line_width", line_width);
		if (background & 0xFF)
			value.set("background", color_to_text(background));
		if (tint & 0xFF)
			value.set("tint", color_to_text(tint));
	}

	// ---- QR code ----

	static const char* level_names[] = { "low", "medium", "quartile", "high" };

	void QrWidget::read(const json::Value& value)
	{
		text = value.str("text");
		const std::string name = value.str("level");
		for (int i = 0; i < 4; i++)
			if (name == level_names[i])
				level = i;
		color = color_from_text(value.str("color"), color);
		background = color_from_text(value.str("background"), background);
	}

	void QrWidget::write(json::Value& value) const
	{
		value.set("text", text).set("level", level_names[std::clamp(level, 0, 3)]).set("color", color_to_text(color)).set("background", color_to_text(background));
	}

	// ---- Clock ----

	static const char* clock_kind_names[] = { "analog", "digital", "countdown", "stopwatch", "frame_rate" };

	void ClockWidget::read(const json::Value& value)
	{
		const std::string name = value.str("kind");
		for (int i = 0; i < (int)std::size(clock_kind_names); i++)
			if (name == clock_kind_names[i])
				kind = (Kind)i;
		seconds = std::clamp((float)value.num("seconds", seconds), 1.0f, 86400.0f);
		channel = value.str("channel");
		show_seconds = value.flag("show_seconds", show_seconds);
		color = color_from_text(value.str("color"), color);
		accent = color_from_text(value.str("accent"), accent);
		background = color_from_text(value.str("background"), background);
	}

	void ClockWidget::write(json::Value& value) const
	{
		value.set("kind", clock_kind_names[(int)kind]).set("seconds", seconds).set("show_seconds", show_seconds)
			.set("color", color_to_text(color)).set("accent", color_to_text(accent)).set("background", color_to_text(background));
		if (!channel.empty())
			value.set("channel", channel);
	}

	// ---- Poll ----

	void PollWidget::read(const json::Value& value)
	{
		question = value.str("question");
		options.clear();
		for (const json::Value& o : value.get("options").items)
			options.push_back(o.string);
		counts.clear();
		for (const json::Value& c : value.get("results").items)
			counts.push_back(std::max(0, (int)c.number));
		counts.resize(options.size(), 0);
		show_qr = value.flag("show_qr", show_qr);
		hide_results = value.flag("hide_results", hide_results);
		color = color_from_text(value.str("color"), color);
		accent = color_from_text(value.str("accent"), accent);
		id = value.str("id");
	}

	void PollWidget::write(json::Value& value) const
	{
		json::Value list = json::Value::array(), results = json::Value::array();
		for (const std::string& o : options)
			list.add(json::Value::of(o));
		for (size_t i = 0; i < options.size(); i++)
			results.add(json::Value::of(i < counts.size() ? counts[i] : 0));
		value.set("question", question).set("options", list).set("results", results).set("show_qr", show_qr).set("hide_results", hide_results)
			.set("color", color_to_text(color)).set("accent", color_to_text(accent));
		if (!id.empty())
			value.set("id", id);
	}

	// ---- Instrument ----

	static const char* instrument_kind_names[] = { "dial", "digital", "thermometer", "bar", "ring", "led", "meter", "panel", "tank", "trend", "compass", "vu", "segments", "xy", "light", "pipe", "pump", "valve", "alarms", "plot", "pendulum", "spring", "formatted", "positions", "table", "analyzer", "vector", "scope", "spectrogram", "file", "chronogram", "kpi", "alarm_map", "horizon", "equation", "calendar", "crank", "cam", "rack", "belt", "screw", "cylinder" };

	uint32_t InstrumentWidget::zone_color(double v) const
	{
		// an alarm below the warning is a low alarm: the zones then grow downwards
		const bool low = use_warn && use_alarm && alarm < warn;
		if (use_alarm && (low ? v <= alarm : v >= alarm))
			return 0xE5484DFFu;
		if (use_warn && (low ? v <= warn : v >= warn))
			return 0xF2A93BFFu;
		return accent;
	}

	void InstrumentWidget::read(const json::Value& v)
	{
		const std::string name = v.str("kind");
		for (int i = 0; i < (int)std::size(instrument_kind_names); i++)
			if (name == instrument_kind_names[i])
				kind = (Kind)i;
		channel = v.str("channel");
		channel_y = v.str("channel_y");
		bus = v.str("bus");
		if (!v.str("formula").empty())
			formula = v.str("formula");
		if (!v.str("format").empty())
			format = v.str("format");
		file = v.str("file");
		file_mode = (FileMode)std::clamp((int)v.num("file_mode"), 0, 3);
		options.clear();
		for (const json::Value& o : v.get("options").items)
			if (o.type == json::Value::String)
				options.push_back(o.string);
		x_min = v.num("x_min", x_min), x_max = v.num("x_max", x_max);
		value = v.num("value", value);
		min = v.num("min", min);
		max = v.num("max", max);
		if (max == min)
			max = min + 1.0;
		scale = v.num("scale", scale);
		offset = v.num("offset", offset);
		unit = v.str("unit");
		label = v.str("label");
		decimals = std::clamp((int)v.num("decimals", decimals), 0, 6);
		use_warn = v.get("warn").type == json::Value::Number;
		use_alarm = v.get("alarm").type == json::Value::Number;
		warn = v.num("warn", warn);
		alarm = v.num("alarm", alarm);
		threshold = v.num("threshold", threshold);
		color = color_from_text(v.str("color"), color);
		accent = color_from_text(v.str("accent"), accent);
		background = color_from_text(v.str("background"), background);
	}

	void InstrumentWidget::write(json::Value& v) const
	{
		v.set("kind", instrument_kind_names[(int)kind]);
		if (!bus.empty())
			v.set("bus", bus);
		if (kind == Kind::Formatted || kind == Kind::Equation || kind >= Kind::Crank)
			v.set("format", format);
		if (kind == Kind::File)
			v.set("file", file).set("file_mode", (int)file_mode);
		if (kind == Kind::Positions || kind == Kind::Table || kind == Kind::File || kind == Kind::Chronogram || kind == Kind::AlarmMap || kind == Kind::Calendar)
		{
			json::Value list = json::Value::array();
			for (const std::string& option : options)
				list.add(json::Value::of(option));
			v.set("options", list);
		}
		if (!channel.empty())
			v.set("channel", channel);
		if (!channel_y.empty())
			v.set("channel_y", channel_y);
		v.set("value", value).set("min", min).set("max", max);
		if (kind == Kind::Plot)
			v.set("formula", formula).set("x_min", x_min).set("x_max", x_max);
		if (scale != 1.0 || offset != 0.0)
			v.set("scale", scale).set("offset", offset);
		if (!unit.empty())
			v.set("unit", unit);
		if (!label.empty())
			v.set("label", label);
		v.set("decimals", decimals);
		if (use_warn)
			v.set("warn", warn);
		if (use_alarm)
			v.set("alarm", alarm);
		if (kind == Kind::Led || kind == Kind::Kpi)
			v.set("threshold", threshold);
		v.set("color", color_to_text(color)).set("accent", color_to_text(accent)).set("background", color_to_text(background));
	}

	// ---- Control ----

	static const char* control_kind_names[] = { "switch", "button", "slider", "knob", "selector", "stepper", "radio", "stop", "lever", "joystick", "keypad", "piano", "mixer", "range" };

	double ControlWidget::clamp(double v) const
	{
		switch (kind)
		{
		case Kind::Switch:
		case Kind::Button:
		case Kind::Stop:
		case Kind::Lever: return v != 0.0 ? 1.0 : 0.0;
		case Kind::Selector:
		case Kind::Radio: return std::clamp(std::round(v), 0.0, (double)positions() - 1.0);
		case Kind::Piano: return v < 0.5 ? 0.0 : std::clamp(std::round(v), std::min(min, max), std::max(min, max));
		default: break;
		}
		const double lo = std::min(min, max), hi = std::max(min, max);
		if (step > 0.0)
			v = min + std::round((v - min) / step) * step;
		return std::clamp(v, lo, hi);
	}

	double ControlWidget::at(double place) const
	{
		place = std::clamp(place, 0.0, 1.0);
		return logarithmic() ? min * std::pow(max / min, place) : min + (max - min) * place;
	}

	double ControlWidget::place(double v) const
	{
		const double t = logarithmic() ? std::log(std::max(v, min) / min) / std::log(max / min) : (v - min) / (max - min);
		return std::clamp(t, 0.0, 1.0);
	}

	void ControlWidget::read(const json::Value& v)
	{
		const std::string name = v.str("kind");
		for (int i = 0; i < (int)std::size(control_kind_names); i++)
			if (name == control_kind_names[i])
				kind = (Kind)i;
		channel = v.str("channel");
		channel_y = v.str("channel_y");
		midi_in_bus = v.str("midi_in_bus"), midi_out_bus = v.str("midi_out_bus"), audio_out = v.str("audio_out");
		min = v.num("min", min);
		max = v.num("max", max);
		if (max == min)
			max = min + 1.0;
		step = std::max(v.num("step", step), 0.0);
		latch = v.flag("latch", latch);
		icon = v.str("icon");
		style = v.str("style");
		label = v.str("label");
		unit = v.str("unit");
		decimals = std::clamp((int)v.num("decimals", decimals), 0, 6);
		options.clear();
		for (const json::Value& o : v.get("options").items)
			if (o.type == json::Value::String)
				options.push_back(o.string);
		if (kind == Kind::Mixer)
		{
			for (const auto& a : v.get("audio_inputs").items) if (a.type == json::Value::String) audio_inputs.push_back(a.string);
			audio_inputs.resize(options.size());
		}
		value = clamp(v.num("value", value));
		log = v.flag("log", log);
		high = clamp(v.num("high", high));
		color = color_from_text(v.str("color"), color);
		accent = color_from_text(v.str("accent"), accent);
		background = color_from_text(v.str("background"), background);
	}

	void ControlWidget::write(json::Value& v) const
	{
		v.set("kind", control_kind_names[(int)kind]);
		if (kind == Kind::Piano) v.set("midi_in_bus", midi_in_bus).set("midi_out_bus", midi_out_bus);
		if (kind == Kind::Mixer)
		{
			json::Value inputs = json::Value::array();
			for (const auto& name : audio_inputs) inputs.add(json::Value::of(name));
			v.set("audio_inputs", inputs).set("audio_out", audio_out);
		}
		if (!channel.empty())
			v.set("channel", channel);
		if (!channel_y.empty())
			v.set("channel_y", channel_y);
		v.set("value", value);
		if (kind == Kind::Slider || kind == Kind::Knob || kind == Kind::Stepper || kind == Kind::Joystick || kind == Kind::Keypad || kind == Kind::Piano || kind == Kind::Mixer || kind == Kind::Range)
		{
			v.set("min", min).set("max", max).set("decimals", decimals);
			if (step > 0.0)
				v.set("step", step);
			if (!unit.empty())
				v.set("unit", unit);
		}
		if (log && (kind == Kind::Slider || kind == Kind::Knob || kind == Kind::Range))
			v.set("log", true);
		if (kind == Kind::Range)
			v.set("high", high);
		if (kind == Kind::Button && latch)
			v.set("latch", true);
		if (!style.empty())
			v.set("style", json::Value::of(style));
		if (!icon.empty())
			v.set("icon", json::Value::of(icon));
		if (!label.empty())
			v.set("label", label);
		if (kind == Kind::Selector || kind == Kind::Radio || kind == Kind::Mixer)
		{
			json::Value list = json::Value::array();
			for (const std::string& s : options)
				list.add(json::Value::of(s));
			v.set("options", list);
		}
		v.set("color", color_to_text(color)).set("accent", color_to_text(accent)).set("background", color_to_text(background));
	}

	// ---- Block ----

	bool logic_value(int op, bool a, bool b)
	{
		switch (op)
		{
		case 1: return a || b;
		case 2: return a != b;
		case 3: return !a;
		case 4: return !(a && b);
		case 5: return !(a || b);
		case 6: return a == b;
		case 7: return a;
		default: return a && b;
		}
	}

	int TruthTableWidget::result(int row) const
	{
		if (op == custom)
			return rows[row];
		const bool a = (row >> (inputs.size() - 1)) & 1, b = inputs.size() > 1 && ((row >> (inputs.size() - 2)) & 1), c = row & 1;
		switch (op)
		{
		case 8: return (a != b) | ((a && b) << 1); // sum, carry
		case 9: return (a ^ b ^ c) | (((a && b) || (a && c) || (b && c)) << 1);
		case 10: return c ? b : a; // multiplexer, select C
		case 11: return a ? (b ? 2 : 1) : 0; // demultiplexer, select B
		case 12: return 1 << row; // two-bit decoder
		default: return logic_value(op, a, b);
		}
	}

	void TruthTableWidget::configure(int operation, int input_count, int output_count)
	{
		const int old_inputs = (int)inputs.size();
		std::vector<int> previous;
		if (operation == custom)
			for (int row = 0; row < row_count(); row++)
				previous.push_back(result(row));
		op = std::clamp(operation, 0, custom);
		if (op != custom)
		{
			input_count = op == 3 || op == 7 ? 1 : op == 9 || op == 10 ? 3 : 2;
			output_count = op == 12 ? 4 : op == 8 || op == 9 || op == 11 ? 2 : 1;
		}
		inputs.resize(std::clamp(input_count, 1, max_inputs), "off");
		outputs.resize(std::clamp(output_count, 1, max_outputs));
		rows.resize(row_count());
		if (op == custom)
		{
			const int n = (int)inputs.size(), mask = (1 << outputs.size()) - 1;
			for (int row = 0; row < row_count(); row++)
				rows[row] = previous[n >= old_inputs ? row >> (n - old_inputs) : row << (old_inputs - n)] & mask;
		}
		active_row = -1;
	}

	std::string TruthTableWidget::input_name(int i) const
	{
		if ((op == 10 && i == 2) || (op == 11 && i == 1)) return "SEL";
		if (op == 9 && i == 2) return "Cin";
		return std::string(1, char('A' + i));
	}

	std::string TruthTableWidget::output_name(int i) const
	{
		if (op == 8 || op == 9) return i ? "Cout" : "S";
		return outputs.size() == 1 ? "S" : "S" + std::to_string(i + 1);
	}

	void TruthTableWidget::read(const json::Value& v)
	{
		const auto& in = v.get("inputs").items;
		const auto& out = v.get("outputs").items;
		configure(std::clamp((int)v.num("op", 0), 0, custom), (int)in.size(), (int)out.size());
		for (int i = 0; i < (int)inputs.size() && i < (int)in.size(); i++)
			if (in[i].type == json::Value::String) inputs[i] = in[i].string;
		for (int i = 0; i < (int)outputs.size() && i < (int)out.size(); i++)
			if (out[i].type == json::Value::String) outputs[i] = out[i].string;
		if (op == custom)
		{
			const auto& data = v.get("rows").items;
			for (int i = 0; i < row_count(); i++)
				rows[i] = i < (int)data.size() && data[i].type == json::Value::Number ? (int)std::clamp(data[i].number, 0.0, double((1 << outputs.size()) - 1)) : 0;
		}
	}

	void TruthTableWidget::write(json::Value& v) const
	{
		json::Value in = json::Value::array(), out = json::Value::array(), data = json::Value::array();
		for (const auto& name : inputs) in.add(json::Value::of(name));
		for (const auto& name : outputs) out.add(json::Value::of(name));
		v.set("op", op).set("inputs", in).set("outputs", out);
		if (op == custom)
		{
			for (int bits : rows) data.add(json::Value::of(bits));
			v.set("rows", data);
		}
	}

	static const char* block_kind_names[] = { "generator", "compare", "logic", "math", "timer", "smooth", "integrator", "counter", "pid", "formula", "stopwatch", "pendulum", "spring", "relay", "flip_flop", "shift_register", "binary_counter",
		"saturation", "dead_zone", "ramp", "derivative", "average", "extremum", "edge", "debounce", "delay",
		"rms", "sample_hold", "multiplexer", "interpolation", "window", "noise", "collect", "array", "convert", "quality", "adder", "comparator", "register", "ram", "rom", "alu", "encoder", "decoder", "bus_merge", "bus_split", "quartz", "preset_counter", "state_machine", "schedule", "transfer", "envelope",
		"circuit", "motor", "sensor", "grafcet", "cam", "rack", "belt", "tristate", "bus_resolve", "totalizer",
		"midi_monitor", "midi_transpose", "midi_filter", "midi_scale", "arpeggiator", "drum_machine", "midi_note", "midi_player", "midi_recorder", "midi_clock", "midi_quantize", "midi_learn", "crank", "screw", "cylinder" };

	int BlockWidget::input_count() const
	{
		if (lab())
			return (int)lab_info().inputs.size();
		switch (kind)
		{
		case Kind::Generator: return 1;					// optional activation channel
		case Kind::Compare:
		case Kind::Smooth: return 1;
		case Kind::Logic: return op == 3 || op == 7 ? 1 : 2;				// NOT reads A alone
		case Kind::Timer: return 1;
		case Kind::Integrator:
		case Kind::Counter:
		case Kind::Math:
		case Kind::Pid:
		case Kind::Stopwatch:
		case Kind::Relay: return 2;
		case Kind::FlipFlop: return op == 0 ? 2 : op == 2 ? 4 : 3;
		case Kind::ShiftRegister:
		case Kind::BinaryCounter: return 3;
		case Kind::Formula:
		case Kind::Pendulum:
		case Kind::Spring: return 3;
		case Kind::Extremum: return 2;
		case Kind::Saturation:
		case Kind::DeadZone:
		case Kind::Ramp:
		case Kind::Derivative:
		case Kind::Average:
		case Kind::Edge:
		case Kind::Debounce:
		case Kind::Delay:
		case Kind::Rms:
		case Kind::Interpolation:
		case Kind::Window:
		case Kind::Noise:
		case Kind::Convert:
		case Kind::Quality: return 1;
		case Kind::Collect: return op == 1 ? 3 : 1;
		case Kind::Array: return op == 0 ? 2 : 1;
		case Kind::SampleHold: return 2;
		case Kind::Multiplexer: return 3;
		case Kind::Comparator: return 2;
		case Kind::Rom: return 1;
		case Kind::Adder:
		case Kind::Register:
		case Kind::Ram:
		case Kind::Alu: return 3;
		case Kind::Encoder:
		case Kind::BusMerge: return (int)bit_outputs.size();
		case Kind::Decoder: return 2;
		case Kind::BusSplit: return 1;
		case Kind::Quartz: return 1;
		case Kind::PresetCounter: return 3;
		case Kind::StateMachine: return 4;
		case Kind::Schedule: return 1;
		case Kind::Transfer:
		case Kind::Envelope: return 1;
		}
		return 0;
	}

	const char* BlockWidget::input_name(int i) const
	{
		if (gathers())
		{
			static const char* const lines[] = { "I0", "I1", "I2", "I3", "I4", "I5", "I6", "I7", "I8", "I9", "I10", "I11", "I12", "I13", "I14", "I15" };
			return lines[i & 15];
		}
		if (kind == Kind::Decoder) return i == 0 ? "A" : "EN";
		if (lab()) return lab_info().inputs[i];
		if (kind == Kind::Transfer) return "U";
		if (kind == Kind::Envelope) return "GATE";
		if (kind == Kind::StateMachine) return i == 0 ? "A" : i == 1 ? "B" : i == 2 ? "C" : "R";
		if (kind == Kind::Quartz || kind == Kind::Schedule) return "EN";
		if (kind == Kind::PresetCounter) return i == 0 ? "CLK" : i == 1 ? "LOAD" : "P";
		if (kind == Kind::Adder && i == 2) return "CI";
		if (kind == Kind::Alu && i == 2) return "OP";
		if (kind == Kind::Register) return i == 0 ? "D" : i == 1 ? "CLK" : "R";
		if (kind == Kind::Ram) return i == 0 ? "ADR" : i == 1 ? "D" : "WE";
		if (kind == Kind::Rom) return "ADR";
		if (bit_register()) return i == 0 ? (kind == Kind::ShiftRegister ? "D" : "EN") : i == 1 ? "CLK" : "R";
		if (kind == Kind::FlipFlop)
		{
			if (op == 0) return i == 0 ? "S" : "R";
			if (i == clock_input()) return "CLK";
			if (i == input_count() - 1) return "R";
			return op == 1 ? "D" : op == 2 ? (i == 0 ? "J" : "K") : "T";
		}
		if (kind == Kind::Generator || (kind == Kind::Relay && i == 1))
			return "EN";
		if (kind == Kind::Pid)
			return i == 0 ? "SP" : "PV";
		if (kind == Kind::Pendulum)
			return i == 0 ? "L" : i == 1 ? "D" : "R";
		if (kind == Kind::Spring)
			return i == 0 ? "K" : i == 1 ? "M" : "D";						// setpoint, process value
		if ((kind == Kind::Integrator || kind == Kind::Counter || kind == Kind::Stopwatch || kind == Kind::Extremum) && i == 1)
			return "R";											// reset
		if (kind == Kind::SampleHold && i == 1)
			return "T";
		if (kind == Kind::Multiplexer && i == 2)
			return "S";
		return i == 0 ? "A" : i == 1 ? "B" : "C";
	}

	std::string BlockWidget::output_name(int i) const
	{
		if (kind == Kind::Comparator) return i == 0 ? "GT" : i == 1 ? "EQ" : "LT";
		if (kind == Kind::Adder) return i == 0 ? "S" : "CO";
		if (kind == Kind::Alu) return i == 0 ? "Q" : "C";
		if (lab()) return lab_info().outputs[i];
		if (kind == Kind::Encoder) return i == 0 ? "Q" : "V";
		if (kind == Kind::PresetCounter) return i == 0 ? "Q" : "TC";
		if (fanned() && !bit_register()) return i == 0 ? "N" : "Q" + std::to_string(i - 1);
		if (arithmetic()) return "Q";
		if (bit_register()) return i == 0 ? "N" : "Q" + std::to_string(i - 1);
		return i == 0 ? "Q" : "Q\xcc\x85";
	}

	double BlockWidget::output_value(int i, double value) const
	{
		if (fanned())
			return i == 0 ? value : ((unsigned)value >> (i - 1)) & 1u;
		if (kind == Kind::Encoder)
			return i == 0 ? std::fmod(value, 256.0) : std::floor(value / 256.0);
		if (kind == Kind::Comparator)
			return ((unsigned)value >> i) & 1u;
		if (kind == Kind::Adder || kind == Kind::Alu || kind == Kind::PresetCounter)
			return i == 0 ? std::fmod(value, std::ldexp(1.0, width)) : std::floor(value / std::ldexp(1.0, width));
		return value;
	}

	void BlockWidget::read(const json::Value& v)
	{
		const std::string name = v.str("kind");
		for (int i = 0; i < (int)std::size(block_kind_names); i++)
			if (name == block_kind_names[i])
				kind = (Kind)i;
		op = std::max((int)v.num("op", op), 0);
		if (kind == Kind::FlipFlop) op = std::min(op, 3);
		const json::Value& list = v.get("inputs");
		if (kind == Kind::BinaryCounter) inputs[0].value = 1.0;
		if (kind == Kind::Decoder) inputs[1].value = 1.0;
		if (kind == Kind::Quartz) inputs[0].value = 1.0, gain = v.num("frequency", 1.0), amplitude = v.num("duty", 50.0);
		if (kind == Kind::PresetCounter) inputs[2].value = 10.0, base = (int)v.num("base", 16);
		for (int i = 0; i < input_slots && i < (int)list.items.size(); i++)
		{
			const json::Value& in = list.items[i];
			if (in.type == json::Value::String)
				inputs[i].channel = in.string;
			else if (in.type == json::Value::Number)
				inputs[i].value = in.number;
		}
		output = v.str("output");
		output_not = v.str("output_not");
		output_third = v.str("output_third");
		if (lab())
		{
			const std::string params = v.str("params", lab_info().params);
			const auto& names = v.get("bit_outputs").items;
			reset_lab();
			data = params;
			for (size_t i = 0; i < bit_outputs.size() && i < names.size(); i++)
				bit_outputs[i] = names[i].string;
		}
		width = std::clamp((int)v.num("bits", width), 1, 32);
		if (!lab())
		data = v.str(kind == Kind::StateMachine ? "transitions" : kind == Kind::Schedule ? "ranges" : kind == Kind::Transfer ? "coefficients" : kind == Kind::Envelope ? "envelope" : "data");
		if (kind == Kind::Envelope && data.empty()) data = "0.1 0.2 0.7 0.5";
		if (kind == Kind::Transfer && data.empty()) data = "1 / 1 1";
		if (kind == Kind::Schedule) inputs[0].value = 1.0;
		initial_q = v.flag("initial_q", false);
		if (fanned() || gathers())
		{
			const auto& names = v.get("bit_outputs").items;
			bit_outputs.resize(std::clamp((int)v.num("bits", names.empty() ? 4 : (int)names.size()), 1, max_bits));
			for (int i = 0; i < (int)bit_outputs.size() && i < (int)names.size(); i++)
				if (names[i].type == json::Value::String) bit_outputs[i] = names[i].string;
		}
		period = std::max(v.num("period", period), 1e-3);
		amplitude = v.num("amplitude", amplitude);
		offset = v.num("offset", offset);
		threshold = v.num("threshold", threshold);
		hysteresis = std::max(v.num("hysteresis", hysteresis), 0.0);
		gain = v.num("gain", gain);
		kp = v.num("kp", kp);
		ki = v.num("ki", ki);
		kd = v.num("kd", kd);
		min = v.num("min", min);
		max = v.num("max", max);
		if (!v.str("formula").empty())
			formula = v.str("formula");
		points = v.str("points", points);
		shown = v.flag("shown", shown);
		if (kind != Kind::Generator && kind != Kind::Relay && !sequential() && v.get("enabled_if").type != json::Value::String && !shown
			&& (v.get("shown").type == json::Value::Bool || v.get("visible_if").type != json::Value::String))
			set_visibility(false);
		if (kind == Kind::Generator && v.get("enabled_if").type != json::Value::String)
		{
			// Migrate old visibility and generator-specific activation to the common channels.
			if (v.get("enabled").type != json::Value::Bool && list.items.empty() && !shown)
				set_visibility(false);
			const bool fixed = list.items.empty() || list.items[0].type != json::Value::Number || list.items[0].number != 0.0;
			if (!v.flag("enabled", fixed))
				enabled_if = "off";
			else if (!inputs[0].channel.empty())
				enabled_if = inputs[0].channel;
			active = enabled_if != "off" && enabled_if != "false";
		}
		label = v.str("label");
		accent = color_from_text(v.str("accent"), accent);
	}

	void BlockWidget::write(json::Value& v) const
	{
		v.set("kind", block_kind_names[(int)kind]).set("op", op);
		// each input: the name of its channel, or its fixed value
		json::Value list = json::Value::array();
		for (int i = 0; kind != Kind::Generator && i < input_count(); i++)
			list.add(inputs[i].channel.empty() ? json::Value::of(inputs[i].value) : json::Value::of(inputs[i].channel));
		if (!list.items.empty())
			v.set("inputs", list);
		if (!output.empty())
			v.set("output", output);
		switch (kind)
		{
		case Kind::FlipFlop: v.set("output_not", output_not).set("initial_q", initial_q); break;
		case Kind::StateMachine: v.set("transitions", data); break;
		case Kind::Schedule: v.set("ranges", data); break;
		case Kind::Circuit:
		case Kind::Motor:
		case Kind::Sensor:
		case Kind::Grafcet:
		case Kind::Cam:
		case Kind::Rack:
		case Kind::Belt:
		case Kind::TriState:
		case Kind::BusResolve:
		case Kind::Totalizer:
		case Kind::MidiMonitor:
		case Kind::MidiTranspose:
		case Kind::MidiFilter:
		case Kind::MidiScale:
		case Kind::Arpeggiator:
		case Kind::DrumMachine:
		case Kind::MidiNote:
		case Kind::MidiPlayer:
		case Kind::MidiRecorder:
		case Kind::MidiClock:
		case Kind::MidiQuantize:
		case Kind::MidiLearn:
		case Kind::Crank:
		case Kind::Screw:
		case Kind::Cylinder:
		{
			json::Value names = json::Value::array();
			for (const auto& name : bit_outputs)
				names.add(json::Value::of(name));
			v.set("params", data).set("bit_outputs", names);
			break;
		}
		case Kind::Transfer: v.set("coefficients", data); break;
		case Kind::Envelope: v.set("envelope", data); break;
		case Kind::Quartz: v.set("frequency", gain).set("duty", amplitude); break;
		case Kind::PresetCounter: v.set("bits", width).set("base", base).set("output_not", output_not); break;
		case Kind::Encoder:
		case Kind::BusMerge: v.set("bits", (int)bit_outputs.size()).set("output_not", output_not); break;
		case Kind::Decoder:
		case Kind::BusSplit:
		case Kind::ShiftRegister:
		case Kind::BinaryCounter:
		{
			json::Value names = json::Value::array();
			for (const auto& name : bit_outputs) names.add(json::Value::of(name));
			v.set("bits", (int)bit_outputs.size()).set("bit_outputs", names);
			break;
		}
		case Kind::Adder:
		case Kind::Alu: v.set("bits", width).set("output_not", output_not); break;
		case Kind::Comparator: v.set("output_not", output_not).set("output_third", output_third); break;
		case Kind::Register: v.set("bits", width); break;
		case Kind::Ram:
		case Kind::Rom: v.set("bits", width).set("data", data); break;
		case Kind::Generator: v.set("period", period).set("amplitude", amplitude).set("offset", offset); break;
		case Kind::Compare: v.set("threshold", threshold).set("hysteresis", hysteresis); break;
		case Kind::Timer:
		case Kind::Smooth:
		case Kind::Average:
		case Kind::Debounce:
		case Kind::Delay:
		case Kind::Rms:
		case Kind::Window:
		case Kind::Quality: v.set("period", period); break;
		case Kind::Convert: v.set("gain", gain); break;
		case Kind::Noise: v.set("amplitude", amplitude); break;
		case Kind::Collect: v.set("period", period).set("max", max); break;
		case Kind::Interpolation: v.set("points", points); break;
		case Kind::Saturation: v.set("min", min).set("max", max); break;
		case Kind::DeadZone: v.set("threshold", threshold); break;
		case Kind::Ramp: v.set("gain", gain); break;
		case Kind::Integrator: v.set("gain", gain).set("min", min).set("max", max); break;
		case Kind::Formula: v.set("formula", formula); break;
		case Kind::Pendulum:
		case Kind::Spring: v.set("amplitude", amplitude); break;
		case Kind::Pid: v.set("kp", kp).set("ki", ki).set("kd", kd).set("min", min).set("max", max); break;
		default: break;
		}
		if (!label.empty())
			v.set("label", label);
		v.set("accent", color_to_text(accent));
	}

	// ---- Gear ----

	namespace
	{
		double involute(double a) { return std::tan(a) - a; }

		// Half thickness (as an angle) of a tooth at the radius r: base radius rb, pressure angle a, z teeth
		double half_angle(double r, double rb, double a, int z)
		{
			return 3.14159265358979 / (2.0 * z) + involute(a) - involute(std::acos(std::min(1.0, rb / r)));
		}
	}

	bool GearWidget::outline(std::vector<float>& xy, float& root) const
	{
		xy.clear();
		const double pi = 3.14159265358979;
		const int z = teeth;
		if (z < 3 || pressure < 1.0 || pressure >= 45.0)
			return false;
		// in modules first, then brought to a tip radius of 1
		const double m = 1.0, a = pressure * pi / 180.0;
		const double rp = m * (z + shift) / 2.0, rb = m * z / 2.0 * std::cos(a), rr = rp - dedendum * m;
		double ra = rp + m * (1.0 + tip / 2.0);
		if (rr < 0.01 * m || ra <= rr)
			return false;
		const double r0 = std::max(rb, rr);
		// the tip cannot be thinner than a point
		if (half_angle(ra, rb, a, z) < 0.0)
		{
			double lo = r0, hi = ra;
			for (int i = 0; i < 60; i++)
			{
				const double mid = (lo + hi) / 2.0;
				(half_angle(mid, rb, a, z) > 0.0 ? lo : hi) = mid;
			}
			ra = lo;
		}
		if (ra <= r0)
			return false;
		const int steps = 6;
		std::vector<std::pair<double, double>> flank;		// (radius, half angle)
		for (int i = 0; i <= steps; i++)
		{
			const double r = r0 + (ra - r0) * i / steps;
			flank.push_back({ r, half_angle(r, rb, a, z) });
		}
		const double step = 2.0 * pi / z, scale = 1.0 / ra;
		auto put = [&](double r, double ang) { xy.push_back((float)(r * scale * std::cos(ang))); xy.push_back((float)(r * scale * std::sin(ang))); };
		for (int i = 0; i < z; i++)
		{
			const double c = step * i;
			if (flank[0].first > rr + 1e-9)
				put(rr, c - flank[0].second);
			for (const auto& [r, h] : flank)
				put(r, c - h);
			for (auto it = flank.rbegin(); it != flank.rend(); ++it)
				put(it->first, c + it->second);
			if (flank[0].first > rr + 1e-9)
				put(rr, c + flank[0].second);
			// the root up to the next tooth
			const double from = c + flank[0].second, to = c + step - flank[0].second;
			for (int k = 1; k < 4; k++)
				put(rr, from + (to - from) * k / 4.0);
		}
		root = (float)(rr * scale);
		return true;
	}

	void GearWidget::read(const json::Value& v)
	{
		teeth = std::clamp((int)v.num("teeth", teeth), 3, 400);
		pressure = std::clamp(v.num("pressure", pressure), 1.0, 44.0);
		dedendum = std::max(v.num("dedendum", dedendum), 0.1);
		shift = v.num("shift", shift);
		tip = v.num("tip", tip);
		spokes = std::clamp((int)v.num("spokes", spokes), 0, 12);
		hub = std::clamp(v.num("hub", hub), 0.0, 0.8);
		speed = v.num("speed", speed);
		channel = v.str("channel");
		mesh = v.str("mesh");
		output = v.str("output");
		color = color_from_text(v.str("color"), color);
		edge = color_from_text(v.str("edge"), edge);
		hole = color_from_text(v.str("hole"), hole);
	}

	void GearWidget::write(json::Value& v) const
	{
		v.set("teeth", teeth).set("pressure", pressure).set("dedendum", dedendum);
		if (shift != 0.0 || tip != 0.0)
			v.set("shift", shift).set("tip", tip);
		v.set("spokes", spokes).set("hub", hub);
		if (mesh.empty())
			v.set("speed", speed);
		if (!channel.empty() && mesh.empty())
			v.set("channel", channel);
		if (!mesh.empty())
			v.set("mesh", mesh);
		if (!output.empty())
			v.set("output", output);
		v.set("color", color_to_text(color)).set("edge", color_to_text(edge)).set("hole", color_to_text(hole));
	}

	// ---- Connection ----

	bool ConnectionWidget::unlock()
	{
		std::string plain;
		json::Value data;
		if (!secret::open(secret, plain) || !json::parse(plain, data))
			return false;
		host = data.str("host"), port = (int)data.num("port", 5432), file = data.str("base");
		db_user = data.str("user"), db_password = data.str("password");
		locked = false;
		return true;
	}

	void ConnectionWidget::seal()
	{
		json::Value data = json::Value::object();
		data.set("host", json::Value::of(host)).set("port", port).set("base", json::Value::of(file));
		data.set("user", json::Value::of(db_user)).set("password", json::Value::of(db_password));
		secret = secret::seal(json::dump(data, false));
	}

	void ConnectionWidget::read(const json::Value& v)
	{
		const std::string p = v.str("protocol");
		protocol = p == "gamepad" ? Protocol::Gamepad : p == "midi" ? Protocol::Midi : p == "serial" ? Protocol::Serial : p == "modbus" ? Protocol::Modbus : p == "http" ? Protocol::Http : p == "udp" ? Protocol::Udp : p == "osc" ? Protocol::Osc : p == "websocket" ? Protocol::Websocket : p == "modbus_rtu" ? Protocol::ModbusRtu : p == "serial_binary" ? Protocol::SerialBinary : p == "hid" ? Protocol::Hid : p == "ble" ? Protocol::Ble : p == "file" ? Protocol::File : p == "database" ? Protocol::Database : Protocol::Mqtt;
		driver = v.str("driver", "sqlite");
		file = v.str("file");
		file_mode = (FileMode)std::clamp((int)v.num("file_mode", 0.0), 0, 2);
		trigger = v.str("trigger");
		listen = std::clamp((int)v.num("listen", listen), 0, 65535);
		unit = std::clamp((int)v.num("unit", unit), 0, 255);
		if (!v.str("path").empty())
			path = v.str("path");
		period = std::clamp(v.num("period", period), 0.1, 3600.0);
		serial_port = v.str("serial_port");
		even_parity = v.flag("even_parity", false);
		hid_device = v.str("hid_device");
		ble_device = v.str("ble_device");
		if (v.get("frame_header").type == json::Value::String)
			frame_header = v.str("frame_header");
		frame_length = std::clamp((int)v.num("frame_length", frame_length), 1, 1024);
		frame_check = std::clamp((int)v.num("frame_check", 0.0), 0, 3);
		baud = std::clamp((int)v.num("baud", baud), 300, 4000000);
		midi_in = v.str("midi_in"), midi_out = v.str("midi_out");
		midi_in_bus = v.str("midi_in_bus"), midi_out_bus = v.str("midi_out_bus");
		device = std::clamp((int)v.num("device", 0.0), 0, 15);
		host = v.str("host");
		if (host.empty())
			host = "localhost";
		port = std::clamp((int)v.num("port", port), 1, 65535);
		secure = v.flag("tls", secure);
		qos = std::clamp((int)v.num("qos", qos), 0, 1);
		client_id = v.str("client_id");
		replay = v.str("replay");
		read_only = v.flag("read_only", false);
		silence = std::clamp(v.num("silence", 0.0), 0.0, 86400.0);
		rows.clear();
		for (const json::Value& r : v.get("rows").items)
		{
			Row row;
			row.topic = r.str("topic");
			row.channel = r.str("channel");
			row.field = r.str("field");
			row.send = r.str("direction") == "send";
			row.words = r.flag("words", false);
			row.retain = r.flag("retain", false);
			row.unit = r.str("unit");
			row.has_safe = r.get("safe").type == json::Value::Number;
			row.safe = r.num("safe", 0.0);
			if (const auto& range = r.get("range").items; range.size() == 4)
			{
				row.scaled = true;
				for (int i = 0; i < 2; i++)
					row.device[i] = range[i].number, row.range[i] = range[i + 2].number;
			}
			rows.push_back(row);
		}
		shown = v.flag("shown", shown);
		if (v.get("enabled_if").type != json::Value::String && !shown
			&& (v.get("shown").type == json::Value::Bool || v.get("visible_if").type != json::Value::String))
			set_visibility(false);
		label = v.str("label");
		secret = v.str("secret");
		// a server not yet described: the usual port of PostgreSQL rather than the one of MQTT
		if (server() && secret.empty() && port == 1883)
			port = driver == "sqlserver" ? 1433 : 5432;
		locked = !secret.empty();
		if (locked)
			unlock();
	}

	void ConnectionWidget::write(json::Value& v) const
	{
		if (protocol == Protocol::Gamepad)
			v.set("protocol", "gamepad").set("device", device);
		else if (protocol == Protocol::Midi)
			v.set("protocol", "midi").set("midi_in", midi_in).set("midi_out", midi_out).set("midi_in_bus", midi_in_bus).set("midi_out_bus", midi_out_bus);
		else if (protocol == Protocol::Serial)
			v.set("protocol", "serial").set("serial_port", serial_port).set("baud", baud);
		else if (protocol == Protocol::Modbus)
			v.set("protocol", "modbus").set("host", host).set("port", port).set("unit", unit).set("period", period);
		else if (protocol == Protocol::Http)
			v.set("protocol", "http").set("host", host).set("port", port).set("path", path).set("period", period).set("tls", secure);
		else if (protocol == Protocol::Udp || protocol == Protocol::Osc)
			v.set("protocol", protocol == Protocol::Udp ? "udp" : "osc").set("host", host).set("port", port).set("listen", listen);
		else if (protocol == Protocol::ModbusRtu)
		{
			v.set("protocol", "modbus_rtu").set("serial_port", serial_port).set("baud", baud).set("unit", unit).set("period", period);
			if (even_parity)
				v.set("even_parity", true);
		}
		else if (protocol == Protocol::SerialBinary)
		{
			v.set("protocol", "serial_binary").set("serial_port", serial_port).set("baud", baud);
			v.set("frame_header", json::Value::of(frame_header)).set("frame_length", frame_length).set("frame_check", frame_check);
			if (even_parity)
				v.set("even_parity", true);
		}
		else if (protocol == Protocol::Hid)
			v.set("protocol", "hid").set("hid_device", hid_device);
		else if (protocol == Protocol::Ble)
			v.set("protocol", "ble").set("ble_device", ble_device).set("period", period);
		else if (protocol == Protocol::Database)
		{
			v.set("protocol", "database").set("driver", json::Value::of(driver)).set("period", period);
			// the data of a server never go in clear
			if (!server())
				v.set("file", json::Value::of(file));
			else if (!secret.empty())
				v.set("secret", json::Value::of(secret));
		}
		else if (protocol == Protocol::File)
		{
			v.set("protocol", "file").set("file", json::Value::of(file)).set("file_mode", (int)file_mode);
			if (!trigger.empty())
				v.set("trigger", json::Value::of(trigger));
		}
		else if (protocol == Protocol::Websocket)
			v.set("protocol", "websocket").set("host", host).set("port", port).set("path", path);
		else
			v.set("protocol", "mqtt").set("host", host).set("port", port).set("tls", secure).set("qos", qos);
		if (!client_id.empty())
			v.set("client_id", client_id);
		if (!replay.empty())
			v.set("replay", json::Value::of(replay));
		if (read_only)
			v.set("read_only", true);
		if (silence > 0.0)
			v.set("silence", silence);
		json::Value list = json::Value::array();
		for (const Row& row : rows)
		{
			json::Value r = json::Value::object();
			r.set("topic", row.topic).set("channel", row.channel).set("direction", row.send ? "send" : "receive");
			if (!row.field.empty())
				r.set("field", row.field);
			if (row.words)
				r.set("words", true);
			if (row.retain)
				r.set("retain", true);
			if (!row.unit.empty())
				r.set("unit", json::Value::of(row.unit));
			if (row.scaled)
				r.set("range", json::Value::array().add(json::Value::of(row.device[0])).add(json::Value::of(row.device[1]))
					.add(json::Value::of(row.range[0])).add(json::Value::of(row.range[1])));
			if (row.has_safe)
				r.set("safe", row.safe);
			list.add(r);
		}
		v.set("rows", list);
		if (!label.empty())
			v.set("label", label);
	}

	// ---- Generative ----

	static const char* generative_names[] = { "fractal", "noise", "tiling", "particles", "reaction", "plant", "terrain", "shader", "solid" };
	static const char* solid_names[] = { "cube", "sphere", "torus", "relief" };
	static const char* camera_names[] = { "orbit", "iso", "fps" };
	static const char* terrain_names[] = { "mountains", "valley", "canyon" };
	static const char* combine_names[] = { "none", "noise", "fractal", "relief" };
	static const char* operation_names[] = { "mix", "multiply", "difference", "distort" };

	void GenerativeWidget::read(const json::Value& value)
	{
		const std::string name = value.str("kind");
		for (int i = 0; i < 9; i++)
			if (name == generative_names[i])
				kind = (Kind)i;
		channel_a = value.str("channel_a");
		channel_b = value.str("channel_b");
		channel_detail = value.str("channel_detail");
		channel_speed = value.str("channel_speed");
		channel_seed = value.str("channel_seed");
		channel_color = value.str("channel_color");
		channel_accent = value.str("channel_accent");
		channel_background = value.str("channel_background");
		channel_out = value.str("channel_out");
		channel_data = value.str("channel_data");
		channel_altitude = value.str("channel_altitude");
		channel_heading = value.str("channel_heading");
		channel_fog = value.str("channel_fog");
		channel_distance = value.str("channel_distance");
		path = value.str("path");
		channel_path_at = value.str("channel_path_at");
		const std::string second = value.str("combine"), how = value.str("operation");
		for (int i = 0; i < 4; i++)
		{
			if (second == combine_names[i])
				combine = i;
			if (how == operation_names[i])
				operation = i;
		}
		amount = std::clamp(value.num("amount", amount), 0.0, 1.0);
		channel_amount = value.str("channel_amount");
		path_at = std::clamp(value.num("path_at", path_at), 0.0, 1.0);
		smooth = std::clamp(value.num("smooth", smooth), 0.0, 10.0);
		distance = std::clamp(value.num("distance", distance), 1.0, 30.0);
		code = value.str("shader");
		const std::string body = value.str("solid");
		const std::string seen = value.str("camera");
		for (int i = 0; i < 3; i++)
			if (seen == camera_names[i])
				camera = i;
		for (int i = 0; i < 4; i++)
			if (body == solid_names[i])
				solid = i;
		image = value.str("image");
		output = value.str("output");
		input = value.str("input");
		const std::string form = value.str("shape");
		for (int i = 0; i < 3; i++)
			if (form == terrain_names[i])
				shape = i;
		altitude = std::clamp(value.num("altitude", altitude), 0.0, 1.0);
		heading = std::clamp(value.num("heading", heading), -180.0, 180.0);
		fog = std::clamp(value.num("fog", fog), 0.0, 1.0);
		a = std::clamp(value.num("a", a), 0.0, 1.0);
		b = std::clamp(value.num("b", b), 0.0, 1.0);
		range = value.num("range", range);
		detail = std::clamp((int)value.num("detail", detail), 1, 10);
		seed = (int)value.num("seed", seed);
		speed = std::clamp(value.num("speed", speed), 0.0, 10.0);
		color = color_from_text(value.str("color"), color);
		accent = color_from_text(value.str("accent"), accent);
		background = color_from_text(value.str("background"), background);
	}

	void GenerativeWidget::write(json::Value& value) const
	{
		if (combine > 0)
		{
			value.set("combine", combine_names[combine]).set("operation", operation_names[operation]).set("amount", amount);
			if (!channel_amount.empty())
				value.set("channel_amount", channel_amount);
		}
		value.set("kind", generative_names[(int)kind]);
		const std::pair<const char*, const std::string*> channels[] = { { "channel_a", &channel_a }, { "channel_b", &channel_b },
			{ "channel_detail", &channel_detail }, { "channel_speed", &channel_speed }, { "channel_seed", &channel_seed },
			{ "channel_color", &channel_color }, { "channel_accent", &channel_accent }, { "channel_background", &channel_background },
			{ "channel_out", &channel_out }, { "channel_data", &channel_data }, { "channel_altitude", &channel_altitude },
			{ "channel_heading", &channel_heading }, { "channel_fog", &channel_fog }, { "channel_distance", &channel_distance }, { "channel_path_at", &channel_path_at } };
		for (const auto& [key, channel] : channels)
			if (!channel->empty())
				value.set(key, *channel);
		if (kind == Kind::Terrain)
			value.set("shape", terrain_names[shape]).set("altitude", altitude).set("heading", heading).set("fog", fog);
		if (!code.empty())
			value.set("shader", code);
		if (!image.empty())
			value.set("image", image);
		if (!output.empty())
			value.set("output", output);
		if (!input.empty())
			value.set("input", input);
		if (kind == Kind::Solid)
		{
			value.set("solid", solid_names[solid]).set("distance", distance).set("camera", camera_names[camera]);
		if (!path.empty())
			value.set("path", path).set("path_at", path_at).set("smooth", smooth);
		}
		value.set("a", a).set("b", b).set("range", range).set("detail", detail).set("seed", seed).set("speed", speed)
			.set("color", color_to_text(color)).set("accent", color_to_text(accent)).set("background", color_to_text(background));
	}

	// ---- Camera ----

	void CameraWidget::read(const json::Value& value)
	{
		device = value.str("device");
		slide = value.str("slide");
		mirror = value.flag("mirror", mirror);
		circle = value.flag("circle", circle);
		radius = std::max((float)value.num("radius", radius), 0.0f);
		zoom = std::clamp((float)value.num("zoom", zoom), 1.0f, 8.0f);
		border = std::max((float)value.num("border", border), 0.0f);
		border_color = color_from_text(value.str("border_color"), border_color);
	}

	void CameraWidget::write(json::Value& value) const
	{
		if (!device.empty())
			value.set("device", device);
		if (!slide.empty())
			value.set("slide", slide);
		value.set("mirror", mirror).set("circle", circle).set("radius", radius).set("zoom", zoom)
			.set("border", border).set("border_color", color_to_text(border_color));
	}

	// ---- Data ----

	static const char* view_names[] = { "table", "line", "area", "bars", "scatter", "pie", "hbars", "donut", "combo", "histogram", "box", "radar", "heatmap", "bubble", "waterfall", "funnel", "treemap" };

	const char* DataWidget::view_name(View v)
	{
		return view_names[(int)v];
	}

	DataWidget::Names DataWidget::names(const data::Table& table, int column) const
	{
		if (column >= 0 && column < (int)columns.size())
			return columns[column];
		return column >= 0 && column < (int)table.columns.size() ? Names{ table.columns[column].name, table.columns[column].unit } : Names{};
	}

	void DataWidget::read(const json::Value& value)
	{
		file = value.str("file");
		text = value.str("data");
		const std::string separator = value.str("separator"), decimal = value.str("decimal");
		format.separator = separator.empty() ? 0 : separator[0];
		format.decimal = decimal.empty() ? 0 : decimal[0];
		format.header = std::max((int)value.num("header", -1.0), -1);
		format.units = (int)value.num("units_row", -1.0);
		format.day_first = (int)value.num("day_first", -1.0);
		format.types = value.str("types");
		follow = value.flag("follow");
		join = value.str("join");
		computed = value.str("computed");
		filter = value.str("filter");
		summary = value.str("summary");
		columns.clear();
		for (const json::Value& c : value.get("columns").items)
			columns.push_back({ c.str("name"), c.str("unit") });
		const std::string name = value.str("view");
		for (int i = 0; i < views; i++)
			if (name == view_names[i])
				view = (View)i;
		x = std::max((int)value.num("x_column", -1.0), -1);
		y.clear();
		for (const json::Value& s : value.get("series").items)
			y.push_back({ std::max((int)s.num("column"), 0), color_from_text(s.str("color"), 0) });
		title = value.str("title"), x_title = value.str("x_title"), y_title = value.str("y_title");
		size = std::clamp((float)value.num("size", size), 1.0f, 1000.0f);
		color = color_from_text(value.str("color"), color);
		background = color_from_text(value.str("background"), background);
		grid = value.flag("grid", grid), legend = value.flag("legend", legend);
		markers = value.flag("markers", markers), values = value.flag("values", values), stacked = value.flag("stacked", stacked);
		const json::Value& range = value.get("range");
		own_range = range.items.size() == 2;
		if (own_range)
			y_min = (float)range.items[0].number, y_max = (float)range.items[1].number;
	}

	void DataWidget::write(json::Value& value) const
	{
		value.set("file", file);
		if (!text.empty())
			value.set("data", text);
		if (format.separator)
			value.set("separator", std::string(1, format.separator));
		if (format.decimal)
			value.set("decimal", std::string(1, format.decimal));
		if (!format.types.empty())
			value.set("types", format.types);
		if (follow)
			value.set("follow", true);
		if (!join.empty())
			value.set("join", join);
		if (!computed.empty())
			value.set("computed", computed);
		if (!filter.empty())
			value.set("filter", filter);
		if (!summary.empty())
			value.set("summary", summary);
		value.set("header", format.header).set("units_row", format.units).set("day_first", format.day_first);
		json::Value list = json::Value::array();
		for (const Names& c : columns)
			list.add(json::Value::object().set("name", c.name).set("unit", c.unit));
		value.set("columns", std::move(list)).set("view", view_name(view)).set("x_column", x);
		json::Value series = json::Value::array();
		for (const Series& s : y)
		{
			json::Value item = json::Value::object();
			item.set("column", s.column);
			if (s.color & 0xFF)
				item.set("color", color_to_text(s.color));
			series.add(std::move(item));
		}
		value.set("series", std::move(series));
		if (!title.empty())
			value.set("title", title);
		if (!x_title.empty())
			value.set("x_title", x_title);
		if (!y_title.empty())
			value.set("y_title", y_title);
		value.set("size", size).set("color", color_to_text(color));
		if (background & 0xFF)
			value.set("background", color_to_text(background));
		value.set("grid", grid).set("legend", legend).set("markers", markers).set("values", values).set("stacked", stacked);
		if (own_range)
			value.set("range", json::Value::array().add(json::Value::of((double)y_min)).add(json::Value::of((double)y_max)));
	}
}
