// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pictures drawn off screen under a name

#include "app/offscreen.h"
#include "model/presentation.h"
#include "model/widgets/generative.h"
#include "view/layout.h"
#include "view/renderer.h"
#include "imgui_app_render.h"
#include <algorithm>

namespace ui
{
	Offscreen::Offscreen(Draw draw) : _draw(std::move(draw)) {}
	Offscreen::~Offscreen() = default;

	imgui_app::render::Target* Offscreen::picture(const std::string& name, int width, int height, const Fill& fill)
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
			_draw(*p.target, width, height, fill);
			p.drawing = false;
		}
		return p.target.get();
	}

	std::vector<std::string> Offscreen::generated_names(const model::Presentation& p)
	{
		std::vector<std::string> names;
		for (const auto& slide : p.slides)
			for (const auto& widget : slide.widgets)
				if (widget->type() == model::WidgetType::Generative)
				{
					const std::string& name = static_cast<const model::GenerativeWidget&>(*widget).output;
					if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end())
						names.push_back(name);
				}
		return names;
	}

	bool Offscreen::generated(const std::string& file, const model::Presentation& p, const view::Layout& layout, int current,
		view::Renderer& renderer, view::Textures& textures, view::Texture& out)
	{
		if (file.rfind("gen:", 0) != 0)
			return false;
		out = view::Texture();
		const std::string name = file.substr(4), key = "gen/" + name;
		// a picture which reads itself shows nothing: drawing it would never end
		if (name.empty() || _pictures[key].drawing)
			return true;
		// the current slide wins when the name is used more than once
		const model::GenerativeWidget* source = nullptr;
		int slide = -1;
		for (int i = 0; i < (int)p.slides.size(); i++)
			for (const auto& widget : p.slides[i].widgets)
				if (widget->type() == model::WidgetType::Generative && static_cast<const model::GenerativeWidget&>(*widget).output == name
					&& (!source || i == current))
					source = static_cast<const model::GenerativeWidget*>(widget.get()), slide = i;
		if (!source)
			return true;
		// the ratio of its frame, 1024 pixels at most
		const ImVec2 lo = layout.widget_min(slide, source->frame), hi = layout.widget_max(slide, source->frame);
		const float w = std::max(hi.x - lo.x, 1.0f), h = std::max(hi.y - lo.y, 1.0f);
		const float longest = std::max(w, h), scale = std::clamp(longest, 256.0f, 1024.0f) / longest;
		const int width = std::max(16, (int)(w * scale)), height = std::max(16, (int)(h * scale));
		imgui_app::render::Target* target = picture(key, width, height, [&](ImDrawList* dl) {
			renderer.draw_generated(dl, ImVec2(0.0f, 0.0f), ImVec2((float)width, (float)height), *source, p, textures);
			// OpenGL keeps the rows from the bottom: mirrored here, the picture is read as any image
			const ImVec2 top = _pictures[key].target->uv0(), bottom = _pictures[key].target->uv1();
			if (top.y <= bottom.y)
				return;
			for (ImDrawVert& v : dl->VtxBuffer)
				v.pos.y = height - v.pos.y;
			for (ImDrawCmd& c : dl->CmdBuffer)
			{
				const float y = c.ClipRect.y;
				c.ClipRect.y = height - c.ClipRect.w, c.ClipRect.w = height - y;
			}
		});
		if (target)
			out.id = (uint64_t)target->texture(), out.width = width, out.height = height;
		return true;
	}
}
