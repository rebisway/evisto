// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pictures drawn off screen under a name, and the view of another slide in a camera widget, made of one. During the talk, a click on a switch seen there changes its channel.

#include "app/app.h"
#include "model/widgets/clock.h"
#include "model/widgets/control.h"
#include <algorithm>

namespace ui
{
	namespace
	{
		constexpr int view_size = 768;				// pixels, both ways: page_camera() frames the slide in it
	}

	int App::slide_titled(const std::string& title) const
	{
		for (int i = 0; i < (int)_presentation.slides.size(); i++)
			if (_presentation.slides[i].title == title)
				return i;
		return -1;
	}

	imgui_app::render::Target* App::picture(const std::string& name, int width, int height, const std::function<void(ImDrawList*)>& fill)
	{
		Picture& p = _pictures[name];
		if (!p.target || p.width != width || p.height != height)
			p.target = imgui_app::render::create_target(width, height), p.width = width, p.height = height, p.frame = -1;
		if (!p.target || !p.target->valid())
			return nullptr;
		if (p.frame != ImGui::GetFrameCount() && !p.drawing)
		{
			p.frame = ImGui::GetFrameCount();
			p.drawing = true;
			draw_offscreen(*p.target, width, height, fill);
			p.drawing = false;
		}
		return p.target.get();
	}

	view::CameraView App::slide_view(const std::string& title)
	{
		view::CameraView v;
		const int slide = slide_titled(title);
		// a view inside a view shows nothing: drawing it would never end
		if (slide < 0 || _drawing_view)
			return v;
		const imgui_app::render::Target* target = picture("slide/" + title, view_size, view_size, [&](ImDrawList* dl) {
			_drawing_view = true;
			dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2((float)view_size, (float)view_size), IM_COL32(_prefs.background >> 24 & 255, _prefs.background >> 16 & 255, _prefs.background >> 8 & 255, _prefs.background & 255));
			_renderer.draw_slide(dl, page_camera(slide, -1, view_size, view_size), _layout, _presentation, slide, _textures, _prefs.background);
			_drawing_view = false;
		});
		if (target)
		{
			v.texture = (uint64_t)target->texture(), v.width = view_size, v.height = view_size;
			v.flipped = target->uv0().y > target->uv1().y;
		}
		return v;
	}

	bool App::view_click(const ImVec2& screen)
	{
		if (_editing || _slide < 0 || _slide >= (int)_presentation.slides.size())
			return false;
		for (const auto& widget : _presentation.slides[_slide].widgets)
		{
			if (widget->type() != model::WidgetType::Camera || widget->hidden || !widget->active)
				continue;
			const auto& c = static_cast<const model::CameraWidget&>(*widget);
			const int source = c.slide.empty() ? -1 : slide_titled(c.slide);
			if (source < 0)
				continue;
			const ImVec2 a = _camera.to_screen(_layout.widget_min(_slide, c.frame)), b = _camera.to_screen(_layout.widget_max(_slide, c.frame));
			if (screen.x < a.x || screen.x > b.x || screen.y < a.y || screen.y > b.y)
				continue;
			// the part of the picture shown, as draw_camera() crops it
			const float ratio = (b.x - a.x) / std::max(b.y - a.y, 1e-3f);
			float u = 0.5f / c.zoom, t = 0.5f / c.zoom;
			if (ratio > 1.0f)
				t /= ratio;
			else
				u *= ratio;
			const ImVec2 pixel((0.5f + ((screen.x - a.x) / (b.x - a.x) - 0.5f) * 2.0f * u) * view_size,
				(0.5f + ((screen.y - a.y) / (b.y - a.y) - 0.5f) * 2.0f * t) * view_size);
			const ImVec2 world = page_camera(source, -1, view_size, view_size).to_world(pixel);
			for (const auto& seen : _presentation.slides[source].widgets)
			{
				if (seen->type() != model::WidgetType::Control || seen->hidden || !seen->active)
					continue;
				const auto& control = static_cast<const model::ControlWidget&>(*seen);
				using Kind = model::ControlWidget::Kind;
				const ImVec2 lo = _layout.widget_min(source, control.frame), hi = _layout.widget_max(source, control.frame);
				if ((control.kind == Kind::Switch || control.kind == Kind::Lever || control.kind == Kind::Stop) && !control.channel.empty()
					&& world.x >= lo.x && world.x <= hi.x && world.y >= lo.y && world.y <= hi.y)
					form_set(control.channel, json::Value::of(_renderer.control_value(control) != 0.0 ? 0.0 : 1.0), true);
			}
			return true;							// a click on the view does not frame it
		}
		return false;
	}
}
