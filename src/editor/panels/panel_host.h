// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// What a property panel asks of the application which shows it: the panels do not know App

#pragma once
#include "model/presentation.h"
#include "model/widget.h"
#include <string>

struct ImFont;

namespace data
{
	struct Table;
}
namespace media
{
	class Player;
}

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
		// Camera, media and data widgets
		virtual std::string camera_error(const model::CameraWidget& c) const = 0;	// key of a message, or empty
		virtual std::string import_media() = 0;				// the file added to the presentation, or empty
		virtual media::Player* media_player(const model::MediaWidget& m, bool open) = 0;
		virtual std::string media_error(const model::MediaWidget& m) const = 0;
		virtual const data::Table* table_of(const model::DataWidget& d) = 0;
		virtual void reload_data(model::DataWidget& d, bool ask) = 0;
		virtual void request_data_editor() = 0;				// opened after the panel: the widget must not change while it is drawn
		virtual std::string import_file() = 0;				// any file copied into the presentation, or empty
		virtual model::Presentation& presentation() = 0;
		virtual ImFont* mono_font() = 0;					// of the source code
		virtual bool import_drawing(model::DrawingWidget& widget, std::string source = "") = 0;
		virtual void algorithm_test(model::AlgorithmWidget& node) = 0;	// runs the program of the node
		virtual void touch() = 0;					// the presentation changed
		virtual void save_preferences() = 0;
	};
}
