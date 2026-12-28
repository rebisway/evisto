// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Properties of the connection widgets

#pragma once
#include "editor/panels/panel_host.h"
#include "model/widgets/connection.h"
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
		void link(model::ConnectionWidget& c);			// the properties of the protocol
		void safety(model::ConnectionWidget& c);
		void credentials(const model::ConnectionWidget& c);
		void gamepad(model::ConnectionWidget& c);
		void conversion(model::ConnectionWidget::Row& row);
		void midi(model::ConnectionWidget& c);
		void serial(model::ConnectionWidget& c);
		void port_and_speed(model::ConnectionWidget& c);
		void binary(model::ConnectionWidget& c);
		void hid(model::ConnectionWidget& c);
		void ble(model::ConnectionWidget& c);
		// The rows of binary frames or reports; `start`: the position of the field of a new row
		void byte_rows(model::ConnectionWidget& c, size_t start, const char* send_tip, const char* name);
		void poller(model::ConnectionWidget& c);
		void datagrams(model::ConnectionWidget& c);
		void file(model::ConnectionWidget& c);
		void database(model::ConnectionWidget& c);
		void database_server(model::ConnectionWidget& c);

		PanelHost& _host;
		ConnectionManager& _connections;
		Preferences& _prefs;
		bool _outputs = true;						// the rows of the connection drawn can have safe values
		int _learn = -1;							// the row filled by the next input moved
		std::string _midi_learn_from;				// the last MIDI message when learning started: the row waits for another
	};
}
