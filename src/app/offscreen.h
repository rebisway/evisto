// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Pictures drawn off screen under a name, among them those of the generative widgets read as images

#pragma once
#include "imgui.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace imgui_app::render { class Target; }
namespace model { class Presentation; }
namespace view { struct Layout; class Renderer; class Textures; struct Texture; }

namespace ui
{
	class Offscreen
	{
	public:
		using Fill = std::function<void(ImDrawList*)>;
		using Draw = std::function<void(imgui_app::render::Target&, int width, int height, const Fill&)>;

		explicit Offscreen(Draw draw);
		~Offscreen();

		// Each name keeps its own picture, drawn once per frame however many read it; null when it cannot be made
		imgui_app::render::Target* picture(const std::string& name, int width, int height, const Fill& fill);
		// "gen:<name>": the picture of the generative widget of this name, the one of `slide` first; false for another file
		bool generated(const std::string& file, const model::Presentation& p, const view::Layout& layout, int slide,
			view::Renderer& renderer, view::Textures& textures, view::Texture& out);
		// Names of the generative widgets which have one
		static std::vector<std::string> generated_names(const model::Presentation& p);

	private:
		struct Picture { std::unique_ptr<imgui_app::render::Target> target; int width = 0, height = 0, frame = -1; bool drawing = false; };
		Draw _draw;
		std::map<std::string, Picture> _pictures;
	};
}
