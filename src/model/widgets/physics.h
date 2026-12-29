// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// A scene of rigid bodies, computed by the core and driven by channels

#pragma once
#include "common/camera_state.h"
#include "model/widget.h"
#include <array>
#include <vector>

namespace model
{
	class PhysicsWidget : public Widget
	{
	public:
		using Vec = std::array<double, 3>;			// x, y, z: y goes up
		WidgetType type() const override { return WidgetType::Physics; }
		std::unique_ptr<Widget> clone() const override { return std::make_unique<PhysicsWidget>(*this); }

		// Metres, kilograms, seconds and degrees
		struct Body
		{
			enum class Shape { Box, Sphere, Capsule, Cylinder };
			enum class Motion { Static, Dynamic, Kinematic, Sensor };
			std::string name;
			Shape shape = Shape::Box;
			Motion motion = Motion::Dynamic;
			Vec size{ 1.0, 1.0, 1.0 };				// box: width, height, depth; the others: radius, height
			Vec at{}, turn{};
			double mass = 1.0, friction = 0.5, bounce = 0.0;
			bool fast = false;						// does not go through thin bodies
			uint32_t color = 0x6FC3F7FFu;
			std::array<int, 3> count{ 1, 1, 1 };	// copies along each axis
			Vec gap{ 1.5, 1.5, 1.5 };				// from a copy to the next
		};
		struct Joint
		{
			enum class Kind { Fixed, Point, Hinge, Slider, Distance };
			enum class Motor { Off, Speed, Place };
			std::string name;
			Kind kind = Kind::Hinge;
			std::string a, b;						// names of bodies; empty `b`: the world
			Vec at{}, to{}, axis{ 0.0, 0.0, 1.0 };	// `to`: distance only, the point of `b`
			bool limited = false;
			double low = -90.0, high = 90.0;		// degrees of a hinge, metres of the others
			double spring = 0.0, damping = 0.0;		// of the limits
			Motor motor = Motor::Off;				// hinge and slider
			double target = 0.0, limit = 0.0;		// degrees or metres, per second for a speed; greatest torque or force, 0: none
		};
		// A channel which drives a body or a motor, or which receives what the simulation gives
		struct Port
		{
			enum class What { Force, Torque, Velocity, Place, Motor, Position, Speed, Angle, Spin, Joint, Contact, Touch };
			What what = What::Force;
			std::string of;							// name of a body, or of a joint for Motor and Joint
			std::string with;						// contact and touch: the other body; empty: any
			int axis = 0;							// x, y, z
			std::string channel;
			bool joint() const { return what == What::Motor || what == What::Joint; }
			bool contact() const { return what == What::Contact || what == What::Touch; }
		};
		static constexpr int input_kinds = 5, output_kinds = 7;		// in the order of What

		std::string world = "world1";				// shared by this name with the scripts
		Vec gravity{ 0.0, -9.81, 0.0 };
		bool plane = false;							// the bodies stay in the plane x, y
		int precision = 1;							// 1 to 8
		std::string reset;							// channel: the bodies go back to their first places when it rises
		std::vector<Body> bodies;
		std::vector<Joint> joints;
		std::vector<Port> inputs, outputs;

		int camera = 0;								// orbit, isometric, first person
		double turn = 0.0, tilt = 0.65;				// 1 = a full turn; 0.5 is level, 1 sees from above
		double distance = 15.0;
		Vec target{ 0.0, 2.0, 0.0 };
		uint32_t background = 0x1B2430FFu;
		std::string code;							// GLSL defining vec4 shade(vec2 uv); empty = the shader of Evisto
		mutable CameraState view_state;

		// Cubes and a ball above the ground
		void sample();
		// Changes the name of a body or of a joint, and what names it
		void rename_body(size_t i, const std::string& name);
		void rename_joint(size_t i, const std::string& name);
		// A name made of `stem` and a number, which no body and no joint has
		std::string free_name(const std::string& stem) const;

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
