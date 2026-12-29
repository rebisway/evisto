// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/runtime/slide_bodies.h"
#include "model/presentation.h"
#include "physics/world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace ui
{
	namespace
	{
		constexpr float units = 100.0f;				// slide units per metre; y goes up in the world
		constexpr float depth = 1.0f;				// of the bodies, which stay in the plane of the slide
		constexpr float wall = 2.0f;				// thickness of the edge
		constexpr int sides = 72;					// of a round edge

		Transform at(float x, float y, float degrees)
		{
			const float half = -degrees * std::numbers::pi_v<float> / 360.0f;		// clockwise on the slide
			return { { x / units, -y / units, 0.0f }, 1.0f, { 0.0f, 0.0f, std::sin(half), std::cos(half) } };
		}

		bool is_ellipse(const model::Widget& w)
		{
			return w.type() == model::WidgetType::Shape && static_cast<const model::ShapeWidget&>(w).kind == model::ShapeWidget::Kind::Ellipse;
		}

		physics::Shape shape_of(const model::Widget& w)
		{
			physics::Shape shape;
			shape.size = { w.frame.w / units, w.frame.h / units, depth };
			if (!is_ellipse(w))
				return shape;
			if (std::abs(w.frame.w - w.frame.h) < 0.01f * w.frame.w)
			{
				shape.kind = physics::Shape::Kind::Sphere;
				shape.size = { w.frame.w * 0.5f / units, 0.0f, 0.0f };
				return shape;
			}
			shape.kind = physics::Shape::Kind::Hull;
			for (int i = 0; i < 32; i++)
				for (const float z : { -0.5f * depth, 0.5f * depth })
				{
					const float a = i * std::numbers::pi_v<float> / 16.0f;
					shape.points.insert(shape.points.end(), { std::cos(a) * shape.size[0] * 0.5f, std::sin(a) * shape.size[1] * 0.5f, z });
				}
			return shape;
		}

		// What the scene is made from: it starts again when that changes
		using Source = std::vector<std::array<float, 8>>;

		Source source_of(const model::Slide& slide, float width, float height, bool disc)
		{
			Source source{ { width, height, (float)disc, slide.gravity, (float)slide.closed } };
			for (const auto& w : slide.widgets)
				if (w->body == model::Body::None)
					source.emplace_back();			// a connector changes its frame to follow the bodies
				else
					source.push_back({ w->frame.x, w->frame.y, w->frame.w, w->frame.h, w->angle, (float)w->body + 10.0f * is_ellipse(*w), w->friction, w->bounce });
			return source;
		}
	}

	struct SlideBodies::Scene
	{
		Source source;
		physics::World world;
		std::map<size_t, std::string> groups;		// those in the world now, by widget

		Scene(const model::Slide& slide, Source made_from, float width, float height, bool disc)
			: source(std::move(made_from)), world({ .gravity = { 0.0f, -slide.gravity, 0.0f }, .bodies = (int)slide.widgets.size() + sides + 8, .plane = true })
		{
			if (!slide.closed)
				return;
			std::vector<Transform> places;
			const float thick = wall * units;
			if (disc)
			{
				const float r = std::min(width, height) * 0.5f, away = r + thick * 0.5f;
				for (int i = 0; i < sides; i++)
				{
					const float degrees = i * 360.0f / sides, a = degrees * std::numbers::pi_v<float> / 180.0f;
					places.push_back(at(width * 0.5f + std::cos(a) * away, height * 0.5f + std::sin(a) * away, degrees + 90.0f));
				}
				// as wide outside as inside, or gaps would open between them
				const float side = 2.0f * (r + thick) * std::tan(std::numbers::pi_v<float> / sides);
				world.spawn("edge", { .size = { side / units, wall, depth } }, places, physics::Motion::Static);
				return;
			}
			places = { at(width * 0.5f, -thick * 0.5f, 0.0f), at(width * 0.5f, height + thick * 0.5f, 0.0f) };
			world.spawn("edge", { .size = { width / units + 2.0f * wall, wall, depth } }, places, physics::Motion::Static);
			places = { at(-thick * 0.5f, height * 0.5f, 0.0f), at(width + thick * 0.5f, height * 0.5f, 0.0f) };
			world.spawn("sides", { .size = { wall, height / units, depth } }, places, physics::Motion::Static);
		}

		// A widget which appears comes into the world, one which is hidden leaves it
		void follow(const model::Slide& slide)
		{
			for (size_t i = 0; i < slide.widgets.size(); i++)
			{
				const model::Widget& w = *slide.widgets[i];
				const bool wanted = w.body != model::Body::None && w.can_be_body() && !w.hidden && !w.unbuilt, there = groups.contains(i);
				if (wanted == there)
					continue;
				const std::string name = "widget " + std::to_string(i);
				if (!wanted)
				{
					world.remove(name);
					groups.erase(i);
					continue;
				}
				const Transform place = at(w.frame.x + w.frame.w * 0.5f, w.frame.y + w.frame.h * 0.5f, w.angle);
				const physics::Material material{ .mass = std::max(w.frame.w * w.frame.h / (units * units), 0.01f), .friction = w.friction, .bounce = w.bounce };
				if (world.spawn(name, shape_of(w), { &place, 1 }, w.body == model::Body::Free ? physics::Motion::Dynamic : physics::Motion::Static, material).empty())
					groups.emplace(i, name);
			}
		}

		void place(const model::Slide& slide) const
		{
			for (size_t i = 0; i < slide.widgets.size(); i++)
			{
				model::Widget& w = *slide.widgets[i];
				const auto it = groups.find(i);
				if (it == groups.end() || w.body != model::Body::Free)
				{
					w.moved.reset();
					continue;
				}
				const physics::BodyState state = *world.body({ it->second });
				model::Rect frame = w.frame;
				frame.x = state.at[0] * units - frame.w * 0.5f, frame.y = -state.at[1] * units - frame.h * 0.5f;
				const float degrees = -2.0f * std::atan2(state.turn[2], state.turn[3]) * 180.0f / std::numbers::pi_v<float>;
				w.moved = { frame, std::remainder(degrees, 360.0f), !state.active };
			}
		}
	};

	SlideBodies::SlideBodies() = default;
	SlideBodies::~SlideBodies() = default;

	void SlideBodies::release(model::Presentation& presentation, int slide)
	{
		if (slide < (int)presentation.slides.size())
			for (const auto& w : presentation.slides[slide].widgets)
				w->moved.reset();
	}

	void SlideBodies::clear(model::Presentation& presentation)
	{
		for (const auto& [slide, scene] : _scenes)
			release(presentation, slide);
		_scenes.clear();
	}

	void SlideBodies::run(model::Presentation& presentation, int slide, float width, float height, bool disc, bool settled, int steps, double dt)
	{
		if (settled)
			std::erase_if(_scenes, [&](const auto& scene) {
				if (scene.first == slide)
					return false;
				release(presentation, scene.first);
				return true;
			});
		if (slide < 0 || steps <= 0)
			return;
		const model::Slide& shown = presentation.slides[slide];
		auto it = _scenes.find(slide);
		if (std::none_of(shown.widgets.begin(), shown.widgets.end(), [](const auto& w) { return w->body != model::Body::None; }) || (it == _scenes.end() && !settled))
			return;
		Source source = source_of(shown, width, height, disc);
		if (it == _scenes.end() || it->second->source != source)
			it = _scenes.insert_or_assign(slide, std::make_unique<Scene>(shown, std::move(source), width, height, disc)).first;
		it->second->follow(shown);
		for (int i = 0; i < steps; i++)
			it->second->world.step(dt);
		it->second->place(shown);
	}
}
