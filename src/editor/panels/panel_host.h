// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What a property panel asks of the application which shows it: the panels do not know App

#pragma once
#include "model/presentation.h"
#include "model/widget.h"
#include <string>

namespace ui
{
	class PanelHost
	{
	public:
		virtual ~PanelHost() = default;
		// Rows which choose a channel, shared by the panels; true when the value changed
		virtual bool channel_rows(std::string& channel, bool writes, const char* label = "PROP_CHANNEL") = 0;
		virtual bool typed_port_row(const std::string& label, std::string& name, model::PortType type) = 0;
		// A name starting with `stem` which no channel has
		virtual std::string new_channel_name(const std::string& stem) const = 0;
		// Button listing the known channels
		virtual bool pick_channel(std::string& channel) = 0;
		// Chooses the file of a widget in the media library
		virtual void open_media_library(bool images, const model::Widget* target = nullptr) = 0;
		virtual void status(const std::string& text, bool error = false) = 0;
		virtual const model::Slide& slide() const = 0;			// the slide being edited
		virtual double block_output(const model::BlockWidget& b) = 0;	// as simulated
		virtual void place_gear(model::GearWidget& g) = 0;		// against the gear which drives it
		virtual void touch() = 0;					// the presentation changed
		virtual void save_preferences() = 0;
	};
}
