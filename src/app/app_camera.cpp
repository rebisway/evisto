// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Camera widgets: the live picture of a camera in a slide. The camera is closed as soon as its slide is left.

#include "app/app.h"
#include "app/preferences_editor.h"
#include "app/export_manager.h"
#include "app/fields.h"
#include "common/i18n.h"
#include "imgui_app_render.h"
#include "imgui_widgets.h"
#include <algorithm>
#include <cmath>

namespace render = imgui_app::render;
namespace w = imgui_widgets;

namespace ui
{
	static constexpr double close_after = 1.0;			// seconds: coming back at once does not start it again

	view::CameraView App::camera_view(const model::CameraWidget& c)
	{
		view::CameraView v;
		if (!c.active || _export_manager->movie || _export_manager->job)
			return v;									// a file never holds the picture of the camera
		const bool on = _editing ? _camera_preview : _camera_on;
		const auto it = _cameras.find(camera_name(c));
		if (it != _cameras.end() && it->second.texture && on)
			v.texture = (uint64_t)it->second.texture, v.width = it->second.width, v.height = it->second.height;
		else if (it != _cameras.end() && !it->second.error.empty())
			v.message = TR(it->second.error.c_str());
		else if (it != _cameras.end() && on)
			v.message = TR("CAMERA_STARTING");
		return v;
	}

	void App::camera_frame()
	{
		const double now = ImGui::GetTime();
		const bool on = (_editing ? _camera_preview : _camera_on) && !_export_manager->movie && !_export_manager->job;
		std::set<std::string> disabled;
		if (on && !_overview_shown && _slide >= 0 && _slide < (int)_presentation.slides.size())
			for (const auto& widget : _presentation.slides[_slide].widgets)
				if (widget->type() == model::WidgetType::Camera)
				{
					const std::string name = camera_name(static_cast<const model::CameraWidget&>(*widget));
					if (!widget->active)
						disabled.insert(name);
					else if (!widget->hidden)
						_cameras[name].used = now;
				}
		for (auto it = _cameras.begin(); it != _cameras.end();)
		{
			CameraEntry& e = it->second;
			if (!on || now - e.used > close_after || (disabled.count(it->first) && e.used != now))
			{
				if (e.texture)
					render::destroy_texture(e.texture);
				it = _cameras.erase(it);
				continue;
			}
			if (!e.camera)
				e.camera = std::make_unique<media::Camera>(it->first);
			int width = 0, height = 0;
			if (e.camera->take(_camera_pixels, width, height))
			{
				if (e.texture && (width != e.width || height != e.height))
					render::destroy_texture(e.texture), e.texture = 0;
				if (!e.texture)
					e.texture = render::create_texture(width, height, render::Format::BGRA, false, true);
				e.width = width, e.height = height;
				if (e.texture)
					render::update_texture(e.texture, width, height, render::Format::BGRA, _camera_pixels.data());
			}
			e.error = e.camera->error();
			if (!e.error.empty() && e.texture)
				render::destroy_texture(e.texture), e.texture = 0;	// unplugged: not a still picture
			++it;
		}
	}

	// Another presentation: its cameras wait for a click, unless the preferences say otherwise
	void App::camera_clear()
	{
		for (auto& [name, e] : _cameras)
			if (e.texture)
				render::destroy_texture(e.texture);
		_cameras.clear();
		_camera_on = _prefs.camera_auto;
		_camera_preview = false;
	}

	bool App::camera_click(int slide, int widget)
	{
		if (_editing || _camera_on || _presentation.slides[slide].widgets[widget]->type() != model::WidgetType::Camera
			|| !_presentation.slides[slide].widgets[widget]->active)
			return false;
		_camera_on = true;
		return slide == _slide;							// from another slide, the click also goes there
	}

