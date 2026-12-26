// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Computed pictures and landscapes

#pragma once
#include <array>
#include "model/widget.h"
#include "generation/engines.h"

namespace model
{
	// What the mouse and the keys did to the camera of a solid during the talk; not saved
	struct CameraState
	{
		float turn = 0.0f, tilt = 0.0f;				// added to the settings, in their units
		float zoom = 1.0f;							// multiplies the distance
		std::array<float, 3> move{};				// of the point looked at, of the camera in first person
		std::array<float, 3> eye{};					// where the first person camera was last placed
	};

	// A picture computed by a rule. Its two parameters, between 0 and 1, follow a channel when one is named.
	class GenerativeWidget : public Widget
	{
	public:
		enum class Kind { Fractal, Noise, Tiling, Particles, Reaction, Plant, Terrain, Shader, Solid };
		// not saved: the grid of a reaction-diffusion between two frames
		struct State
		{
			generation::Reaction reaction;
			int frame = -1;
		};
		WidgetType type() const override { return WidgetType::Generative; }
		std::unique_ptr<Widget> clone() const override
		{
			auto copy = std::make_unique<GenerativeWidget>(*this);
			copy->state.reset();					// a copy runs on its own
			return copy;
		}

		Kind kind = Kind::Fractal;
		std::string channel_a, channel_b;
		// Channels which take over a setting while they hold a value. A colour is a text "#RRGGBB" or a hue from 0 to 1.
		std::string channel_detail, channel_speed, channel_seed, channel_color, channel_accent, channel_background;
		// Written with a measure of the picture between 0 and 1: mean brightness, share of turned tiles, share of the
		// paths inside the frame, or width of the crown of the plant
		std::string channel_out;
		// Written with the data of the picture, an array from 0 to 1: heights of the ground ahead of the camera, or
		// the middle row of a fractal, a noise or a reaction
		std::string channel_data;
		// Terrain: its shape, then the camera and the air
		int shape = 0;								// mountains, valley, canyon
		int solid = 0;								// Solid: cube, sphere, torus, relief
		// Shader: GLSL defining vec4 shade(vec2 uv); empty = the one of Evisto
		std::string code;
		std::string image;							// image of the assets read by the shader as image0; empty = none
		// Passes of shaders: `output` names this picture, `input` is the pass read as image1 (its own name: its previous picture)
		std::string output, input;
		double altitude = 0.5, heading = 0.0, fog = 0.5;	// height 0 to 1; degrees; 0 to 1
		std::string channel_altitude, channel_heading, channel_fog;
		double distance = 4.0;						// Solid: of the camera, 1 to 30
		std::string channel_distance;
		std::string path;							// Solid: camera path, a place "x y z [tx ty tz]" per line; replaces the camera
		double path_at = 0.0, smooth = 0.0;			// along the path, 0 to 1; seconds the camera takes to follow
		std::string channel_path_at;
		// Fractal, noise and reaction: a second engine (none, noise, fractal, relief), its operation and its strength
		int combine = 0, operation = 0;
		double amount = 0.5;
		std::string channel_amount;
		double a = 0.5, b = 0.5;					// the parameters when no channel gives them
		double range = 1.0;							// the value of a channel that stands for 1
		int detail = 5;								// 1 to 10
		int seed = 1;
		double speed = 1.0;							// 0 = still
		uint32_t color = 0x6FC3F7FFu;
		uint32_t accent = 0x8BD17CFFu;				// tips of the plant
		uint32_t background = 0x10141CFFu;
		mutable std::shared_ptr<State> state;
		mutable std::vector<double> data, sent;		// not saved: of the last picture drawn; last written to the channel
		mutable double measure = -1.0;				// not saved: of the last picture drawn; < 0 = none yet
		int camera = 0;								// Solid: orbit, isometric, first person
		mutable CameraState view_state;
		mutable double phase = 0.0, clock = -1.0;	// not saved: time of the animation, which follows the speed

	protected:
		void read(const json::Value& value) override;
		void write(json::Value& value) const override;
	};
}
