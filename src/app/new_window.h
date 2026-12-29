// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// The window of a new presentation: a model (blank or delivered), then its layout, the shape of its slides and its
// colours, each choice shown as a picture, and the result drawn whole before it is made

#pragma once
#include "common/json.h"
#include "view/layout.h"
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace model { class Presentation; }
namespace view
{
	class Renderer;
	class Textures;
}

namespace ui
{
	class NewWindow
	{
	public:
		NewWindow();
		~NewWindow();
		// The choices it opens with: model, layout, shape, theme; -1: blank, or as the model has it
		void open(const std::array<int, 4>& choice = { -1, -1, -1, -1 });
		// True when the user asks for the presentation, which make() then gives
		bool draw(view::Renderer& renderer, view::Textures& textures, uint32_t background);
		void make(model::Presentation& p) const;
		bool blank() const { return _choice[0] < 0; }

	private:
		void build(model::Presentation& p, int model, int layout, int shape, int theme) const;

		bool _requested = false;
		std::vector<json::Value> _models;			// the delivered models, read when the window opens
		std::vector<std::string> _names;
		std::array<int, 4> _choice{ -1, -1, -1, -1 }, _start{ -1, -1, -1, -1 };
		std::map<int, std::pair<std::unique_ptr<model::Presentation>, view::Layout>> _model_previews, _layout_previews;
		std::unique_ptr<model::Presentation> _preview;
		view::Layout _preview_layout;
		std::string _preview_key;
	};
}