	// At the bottom of each camera of the current slide: on or off, and the mirror once it is on. While the picture is shown during the talk, only under a mouse that moves
	void App::camera_buttons()
	{
		if (_export_manager->movie || _export_manager->job || _overview_shown || _slide < 0 || _slide >= (int)_presentation.slides.size())
			return;
		const ImGuiIO& io = ImGui::GetIO();
		const ImGuiStyle& style = ImGui::GetStyle();
		const double now = ImGui::GetTime();
		if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)
			_camera_mouse = now;
		bool& on = _editing ? _camera_preview : _camera_on;
		const std::vector<std::unique_ptr<model::Widget>>& widgets = _presentation.slides[_slide].widgets;
		const int under = _layout.widget_at(_presentation, _slide, _camera.to_world(io.MousePos));
		const view::Camera cam = slide_camera(_slide);
		const ImVec2 view = _camera.viewport_pos(), room = _camera.viewport_size();
		for (int i = 0; i < (int)widgets.size(); i++)
		{
			model::Widget& widget = *widgets[i];
			if (widget.type() != model::WidgetType::Camera || widget.hidden || !widget.active)
				continue;
			if (on && !_editing && (under != i || now - _camera_mouse > 2.0))
				continue;
			const float scale = cam.scale(), width = widget.frame.w * scale, height = widget.frame.h * scale;
			const char* label = on ? TR("BTN_CAMERA_STOP") : TR("BTN_CAMERA_START");
			const ImVec2 text = ImGui::CalcTextSize(label), size(text.x + style.FramePadding.x * 4.0f, text.y + style.FramePadding.y * 2.0f);
			model::CameraWidget& camera = static_cast<model::CameraWidget&>(widget);
			const bool disc = camera.circle;
			const float turn = on ? ImGui::CalcTextSize(TR("PROP_MIRROR")).x + style.FramePadding.x * 4.0f : 0.0f;
			const bool both = on && (disc ? std::min(width, height) * 0.7f : width) >= size.x + style.ItemSpacing.x + turn;
			const ImVec2 bar(both ? size.x + style.ItemSpacing.x + turn : size.x, size.y);
			if ((disc ? std::min(width, height) * 0.7f : width) < size.x || height < size.y * 3.0f)
				continue;								// too small: a click on the widget starts it
			// the place turns with the widget, the button stays level
			const float down = (disc ? std::min(width, height) * 0.35f : height * 0.5f - size.y) * _renderer.highlight_zoom(_presentation, _slide, (int)i), angle = widget.angle * 3.14159265f / 180.0f + cam.angle();
			const ImVec2 c = cam.to_screen(_layout.widget_center(_slide, widget.frame));
			const ImVec2 p(c.x - std::sin(angle) * down - bar.x * 0.5f, c.y + std::cos(angle) * down - size.y * 0.5f);
			if (p.x < view.x || p.y < view.y || p.x + bar.x > view.x + room.x || p.y + size.y > view.y + room.y)
				continue;
			ImGui::SetNextWindowPos(p);
			ImGui::SetNextWindowSize(bar);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
			ImGui::Begin(("##camera_button" + std::to_string(i)).c_str(), nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove
				| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav);
			if (ImGui::Button(label, size))
				on = !on;
			if (both)
			{
				ImGui::SameLine();
				if (ImGui::Button(TR("PROP_MIRROR"), ImVec2(turn, size.y)))
				{
					camera.mirror = !camera.mirror;
					if (_editing)
						touch();						// during the talk, the presentation does not ask to be saved for it
				}
			}
			if (ImGui::IsWindowHovered())
				_camera_mouse = now;
			ImGui::End();
			ImGui::PopStyleVar(2);
		}
	}

	void App::camera_properties(model::CameraWidget& c)
	{
		label_row("WIDGET_CAMERA");
		if (camera_combo("##device", c.device, _camera_names, TR("CAMERA_DEFAULT")))
			touch();
		w::row("");
		if (ImGui::Button(_camera_preview ? TR("BTN_CAMERA_STOP") : TR("BTN_CAMERA_START")))
			_camera_preview = !_camera_preview;
		const auto it = _cameras.find(camera_name(c));
		if (it != _cameras.end() && !it->second.error.empty())
			ImGui::TextWrapped("%s", TR(it->second.error.c_str()));
		label_row("PROP_MIRROR");
		if (ImGui::Checkbox("##mirror", &c.mirror))
			touch();
		label_row("PROP_CIRCLE");
		if (ImGui::Checkbox("##circle", &c.circle))
			touch();
		auto value = [&](const char* label, const char* id, float& v, float speed, double lo, double hi, const char* format) {
			label_row(label);
			double d = v;
			if (w::number(id, d, speed, lo, hi, format))
				v = (float)d, touch();
		};
		if (!c.circle)
			value("PROP_RADIUS", "##radius", c.radius, 1.0f, 0.0, 2000.0, "%.0f");
		value("PROP_CAMERA_ZOOM", "##zoom", c.zoom, 0.01f, 1.0, 8.0, "%.2f");
		value("PROP_BORDER", "##border", c.border, 0.2f, 0.0, 200.0, "%.0f");
	}
}
