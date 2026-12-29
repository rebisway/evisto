// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "editor/panels/physics_panel.h"
#include "common/body_layout.h"
#include "common/i18n.h"
#include "editor/panels/rows.h"
#include "gpu/passes.h"
#include "gpu/solid.h"
#include "imgui_widgets.h"
#include "model/widgets/physics.h"
#include <algorithm>
#include <cfloat>

namespace w = imgui_widgets;

namespace ui
{
	namespace
	{
		using Body = model::PhysicsWidget::Body;
		using Joint = model::PhysicsWidget::Joint;
		using Port = model::PhysicsWidget::Port;

		template<class Item> std::vector<std::string> names_of(const std::vector<Item>& items)
		{
			std::vector<std::string> names;
			for (const Item& item : items)
				names.push_back(item.name);
			return names;
		}

		template<class Choice> bool choice(const char* key, Choice& value, const std::vector<std::string>& names)
		{
			int i = (int)value;
			label_row(key);
			ImGui::PushID(key);
			const bool changed = w::combo("##choice", names, i) && i >= 0;
			ImGui::PopID();
			if (changed)
				value = (Choice)i;
			return changed;
		}

		// The list and the buttons which add, copy and remove; true when `items` changed
		template<class Item> bool list_rows(const char* key, model::PhysicsWidget& p, std::vector<Item>& items, int& chosen, const char* stem)
		{
			bool changed = false;
			ImGui::PushID(key);
			chosen = std::clamp(chosen, 0, std::max((int)items.size() - 1, 0));
			if (!items.empty())
			{
				label_row(key);
				int i = chosen;
				if (w::combo("##chosen", names_of(items), i) && i >= 0)
					chosen = i;
			}
			w::row("");
			auto add = [&](Item item) {
				item.name = p.free_name(stem);
				items.push_back(std::move(item));
				chosen = (int)items.size() - 1;
				changed = true;
			};
			if (ImGui::Button(TR("BTN_ADD")))
				add(Item());
			if (!items.empty())
			{
				ImGui::SameLine();
				if (ImGui::Button(TR("BTN_DUPLICATE")))
					add(items[chosen]);
				w::row("");
				if (ImGui::Button(TR("BTN_DELETE")))
				{
					items.erase(items.begin() + chosen);
					chosen = std::max(chosen - 1, 0);
					changed = true;
				}
			}
			ImGui::PopID();
			return changed;
		}
	}

	void PhysicsPanel::draw(model::PhysicsWidget& p)
	{
		if (_widget != &p)
			_widget = &p, _body = _joint = 0, _name.clear(), _code.clear();
		ImGui::PushID("physics");
		world(p);
		bodies(p);
		joints(p);
		ports(p, false);
		ports(p, true);
		view(p);
		ImGui::PopID();
	}

	bool PhysicsPanel::name_row(const model::PhysicsWidget& p, const std::string& current, std::string& edited)
	{
		label_row("PHYS_NAME");
		edited = _typing ? _name : current;
		w::input("##name", edited);
		_typing = ImGui::IsItemActive();
		if (_typing)
			_name = edited;
		if (!ImGui::IsItemDeactivatedAfterEdit())
			return false;
		edited = _name;
		auto same = [&](const auto& item) { return item.name == edited; };
		return !edited.empty() && edited != current && std::none_of(p.bodies.begin(), p.bodies.end(), same) && std::none_of(p.joints.begin(), p.joints.end(), same);
	}

	bool PhysicsPanel::vector(const char* key, std::array<double, 3>& v, float speed, const char* format, int count, double low, double high)
	{
		label_row(key);
		ImGui::PushID(key);
		ImGui::SetNextItemWidth(-FLT_MIN);
		const bool bounded = low < high;
		const bool changed = ImGui::DragScalarN("##vector", ImGuiDataType_Double, v.data(), count, speed, bounded ? &low : nullptr, bounded ? &high : nullptr, format,
			bounded ? ImGuiSliderFlags_AlwaysClamp : 0);
		ImGui::PopID();
		if (changed)
			_host.touch();
		return changed;
	}

