// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "model/fields.h"
#include <memory>
#include <string>

namespace model
{
	class Presentation;
	class BlockWidget;
	class GearWidget;
	class Widget;
}

namespace ui
{
	// Exchange variables and the simulation state owned by the current presentation.
	class ChannelManager
	{
	public:
		ChannelManager();
		~ChannelManager();
		void reset();
		void refresh(const model::Presentation& presentation, const std::string& fallback_data);
		bool refresh_due(double now);
		void invalidate() { _fields_time = -1.0; }
		const model::Fields& fields() const { return _fields; }
		bool number(const std::string& name, double& out) const;
		bool active(const model::Widget& widget) const;
		void set_live(const std::string& name, double value);
		bool write(const json::Value& values, bool saved);
		void sync();
		// Opacity of a channel pulse, based on changes of its effective value.
		float wire_activity(const std::string& name, double now, double duration);
		void clear_wire_activity();
		const std::string& shared_start() const { return _shared_start; }
		void set_shared_start(const std::string& value);
		void update_blocks(const model::Presentation& presentation);
		void update_gears(const model::Presentation& presentation);
		double block_output(const model::BlockWidget& block) const;
		double gear_angle(const model::GearWidget& gear) const;

	private:
		struct Simulation;
		std::unique_ptr<Simulation> _simulation;
		model::Fields _fields;
		std::string _shared_start;
		double _fields_time = -1.0;
	};
}
