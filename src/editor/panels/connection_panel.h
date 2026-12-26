// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the connection widgets

#pragma once
#include "editor/panels/panel_host.h"
#include <string>

namespace ui
{
	class ConnectionManager;
	struct Preferences;

	class ConnectionPanel
	{
	public:
		ConnectionPanel(PanelHost& host, ConnectionManager& connections, Preferences& prefs)
			: _host(host), _connections(connections), _prefs(prefs) {}
		void draw(model::ConnectionWidget& c);

	private:
		void gamepad(model::ConnectionWidget& c);
		void conversion(model::ConnectionWidget::Row& row);
		void midi(model::ConnectionWidget& c);
		void serial(model::ConnectionWidget& c);
		void poller(model::ConnectionWidget& c);
		void datagrams(model::ConnectionWidget& c);

		PanelHost& _host;
		ConnectionManager& _connections;
		Preferences& _prefs;
		int _learn = -1;							// the row filled by the next input moved
		std::string _midi_learn_from;				// the last MIDI message when learning started: the row waits for another
	};
}
