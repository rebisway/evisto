// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the physics widgets

#pragma once
#include "editor/panels/panel_host.h"
#include <array>
#include <cstddef>

namespace model
{
	class PhysicsWidget;
}

namespace ui
{
	class PhysicsPanel
	{
	public:
		explicit PhysicsPanel(PanelHost& host) : _host(host) {}
		void draw(model::PhysicsWidget& p);

	private:
		void world(model::PhysicsWidget& p);
		void bodies(model::PhysicsWidget& p);
		void joints(model::PhysicsWidget& p);
		void ports(model::PhysicsWidget& p, bool written);
		void view(model::PhysicsWidget& p);
		// The chosen item of a list and its name, applied when the field is left if no other has it
		bool name_row(const model::PhysicsWidget& p, const std::string& current, std::string& edited);
		bool vector(const char* key, std::array<double, 3>& v, float speed, const char* format = "%.3g", int count = 3, double low = 0.0, double high = 0.0);

		PanelHost& _host;
		const model::PhysicsWidget* _widget = nullptr;		// which the members below are about
		int _body = 0, _joint = 0;							// chosen
		std::string _name;									// being typed, while `_typing`
		bool _typing = false;
		std::string _code;
	};
}