	void PhysicsPanel::world(model::PhysicsWidget& p)
	{
		label_row("PHYS_WORLD_NAME");
		std::string name = p.world;
		if (w::input("##world", name) && !name.empty())
			p.world = name, _host.touch();
		vector("PHYS_GRAVITY", p.gravity, 0.05f);
		label_row("PHYS_PLANE");
		if (ImGui::Checkbox("##plane", &p.plane)) _host.touch();
		label_row("PHYS_PRECISION");
		if (ImGui::SliderInt("##precision", &p.precision, 1, 8, "%d", ImGuiSliderFlags_AlwaysClamp)) _host.touch();
		if (_host.channel_rows(p.reset, false, "PHYS_RESET")) _host.touch();
	}

	void PhysicsPanel::bodies(model::PhysicsWidget& p)
	{
		ImGui::SeparatorText(TR("PHYS_BODIES"));
		if (list_rows("PHYS_BODY", p, p.bodies, _body, "body"))
			_host.touch();
		if (p.bodies.empty())
			return;
		ImGui::PushID("body");
		ImGui::PushID(_body);
		Body& b = p.bodies[_body];
		if (std::string name; name_row(p, b.name, name))
			p.rename_body(_body, name), _host.touch();
		const Body::Shape before = b.shape;
		if (choice("PHYS_SHAPE", b.shape, { TR("PHYS_BOX"), TR("PHYS_SPHERE"), TR("PHYS_CAPSULE"), TR("PHYS_CYLINDER") }))
		{
			// the width of a box is not a radius
			if ((before == Body::Shape::Box) != (b.shape == Body::Shape::Box))
				b.size[0] *= b.shape == Body::Shape::Box ? 2.0 : 0.5;
			_host.touch();
		}
		vector("PHYS_SIZE", b.size, 0.02f, "%.3g", b.shape == Body::Shape::Box ? 3 : b.shape == Body::Shape::Sphere ? 1 : 2, 0.01, 10000.0);
		vector("PHYS_AT", b.at, 0.05f);
		vector("PHYS_TURN", b.turn, 0.5f, "%.4g");
		if (choice("PHYS_MOTION", b.motion, { TR("PHYS_STATIC"), TR("PHYS_DYNAMIC"), TR("PHYS_KINEMATIC"), TR("PHYS_SENSOR") })) _host.touch();
		if (b.motion == Body::Motion::Dynamic)
		{
			label_row("PHYS_MASS");
			if (w::number("##mass", b.mass, 0.05f, 0.001, 1e6, "%g")) _host.touch();
			label_row("PHYS_FAST");
			if (ImGui::Checkbox("##fast", &b.fast)) _host.touch();
		}
		if (b.motion != Body::Motion::Sensor)
		{
			label_row("PHYS_FRICTION");
			if (w::number("##friction", b.friction, 0.01f, 0.0, 10.0, "%.2f")) _host.touch();
			label_row("PHYS_BOUNCE");
			if (w::number("##bounce", b.bounce, 0.01f, 0.0, 1.0, "%.2f")) _host.touch();
		}
		label_row("PROP_COLOR");
		if (color_edit("##color", b.color)) _host.touch();
		label_row("PHYS_COUNT");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::DragInt3("##count", b.count.data(), 0.05f, 1, max_body_copies, "%d", ImGuiSliderFlags_AlwaysClamp)) _host.touch();
		if (b.count != std::array<int, 3>{ 1, 1, 1 })
			vector("PHYS_GAP", b.gap, 0.02f);
		ImGui::PopID();
		ImGui::PopID();
	}

	void PhysicsPanel::joints(model::PhysicsWidget& p)
	{
		ImGui::SeparatorText(TR("PHYS_JOINTS"));
		if (list_rows("PHYS_JOINT", p, p.joints, _joint, "joint"))
		{
			Joint* added = p.joints.empty() ? nullptr : &p.joints[_joint];
			if (added && added->a.empty() && !p.bodies.empty())
				added->a = p.bodies[_body].name, added->at = p.bodies[_body].at;
			_host.touch();
		}
		if (p.joints.empty())
			return;
		ImGui::PushID("joint");
		ImGui::PushID(_joint);
		Joint& j = p.joints[_joint];
		if (std::string name; name_row(p, j.name, name))
			p.rename_joint(_joint, name), _host.touch();
		if (choice("PHYS_KIND", j.kind, { TR("PHYS_FIXED"), TR("PHYS_POINT"), TR("PHYS_HINGE"), TR("PHYS_SLIDER"), TR("PHYS_DISTANCE") }))
		{
			// degrees are not metres
			j.low = j.kind == Joint::Kind::Hinge ? -90.0 : j.kind == Joint::Kind::Slider ? -1.0 : 0.0, j.high = j.kind == Joint::Kind::Hinge ? 90.0 : 1.0;
			_host.touch();
		}
		const std::vector<std::string> names = names_of(p.bodies);
		label_row("PHYS_A");
		if (w::combo("##a", names, j.a)) _host.touch();
		label_row("PHYS_B");
		if (w::combo("##b", names, j.b, TR("PHYS_THE_WORLD"))) _host.touch();
		vector("PHYS_JOINT_AT", j.at, 0.05f);
		if (j.kind == Joint::Kind::Distance)
			vector("PHYS_TO", j.to, 0.05f);
		const bool moves = j.kind == Joint::Kind::Hinge || j.kind == Joint::Kind::Slider;
		if (moves)
			vector("PHYS_AXIS", j.axis, 0.02f);
		if (moves || j.kind == Joint::Kind::Distance)
		{
			label_row("PHYS_LIMITED");
			if (ImGui::Checkbox("##limited", &j.limited)) _host.touch();
			if (j.limited)
			{
				label_row("PHYS_LIMITS");
				double limits[2] = { j.low, j.high };
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::DragScalarN("##limits", ImGuiDataType_Double, limits, 2, j.kind == Joint::Kind::Hinge ? 0.5f : 0.02f, nullptr, nullptr, "%.4g"))
					j.low = limits[0], j.high = limits[1], _host.touch();
				label_row("PHYS_SPRING");
				if (w::number("##spring", j.spring, 0.05f, 0.0, 1000.0, "%.2f")) _host.touch();
				if (j.spring > 0.0)
				{
					label_row("PHYS_DAMPING");
					if (w::number("##damping", j.damping, 0.01f, 0.0, 100.0, "%.2f")) _host.touch();
				}
			}
		}
		if (moves)
		{
			if (choice("PHYS_MOTOR", j.motor, { TR("PHYS_MOTOR_OFF"), TR("PHYS_MOTOR_SPEED"), TR("PHYS_MOTOR_PLACE") })) _host.touch();
			if (j.motor != Joint::Motor::Off)
			{
				label_row("PHYS_TARGET");
				if (w::number("##target", j.target, 0.05f, -1e6, 1e6, "%g")) _host.touch();
				label_row("PHYS_LIMIT");
				if (w::number("##limit", j.limit, 0.5f, 0.0, 1e9, "%g")) _host.touch();
			}
		}
		ImGui::PopID();
		ImGui::PopID();
	}

	void PhysicsPanel::ports(model::PhysicsWidget& p, bool written)
	{
		static const char* const keys[] = { "PHYS_FORCE", "PHYS_TORQUE", "PHYS_VELOCITY", "PHYS_PLACE", "PHYS_MOTOR", "PHYS_POSITION", "PHYS_SPEED", "PHYS_ANGLE", "PHYS_SPIN", "PHYS_VALUE", "PHYS_CONTACT", "PHYS_TOUCH" };
		std::vector<Port>& list = written ? p.outputs : p.inputs;
		const int first = written ? model::PhysicsWidget::input_kinds : 0, count = written ? model::PhysicsWidget::output_kinds : model::PhysicsWidget::input_kinds;
		ImGui::SeparatorText(TR(written ? "PHYS_OUTPUTS" : "PHYS_INPUTS"));
		ImGui::PushID(written ? "outputs" : "inputs");
		std::vector<std::string> kinds;
		for (int i = 0; i < count; i++)
			kinds.push_back(TR(keys[first + i]));
		int removed = -1;
		for (int i = 0; i < (int)list.size(); i++)
		{
			Port& port = list[i];
			ImGui::PushID(i);
			if (i > 0)
				ImGui::Separator();
			int what = (int)port.what - first;
			if (choice("PHYS_WHAT", what, kinds))
			{
				const bool was = port.joint();
				port.what = (Port::What)(what + first);
				if (port.joint() != was)
					port.of = port.joint() ? (p.joints.empty() ? "" : p.joints[0].name) : p.bodies.empty() ? "" : p.bodies[0].name;
				_host.touch();
			}
			label_row(port.joint() ? "PHYS_JOINT" : "PHYS_BODY");
			if (w::combo("##of", port.joint() ? names_of(p.joints) : names_of(p.bodies), port.of)) _host.touch();
			if (port.contact())
			{
				label_row("PHYS_WITH");
				if (w::combo("##with", names_of(p.bodies), port.with, TR("PHYS_ANY"))) _host.touch();
			}
			else if (!port.joint() && choice("PHYS_ALONG", port.axis, { "x", "y", "z" }))
				_host.touch();
			if (_host.channel_rows(port.channel, written)) _host.touch();
			w::row("");
			if (ImGui::Button(TR("BTN_DELETE")))
				removed = i;
			ImGui::PopID();
		}
		if (removed >= 0)
			list.erase(list.begin() + removed), _host.touch();
		w::row("");
		ImGui::BeginDisabled(p.bodies.empty());
		if (ImGui::Button(TR("BTN_ADD")))
		{
			Port port;
			port.what = (Port::What)first;
			port.of = p.bodies[_body].name;
			if (written)
				port.channel = _host.new_channel_name("body");
			list.push_back(std::move(port));
			_host.touch();
		}
		ImGui::EndDisabled();
		ImGui::PopID();
	}

	void PhysicsPanel::view(model::PhysicsWidget& p)
	{
		ImGui::SeparatorText(TR("PHYS_VIEW"));
		if (choice("PROP_GEN_CAMERA", p.camera, { TR("GEN_CAM_ORBIT"), TR("GEN_CAM_ISO"), TR("GEN_CAM_FPS") }))
			p.view_state = {}, _host.touch();
		label_row("PROP_GEN_TURN");
		if (w::number("##turn", p.turn, 0.005f, -1.0, 1.0, "%.2f")) _host.touch();
		label_row("PROP_GEN_TILT");
		if (w::number("##tilt", p.tilt, 0.005f, 0.0, 1.0, "%.2f")) _host.touch();
		label_row("PROP_GEN_DISTANCE");
		if (w::number("##distance", p.distance, 0.1f, 0.5, 1000.0, "%.1f")) _host.touch();
		vector("PHYS_LOOK", p.target, 0.05f);
		label_row("PHYS_BACKGROUND");
		if (color_edit("##background", p.background)) _host.touch();
		label_row("PROP_GEN_SHADER");
		// compiled when the field is left, not at each key
		const std::string standard = gpu::default_solid_shader();
		if (_code.empty())
			_code = p.code.empty() ? standard : p.code;
		multiline_field("##shader", _code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 10.0f));
		if (ImGui::IsItemDeactivatedAfterEdit())
			p.code = _code == standard ? "" : _code, _host.touch();
		else if (!ImGui::IsItemActive())
			_code.clear();
		if (const std::string error = p.code.empty() ? "" : gpu::shader_error(p.code); !error.empty())
			ImGui::TextWrapped("%s", error.c_str());
	}
}
